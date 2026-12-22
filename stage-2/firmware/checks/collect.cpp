// Laptop test for src/capture.cpp. No board, no CAN bus, no real waiting.
//
// It includes the real production file, compiled against the small fake
// headers in checks/fake/. That gives the test access to the file's private
// capture_batch(), so the physical safety gate stays disabled here too.
#ifdef NDEBUG
#error "Build without NDEBUG, otherwise assert() checks nothing"
#endif
#ifdef CARTAP_TX_LOCK_VERIFIED
#error "This test must run with the hardware gate disabled"
#endif

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "../src/capture.cpp"

using cartap::Batch;
using cartap::BATCH_BYTES;
using cartap::RECORD_BYTES;
using cartap::RECORD_COUNT;

// ---- Fake driver and clock -------------------------------------------------

// One result that twai_receive() will return.
struct Event {
    uint32_t at_ms;         // when it is ready, counted from controller start
    uint32_t late_ms;       // extra delay before the call returns
    esp_err_t result;
    twai_message_t msg;
};

enum class State { uninstalled, stopped, running };

struct Fake {
    uint32_t now;           // the simulated millis()
    uint32_t started_at;
    State state;
    Event events[256];
    unsigned event_count, next_event;

    // Results to inject. ESP_OK means the call behaves normally.
    esp_err_t install_result, start_result, stop_result, uninstall_result;
    bool bus_off;           // stop is refused, but uninstall is allowed
    uint32_t pause_ms;      // once: task paused after the first post-wait check

    // What the production code did.
    unsigned installs, starts, stops, uninstalls, receives;     // calls
    uint32_t last_wait, longest_wait;
    twai_general_config_t general;
    twai_timing_config_t timing;
    twai_filter_config_t filter;
};
static Fake fake;

unsigned long millis()
{
    const uint32_t now = fake.now;

    if (fake.receives > 0) {            // the caller sees the pause next time
        fake.now += fake.pause_ms;
        fake.pause_ms = 0;
    }
    return now;
}

// Installing and starting take time, which must not use up the 30 seconds.
esp_err_t twai_driver_install(const twai_general_config_t *general,
                              const twai_timing_config_t *timing,
                              const twai_filter_config_t *filter)
{
    ++fake.installs;
    fake.now += 700;
    fake.general = *general;
    fake.timing = *timing;
    fake.filter = *filter;
    if (fake.install_result != ESP_OK)
        return fake.install_result;
    if (fake.state != State::uninstalled)
        return ESP_ERR_INVALID_STATE;
    fake.state = State::stopped;
    return ESP_OK;
}

esp_err_t twai_start()
{
    ++fake.starts;
    fake.now += 300;
    if (fake.start_result != ESP_OK)
        return fake.start_result;
    if (fake.state != State::stopped)
        return ESP_ERR_INVALID_STATE;
    fake.state = State::running;
    fake.started_at = fake.now;
    return ESP_OK;
}

esp_err_t twai_stop()
{
    ++fake.stops;
    if (fake.stop_result != ESP_OK)
        return fake.stop_result;        // stays running
    if (fake.state != State::running || fake.bus_off)
        return ESP_ERR_INVALID_STATE;
    fake.state = State::stopped;
    return ESP_OK;
}

// Like the real driver, refuses to uninstall while still running.
esp_err_t twai_driver_uninstall()
{
    ++fake.uninstalls;
    if (fake.uninstall_result != ESP_OK)
        return fake.uninstall_result;   // stays installed
    if (fake.state != State::stopped && !fake.bus_off)
        return ESP_ERR_INVALID_STATE;
    fake.state = State::uninstalled;
    return ESP_OK;
}

