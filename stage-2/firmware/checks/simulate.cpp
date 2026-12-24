// Laptop simulation of Member 1's part, from CAN messages to serial lines.
// Usage: simulate <practice.bin> <practice.txt> <output folder>
//
// Real code:  src/capture.cpp, include/pack_record.hpp, the shared encoder.
// Simulated:  the CAN controller, its messages and the clock. No board, no bus.
//
// It calls the private capture_batch() directly, as checks/collect.cpp does.
// The safety gate stays disabled, and the first step shows that it holds.
#ifdef NDEBUG
#error "Build without NDEBUG, otherwise assert() checks nothing"
#endif
#ifdef CARTAP_TX_LOCK_VERIFIED
#error "This simulation must run with the hardware gate disabled"
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "../src/capture.cpp"
#include "fake/controller.hpp"
#include "replay.hpp"

using cartap::Batch;
using cartap::BATCH_BYTES;
using cartap::RECORD_BYTES;
using cartap::RECORD_COUNT;
using Messages = std::vector<twai_message_t>;

static const unsigned LINE_BYTES = 34;      // one serial line with its LF
static const unsigned SERIAL_BYTES = RECORD_COUNT * LINE_BYTES;

static void check(bool ok, const char *what)
{
    if (ok)
        return;
    std::printf("FAIL %s\n", what);
    std::exit(1);
}

// ---- Files -----------------------------------------------------------------

static std::string read_file(const std::string &path)
{
    std::ifstream file(path, std::ios::binary);
    std::ostringstream bytes;

    bytes << file.rdbuf();
    check(file.good() && bytes.good(), ("cannot read " + path).c_str());
    return bytes.str();
}

static void write_file(const std::string &path, const std::string &bytes)
{
    std::ofstream file(path, std::ios::binary);

    file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    file.close();
    check(file.good(), ("cannot write " + path).c_str());
}

// ---- Simulated CAN messages ------------------------------------------------

// Bytes after `length` get 0xEE: they must never reach a record.
static twai_message_t message(bool extended, uint32_t id, uint8_t length,
                              const std::vector<uint8_t> &data)
{
    twai_message_t msg{};

    msg.extd = extended;
    msg.identifier = id;
    msg.data_length_code = length;
    for (unsigned i = 0; i < 8; ++i)
        msg.data[i] = i < length && i < data.size() ? data[i] : 0xEE;
    return msg;
}

// Read one line of practice.txt as the CAN message it stands for.
static twai_message_t from_serial(const std::string &line)
{
    const auto number = [&line](unsigned at, unsigned digits) {
        return std::stoul(line.substr(at, digits), nullptr, 16);
    };
    std::vector<uint8_t> data;

    for (unsigned i = 0; i < 8; ++i)
        data.push_back(static_cast<uint8_t>(number(14 + 2 * i, 2)));
    return message(line[1] == 'E', number(3, 8),
                   static_cast<uint8_t>(number(12, 1)), data);
}

// One message every 100 ms, the same pace as the serial replay.
static void send(const Messages &messages)
{
    fake.event_count = fake.next_event = 0;
    for (const twai_message_t &msg : messages) {
        assert(fake.event_count < 256);
        const uint32_t at_ms = (fake.event_count + 1) * 100;
        fake.events[fake.event_count++] = Event{at_ms, 0, ESP_OK, msg};
    }
}

static uint32_t elapsed() { return fake.now - fake.started_at; }

// ---- Independent checks ----------------------------------------------------

// Read every record back with plain arithmetic, without using pack_record().
static void check_records(const std::string &records, const Messages &sent)
{
    check(records.size() == 1792 && sent.size() == 128, "record size or count");
    for (unsigned n = 0; n < 128; ++n) {
        const auto byte = [&](unsigned i) -> unsigned {
            return static_cast<unsigned char>(records[n * 14 + i]);
        };
        const twai_message_t &msg = sent[n];

        check(byte(0) == (msg.extd ? 0x45 : 0x46), "record format byte");
        check(byte(1) * 16777216u + byte(2) * 65536u + byte(3) * 256u + byte(4)
                  == msg.identifier, "record ID");
        check(byte(5) == msg.data_length_code, "record length");
        for (unsigned i = 0; i < 8; ++i)
            check(byte(6 + i) == (i < msg.data_length_code ? msg.data[i] : 0),
                  "record data or padding");
    }
}