// Return the next event if it is ready within the wait, otherwise time out.
esp_err_t twai_receive(twai_message_t *msg, TickType_t ticks)
{
    assert(fake.state == State::running);
    assert(ticks >= 1 && ticks <= 100);
    ++fake.receives;
    fake.last_wait = ticks;
    if (ticks > fake.longest_wait)
        fake.longest_wait = ticks;

    const uint32_t elapsed = fake.now - fake.started_at;
    if (fake.next_event == fake.event_count ||
        fake.events[fake.next_event].at_ms > elapsed + ticks) {
        fake.now += ticks;
        return ESP_ERR_TIMEOUT;
    }
    const Event &event = fake.events[fake.next_event++];
    if (event.at_ms > elapsed)
        fake.now += event.at_ms - elapsed;
    fake.now += event.late_ms;
    *msg = event.msg;                   // filled even on an error result
    return event.result;
}

// ---- Test helpers ----------------------------------------------------------

// The destination batch with guard bytes on both sides (test 23).
struct Guarded {
    unsigned char before[16];
    Batch batch;
    unsigned char after[16];
};
static Guarded area;

static void reset(uint32_t now = 5000)
{
    fake = Fake{};
    fake.now = now;
    std::memset(&area, 0xA5, sizeof area);
}

static twai_message_t message(bool extended, uint32_t id, uint8_t length,
                              uint8_t first_byte)
{
    twai_message_t msg{};

    msg.extd = extended;
    msg.identifier = id;
    msg.data_length_code = length;
    for (unsigned i = 0; i < 8; ++i)    // also past `length`: must be zeroed
        msg.data[i] = static_cast<uint8_t>(first_byte + i);
    return msg;
}

static void add(uint32_t at_ms, const twai_message_t &msg,
                esp_err_t result = ESP_OK, uint32_t late_ms = 0)
{
    assert(fake.event_count < 256);
    fake.events[fake.event_count++] = Event{at_ms, late_ms, result, msg};
}

// Valid frame number n. Neighbours differ in ID, length and data, and every
// third one is extended, so a wrong order or format cannot go unnoticed.
static twai_message_t numbered(unsigned n)
{
    const bool extended = n % 3 == 0;
    const uint32_t id = extended ? 0x12345600 + n : 0x100 + n;
    return message(extended, id, static_cast<uint8_t>(n % 9),
                   static_cast<uint8_t>(n + 1));
}

static void add_numbered(unsigned first, unsigned amount, uint32_t at_ms)
{
    for (unsigned n = first; n < first + amount; ++n)
        add(at_ms, numbered(n));
}

// Compare one stored record with a message, byte by byte. Deliberately does
// not call pack_record().
static void check_record(unsigned index, const twai_message_t &msg)
{
    const unsigned char *record = area.batch.bytes + index * RECORD_BYTES;

    assert(record[0] == (msg.extd ? 'E' : 'F'));
    assert(record[1] == msg.identifier / 0x1000000);
    assert(record[2] == msg.identifier / 0x10000 % 0x100);
    assert(record[3] == msg.identifier / 0x100 % 0x100);
    assert(record[4] == msg.identifier % 0x100);
    assert(record[5] == msg.data_length_code);
    for (unsigned i = 0; i < 8; ++i)
        assert(record[6 + i] == (i < msg.data_length_code ? msg.data[i] : 0));
}

static void check_numbered_batch(unsigned first = 0)
{
    for (unsigned i = 0; i < RECORD_COUNT; ++i)
        check_record(i, numbered(first + i));
}

// Records from `count` onwards were never written.
static void check_untouched_from(unsigned count)
{
    for (unsigned i = count * RECORD_BYTES; i < BATCH_BYTES; ++i)
        assert(area.batch.bytes[i] == 0xA5);
}

// Run one attempt. Every test therefore also checks the guard bytes.
static bool run()
{
    const bool result = cartap::capture_batch(area.batch);

    for (unsigned i = 0; i < 16; ++i)
        assert(area.before[i] == 0xA5 && area.after[i] == 0xA5);
    return result;
}

// Exactly `attempts` complete lifecycles, each cleaned up exactly once.
static void check_clean(unsigned attempts = 1)
{
    assert(fake.installs == attempts && fake.starts == attempts);
    assert(fake.stops == attempts && fake.uninstalls == attempts);
    assert(fake.state == State::uninstalled);
}

static uint32_t elapsed() { return fake.now - fake.started_at; }

// ---- Tests -----------------------------------------------------------------

static void test_full_batch()           // 1, 8, 23
{
    reset();
    add_numbered(0, 128, 10);
    assert(run());
    check_numbered_batch();
    check_clean();
}

static void test_stops_at_128()         // 2, 23
{
    reset();
    add_numbered(0, 200, 10);
    assert(run());
    assert(fake.receives == 128 && fake.next_event == 128);
    check_numbered_batch();
    check_clean();
}

static void test_no_traffic()           // 3
{
    reset();
    assert(!run());
    assert(elapsed() == 30000);
    assert(fake.receives == 300 && fake.longest_wait == 100);
    check_untouched_from(0);
    check_clean();
}

static void test_127_frames()           // 4
{
    reset();
    add_numbered(0, 127, 10);
    assert(!run());
    assert(elapsed() == 30000);
    check_untouched_from(127);
    check_clean();
}

// 128 frames, one every 300 ms, need 38.4 s. If a frame restarted the
// deadline, this would wrongly succeed.
static void test_frames_do_not_extend_deadline()
{
    reset();
    for (unsigned n = 0; n < 128; ++n)
        add((n + 1) * 300, numbered(n));
    assert(!run());
    assert(elapsed() == 30000);
    check_untouched_from(99);           // 300 to 29700 ms
    check_clean();
}

// Put `bad` before every one of 128 valid frames: only the valid ones stay.
static void expect_skipped(const twai_message_t &bad)
{
    reset();
    for (unsigned n = 0; n < 100; ++n) {
        add(10, bad);
        add(10, numbered(n));
    }
    add_numbered(100, 28, 20);
    assert(run());
    assert(fake.receives == 228);
    check_numbered_batch();
    check_clean();

    // Bad frames alone never fill a batch or touch the buffer.
    reset();
    for (unsigned n = 0; n < 200; ++n)
        add(10, bad);
    assert(!run());
    assert(elapsed() == 30000);
    check_untouched_from(0);
    check_clean();
}

static void test_invalid_ids()          // 5
{
    expect_skipped(message(false, 0x800, 8, 1));
    expect_skipped(message(true, 0x20000000, 8, 1));
}

static void test_invalid_lengths()      // 6
{
    expect_skipped(message(false, 0x123, 9, 1));
    expect_skipped(message(true, 0x123, 15, 1));    // largest 4-bit length
    expect_skipped(message(false, 0x123, 255, 1));
}

static void test_remote_frames()        // 7
{
    twai_message_t remote = message(false, 0x123, 8, 1);
    remote.rtr = 1;
    expect_skipped(remote);
    remote.data_length_code = 0;
    expect_skipped(remote);
    remote.extd = 1;
    expect_skipped(remote);
}

static void test_mixed_formats()        // 8
{
    // The same small ID in both formats, then each format's largest ID.
    const twai_message_t mixed[4] = {
        message(false, 0x1C4, 8, 0x10), message(true, 0x1C4, 8, 0x20),
        message(false, 0x7FF, 3, 0x30), message(true, 0x1FFFFFFF, 0, 0x40)};

    reset();
    for (unsigned n = 0; n < 128; ++n)
        add(10, mixed[n % 4]);
    assert(run());
    for (unsigned n = 0; n < 128; ++n)
        check_record(n, mixed[n % 4]);
    check_clean();
}

static void test_repeated_frames()      // 9
{
    const twai_message_t same = message(false, 0x247, 5, 0x0C);

    reset();
    for (unsigned n = 0; n < 128; ++n)
        add(10, same);
    assert(run());
    assert(fake.receives == 128);
    for (unsigned n = 0; n < 128; ++n)
        check_record(n, same);
    check_clean();
}

static void test_timeouts_then_traffic()    // 10
{
    reset();
    add_numbered(0, 64, 5050);
    add_numbered(64, 64, 20000);
    assert(run());
    assert(fake.receives > 128);        // some calls did time out
    assert(elapsed() == 20000);
    check_numbered_batch();
    check_clean();
}