// Every line: 33 characters, one LF, a correct XOR checksum, the right message.
static void check_serial(const std::string &serial, const Messages &sent)
{
    check(serial.size() == 4352, "serial size");
    for (unsigned n = 0; n < 128; ++n) {
        const std::string line = serial.substr(n * 34, 34);
        unsigned sum = 0;
        char expected[35];
        const twai_message_t &msg = sent[n];
        std::string data;

        for (unsigned i = 0; i < 8; ++i) {
            char pair[3];
            std::snprintf(pair, sizeof pair, "%02X",
                          i < msg.data_length_code ? msg.data[i] : 0u);
            data += pair;
        }
        for (unsigned i = 1; i <= 29; ++i)
            sum ^= static_cast<unsigned char>(line[i]);
        std::snprintf(expected, sizeof expected, "$%c,%08lX,%u,%s,%02X\n",
                      msg.extd ? 'E' : 'F',
                      static_cast<unsigned long>(msg.identifier),
                      static_cast<unsigned>(msg.data_length_code),
                      data.c_str(), sum);
        check(line == expected, "serial line");
        check(line.find('\n') == 33, "line ending");
    }
}

// ---- The path being demonstrated -------------------------------------------

static bool collect_simulated(Batch &out)
{
    const bool complete = cartap::capture_batch(out);

    check(fake.state == State::uninstalled, "controller left installed");
    return complete;
}

static std::string records_of(const Batch &batch)
{
    return {reinterpret_cast<const char *>(batch.bytes), BATCH_BYTES};
}

static std::string encode(const Batch &batch)
{
    std::string serial;
    char line[LINE_BYTES + 1];

    for (unsigned n = 0; n < RECORD_COUNT; ++n) {
        check(encode_record(batch.bytes + n * RECORD_BYTES, line), "encode");
        serial.append(line, LINE_BYTES);
    }
    return serial;
}

static void show(const Batch &batch, const std::string &serial, unsigned rows)
{
    for (unsigned n = 0; n < rows; ++n) {
        std::printf("     record ");
        for (unsigned i = 0; i < RECORD_BYTES; ++i)
            std::printf("%02X ", batch.bytes[n * RECORD_BYTES + i]);
        std::printf("  serial %s", serial.substr(n * 34, 34).c_str());
    }
}

// ---- Steps -----------------------------------------------------------------

static void step_gate()
{
    static Batch batch;

    fake = Fake{};
    check(!cartap::collect(batch), "collect() must refuse");
    check(fake.installs + fake.starts + fake.receives + fake.stops +
              fake.uninstalls == 0, "collect() reached the driver");
    std::puts("1  Safety gate: production collect() refused, 0 driver calls");
}

static void step_practice(const std::string &bin, const std::string &text,
                          const std::string &folder)
{
    static Batch batch;
    Messages messages;

    check(bin.size() == BATCH_BYTES, "practice.bin size");
    check(text.size() == SERIAL_BYTES, "practice.txt size");
    for (unsigned n = 0; n < RECORD_COUNT; ++n)
        messages.push_back(from_serial(text.substr(n * LINE_BYTES, LINE_BYTES)));

    fake = Fake{};
    send(messages);
    check(collect_simulated(batch), "practice batch incomplete");
    check(elapsed() == 12800, "practice timing");

    const std::string serial = encode(batch);
    check_records(records_of(batch), messages);
    check_serial(serial, messages);
    check(records_of(batch) == bin, "records differ from practice.bin");
    check(serial == text, "serial lines differ from practice.txt");
    write_file(folder + "/practice.bin", records_of(batch));
    write_file(folder + "/practice.txt", serial);

    std::puts("2  Prerecorded messages: 128 collected in 12.8 simulated seconds");
    show(batch, serial, 3);
    std::puts("     1792 record bytes, identical to the team's practice.bin");
    std::puts("     4352 serial bytes, identical to the team's practice.txt");
}