static void test_receive_error()        // 11
{
    const esp_err_t errors[2] = {ESP_FAIL, ESP_ERR_INVALID_STATE};

    for (esp_err_t error : errors) {
        reset();
        add_numbered(0, 5, 10);
        add(20, numbered(5), error);    // looks valid but must not be read
        add_numbered(6, 150, 30);
        assert(!run());
        assert(fake.receives == 6);
        check_untouched_from(5);
        check_clean();
    }
}

static void test_install_failure()      // 12
{
    reset();
    add_numbered(0, 128, 10);
    fake.install_result = ESP_ERR_NO_MEM;
    assert(!run());
    assert(fake.installs == 1 && fake.starts == 0 && fake.receives == 0);
    assert(fake.stops == 0 && fake.uninstalls == 0);
    check_untouched_from(0);
}

static void test_start_failure()        // 13
{
    reset();
    add_numbered(0, 128, 10);
    fake.start_result = ESP_ERR_INVALID_STATE;
    assert(!run());
    assert(fake.starts == 1 && fake.receives == 0 && fake.stops == 0);
    assert(fake.uninstalls == 1 && fake.state == State::uninstalled);
    check_untouched_from(0);
}

static void test_stop_failure()         // 14
{
    reset();
    add_numbered(0, 128, 10);
    fake.stop_result = ESP_ERR_INVALID_STATE;
    assert(!run());                     // despite 128 valid records
    check_numbered_batch();
    assert(fake.stops == 1 && fake.uninstalls == 1);

    // The uninstall succeeds this time. The failed stop must still count.
    reset();
    add_numbered(0, 128, 10);
    fake.bus_off = true;
    assert(!run());
    check_numbered_batch();
    check_clean();
}

static void test_uninstall_failure()    // 15
{
    reset();
    add_numbered(0, 200, 10);
    fake.uninstall_result = ESP_ERR_INVALID_STATE;
    assert(!run());                     // despite 128 valid records
    check_numbered_batch();
    assert(fake.stops == 1 && fake.uninstalls == 1);

    // The driver is still installed, so the next attempt fails safely too.
    fake.uninstall_result = ESP_OK;
    assert(!run());
    assert(fake.installs == 2 && fake.starts == 1);
}

// 127 early frames, then the last one around the deadline.
static bool run_with_last_frame(uint32_t at_ms, uint32_t late_ms,
                                uint32_t clock = 5000)
{
    reset(clock);
    add_numbered(0, 127, 10);
    add(at_ms, numbered(127), ESP_OK, late_ms);
    const bool result = run();
    assert(fake.next_event == 128);     // the driver did return the frame
    assert(elapsed() == at_ms + late_ms);
    check_clean();
    return result;
}

static void test_deadline_edges()       // 16, 17, 18
{
    assert(run_with_last_frame(29999, 0));
    check_numbered_batch();
    assert(!run_with_last_frame(30000, 0));
    check_untouched_from(127);
    assert(!run_with_last_frame(29999, 1));     // ready in time, returned late
    check_untouched_from(127);
    assert(!run_with_last_frame(29999, 500));
    check_untouched_from(127);
}

static void test_short_last_wait()      // 19
{
    reset();
    add(29963, numbered(0));
    assert(!run());
    assert(fake.last_wait == 37);
    assert(elapsed() == 30000);
    check_clean();

    reset();                            // one millisecond left
    add(29999, numbered(0));
    assert(!run());
    assert(fake.last_wait == 1);
    assert(elapsed() == 30000);
    check_clean();
}

// The task is paused between two waits until the deadline has passed. It must
// give up at once, not start another wait.
static void test_pause_between_waits()
{
    reset();
    add_numbered(0, 128, 10);
    fake.pause_ms = 40000;
    assert(!run());
    assert(fake.receives == 1);
    check_untouched_from(1);
    check_clean();
}

static void test_clock_rollover()       // 20
{
    const uint32_t before_wrap = 0xFFFFFFFF - 10000;

    reset(before_wrap);
    assert(!run());
    assert(fake.now < before_wrap);     // it did wrap
    assert(elapsed() == 30000);
    check_clean();

    assert(run_with_last_frame(29999, 0, before_wrap));
    check_numbered_batch();
    assert(!run_with_last_frame(30000, 0, before_wrap));
}