// Expected bytes written by hand from shared/contract.md.
static const struct {
    twai_message_t msg;
    unsigned char record[RECORD_BYTES];
    const char *line;
} KNOWN[] = {
    // The same small ID in both formats, with the same data.
    {message(false, 0x1C4, 8, {0x06, 0x76, 0, 0, 0, 0, 0, 0x49}),
     {0x46, 0x00, 0x00, 0x01, 0xC4, 8, 0x06, 0x76, 0, 0, 0, 0, 0, 0x49},
     "$F,000001C4,8,0676000000000049,2E\n"},
    {message(true, 0x1C4, 8, {0x06, 0x76, 0, 0, 0, 0, 0, 0x49}),
     {0x45, 0x00, 0x00, 0x01, 0xC4, 8, 0x06, 0x76, 0, 0, 0, 0, 0, 0x49},
     "$E,000001C4,8,0676000000000049,2D\n"},
    {message(false, 0x247, 5, {0x0C, 0x17, 0x32, 0, 0}),
     {0x46, 0x00, 0x00, 0x02, 0x47, 5, 0x0C, 0x17, 0x32, 0, 0, 0, 0, 0},
     "$F,00000247,5,0C17320000000000,2A\n"},
    {message(true, 0x1FFFFFFF, 8,
             {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88}),
     {0x45, 0x1F, 0xFF, 0xFF, 0xFF, 8,
      0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88},
     "$E,1FFFFFFF,8,1122334455667788,26\n"},
    {message(false, 0x7FF, 0, {}),
     {0x46, 0x00, 0x00, 0x07, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     "$F,000007FF,0,0000000000000000,5D\n"},
    {message(true, 0x12345678, 1, {0xA5}),
     {0x45, 0x12, 0x34, 0x56, 0x78, 1, 0xA5, 0, 0, 0, 0, 0, 0, 0},
     "$E,12345678,1,A500000000000000,24\n"},
    {message(false, 0, 8, {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}),
     {0x46, 0, 0, 0, 0, 8, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF},
     "$F,00000000,8,FFFFFFFFFFFFFFFF,52\n"},
    {message(true, 0, 0, {}),
     {0x45, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     "$E,00000000,0,0000000000000000,59\n"},
};
static const unsigned KNOWN_COUNT = sizeof KNOWN / sizeof KNOWN[0];

// 128 valid messages, all different: the known ones, then a pattern.
static Messages mixed_messages()
{
    Messages messages;

    for (const auto &known : KNOWN)
        messages.push_back(known.msg);
    for (unsigned n = KNOWN_COUNT; n < RECORD_COUNT; ++n) {
        const auto b = static_cast<uint8_t>(n);
        messages.push_back(message(n % 2, n % 2 ? 0x18DA0000 + n : 0x100 + n,
                                   static_cast<uint8_t>(n % 9),
                                   {b, 1, 2, 3, 4, 5, 6, b}));
    }
    return messages;
}

// Put one message that must be skipped before each of the first 40.
static Messages with_unusable(const Messages &valid)
{
    Messages all;
    twai_message_t remote = message(false, 0x1C4, 8, {});

    remote.rtr = 1;
    const twai_message_t unusable[4] = {
        remote,                         // a request, carries no data
        message(false, 0x800, 8, {}),   // too large for a standard ID
        message(true, 0x20000000, 8, {}),   // too large for an extended ID
        message(false, 0x123, 9, {})};      // more than 8 data bytes

    for (unsigned n = 0; n < valid.size(); ++n) {
        if (n < 40)
            all.push_back(unusable[n % 4]);
        all.push_back(valid[n]);
    }
    return all;
}

static void check_mixed(const Batch &batch, const std::string &serial)
{
    check_records(records_of(batch), mixed_messages());
    check_serial(serial, mixed_messages());
    for (unsigned n = 0; n < KNOWN_COUNT; ++n) {
        check(std::memcmp(batch.bytes + n * RECORD_BYTES, KNOWN[n].record,
                          RECORD_BYTES) == 0, "known record");
        check(serial.substr(n * LINE_BYTES, LINE_BYTES) == KNOWN[n].line,
              "known serial line");
    }
}

static void step_mixed(const std::string &folder)
{
    static Batch batch;

    fake = Fake{};
    send(with_unusable(mixed_messages()));
    check(collect_simulated(batch), "mixed batch incomplete");
    check(fake.receives == 168, "mixed batch receive count");

    const std::string serial = encode(batch);
    check_mixed(batch, serial);
    write_file(folder + "/mixed.bin", records_of(batch));
    write_file(folder + "/mixed.txt", serial);

    std::puts("3  Mixed messages: 168 received, 40 unusable skipped, 128 kept");
    show(batch, serial, 2);
    std::puts("     ID 1C4 stays F (standard) or E (extended), as received");
}

// A failed attempt, then a complete one into the same buffer.
static void step_failures()
{
    static Batch batch;
    const Messages valid = mixed_messages();
    const Messages part(valid.begin(), valid.begin() + 60);

    fake = Fake{};
    send(part);                         // then silence
    check(!collect_simulated(batch), "60 messages accepted as a recording");
    check(elapsed() == 30000, "deadline");
    std::puts("4  Only 60 messages: rejected at the 30-second deadline");

    fake = Fake{};
    send(valid);
    fake.events[40].result = ESP_FAIL;
    check(!collect_simulated(batch), "driver error accepted as a recording");
    check(fake.receives == 41, "driver error must end the attempt");
    std::puts("5  Driver error on message 41: rejected, controller removed");

    // Same controller and buffer, but the opposite order, so that a record
    // left over from the failed attempt would be in the wrong place.
    const Messages reversed(valid.rbegin(), valid.rend());
    send(reversed);
    check(collect_simulated(batch), "second attempt incomplete");
    check(fake.installs == 2 && fake.uninstalls == 2, "second start");
    check_records(records_of(batch), reversed);
    check_serial(encode(batch), reversed);
    std::puts("6  Next attempt: 128 collected, nothing left from the failure");
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        std::fputs("usage: simulate <practice.bin> <practice.txt> <folder>\n",
                   stderr);
        return 2;
    }
    step_gate();
    step_practice(read_file(argv[1]), read_file(argv[2]), argv[3]);
    step_mixed(argv[3]);
    step_failures();
    std::puts("ALL PASS");
    return 0;
}