static void test_two_successes()        // 21
{
    reset();
    add_numbered(0, 128, 10);
    assert(run());
    check_numbered_batch(0);

    fake.event_count = fake.next_event = 0;
    add_numbered(128, 100, 10);         // different frames
    add_numbered(228, 28, 20);
    assert(run());
    check_numbered_batch(128);
    check_clean(2);
}

static void test_failure_then_success() // 22
{
    reset();
    add_numbered(0, 50, 10);
    assert(!run());
    check_untouched_from(50);

    fake.event_count = fake.next_event = 0;
    add_numbered(100, 128, 10);         // same buffer, not cleared
    assert(run());
    check_numbered_batch(100);
    check_clean(2);
}

static void test_configuration()        // 24
{
    reset();
    add_numbered(0, 128, 10);
    assert(run());
    assert(fake.general.mode == TWAI_MODE_LISTEN_ONLY);
    assert(fake.general.tx_io == GPIO_NUM_4 && fake.general.rx_io == GPIO_NUM_5);
    assert(fake.general.tx_queue_len == 0 && fake.general.rx_queue_len == 32);
    // One bit is 1 sync quantum plus both segments.
    assert(fake.timing.quanta_resolution_hz /
           (1u + fake.timing.tseg_1 + fake.timing.tseg_2) == 500000);
    assert(fake.filter.acceptance_code == 0);
    assert(fake.filter.acceptance_mask == 0xFFFFFFFF);
}

static void test_disabled_gate()        // 25
{
    reset();
    add_numbered(0, 128, 10);           // a full batch is waiting
    assert(!cartap::collect(area.batch));
    assert(fake.installs == 0 && fake.starts == 0 && fake.receives == 0);
    assert(fake.stops == 0 && fake.uninstalls == 0);
    check_untouched_from(0);
}

int main()
{
    test_full_batch();
    std::puts("PASS exactly 128 frames, all bytes (tests 1, 23)");
    test_stops_at_128();
    std::puts("PASS no 129th receive (tests 2, 23)");
    test_no_traffic();
    std::puts("PASS no traffic: 30 s timeout (test 3)");
    test_127_frames();
    std::puts("PASS 127 frames are not a batch (test 4)");
    test_frames_do_not_extend_deadline();
    std::puts("PASS received frames do not extend the deadline (extra)");
    test_invalid_ids();
    std::puts("PASS invalid IDs skipped (test 5)");
    test_invalid_lengths();
    std::puts("PASS invalid lengths skipped (test 6)");
    test_remote_frames();
    std::puts("PASS remote frames skipped (test 7)");
    test_mixed_formats();
    std::puts("PASS mixed formats keep format, ID, order, data (test 8)");
    test_repeated_frames();
    std::puts("PASS identical frames counted individually (test 9)");
    test_timeouts_then_traffic();
    std::puts("PASS timeouts, then traffic within the deadline (test 10)");
    test_receive_error();
    std::puts("PASS receive error stops and cleans up (test 11)");
    test_install_failure();
    std::puts("PASS install failure (test 12)");
    test_start_failure();
    std::puts("PASS start failure (test 13)");
    test_stop_failure();
    std::puts("PASS stop failure (test 14)");
    test_uninstall_failure();
    std::puts("PASS uninstall failure (test 15)");
    test_deadline_edges();
    std::puts("PASS last frame before, at and after 30000 ms (tests 16-18)");
    test_short_last_wait();
    std::puts("PASS last wait bounded by the remaining time (test 19)");
    test_pause_between_waits();
    std::puts("PASS pause between waits past the deadline (extra)");
    test_clock_rollover();
    std::puts("PASS millis() rollover (test 20)");
    test_two_successes();
    std::puts("PASS two successful attempts (test 21)");
    test_failure_then_success();
    std::puts("PASS failure, then success (test 22)");
    test_configuration();
    std::puts("PASS listen-only, pins, queues, 500 kbit/s, filter (test 24)");
    test_disabled_gate();
    std::puts("PASS disabled gate: no driver call at all (test 25)");
    std::puts("ALL PASS");
    return 0;
}
