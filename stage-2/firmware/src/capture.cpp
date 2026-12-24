#include <Arduino.h>
#include <driver/twai.h>
#include "../../shared/batch.hpp"
#include "pack_record.hpp"

// The #ifdef below only asks whether the flag exists, so "=0" would unlock
// capture by mistake. Accept nothing except 1.
#if defined(CARTAP_TX_LOCK_VERIFIED) && ((CARTAP_TX_LOCK_VERIFIED) != 1)
#error "CARTAP_TX_LOCK_VERIFIED must be 1 or remain undefined"
#endif

namespace cartap {

// False until Member 1 has physically verified the transmitter lock
// (shared/checklist.md). While false, the compiler still checks all the code
// below against the real driver, but collect() can never reach it.
#ifdef CARTAP_TX_LOCK_VERIFIED
static constexpr bool TX_LOCK_VERIFIED = true;
#else
static constexpr bool TX_LOCK_VERIFIED = false;
#endif

static const uint32_t DEADLINE_MS = 30000;  // for the whole batch
static const uint32_t MAX_WAIT_MS = 100;    // for one receive call

// A wait of zero ticks would turn the receive loop into a busy spin.
static_assert(pdMS_TO_TICKS(1) >= 1, "The shortest wait must be one tick");

// Unsigned subtraction stays correct when millis() wraps around to zero.
static uint32_t elapsed_since(uint32_t start)
{
    return static_cast<uint32_t>(millis()) - start;
}

// Fill `out` from a running controller. True only for a full batch in time.
static bool receive_batch(Batch &out)
{
    const uint32_t start = millis();    // never moved: one deadline for all
    unsigned count = 0;                 // valid records stored so far

    while (count < RECORD_COUNT) {
        const uint32_t elapsed = elapsed_since(start);
        if (elapsed >= DEADLINE_MS)
            return false;
        const uint32_t remaining = DEADLINE_MS - elapsed;
        const uint32_t wait_ms = remaining < MAX_WAIT_MS ? remaining : MAX_WAIT_MS;

        twai_message_t msg{};
        const esp_err_t result = twai_receive(&msg, pdMS_TO_TICKS(wait_ms));

        // Time passed while waiting. A frame returned too late is not used.
        if (elapsed_since(start) >= DEADLINE_MS)
            return false;
        if (result == ESP_ERR_TIMEOUT)
            continue;                   // quiet bus: wait again
        if (result != ESP_OK)
            return false;               // driver fault: msg is not valid

        if (msg.rtr)
            continue;                   // a remote request carries no data
        // pack_record rejects a bad ID or length and writes nothing, so the
        // next frame reuses the same position.
        if (pack_record(msg.extd, msg.identifier, msg.data_length_code,
                        msg.data, out.bytes + count * RECORD_BYTES))
            ++count;
    }
    return true;
}

// One full controller lifecycle: install, start, receive, stop, uninstall.
// `static` keeps it private to this file, so collect() is the only way in.
static bool capture_batch(Batch &out)
{
    twai_general_config_t general = TWAI_GENERAL_CONFIG_DEFAULT(
        GPIO_NUM_4, GPIO_NUM_5, TWAI_MODE_LISTEN_ONLY);     // TX pin, RX pin
    general.rx_queue_len = 32;
    general.tx_queue_len = 0;           // nothing is ever sent
    const twai_timing_config_t timing = TWAI_TIMING_CONFIG_500KBITS();
    const twai_filter_config_t filter = TWAI_FILTER_CONFIG_ACCEPT_ALL();

    if (twai_driver_install(&general, &timing, &filter) != ESP_OK)
        return false;                   // nothing was installed to clean up
    if (twai_start() != ESP_OK) {
        twai_driver_uninstall();        // failed already, whatever this returns
        return false;
    }

    const bool complete = receive_batch(out);

    // Two separate statements: a failed stop must not skip the uninstall.
    const bool stopped = twai_stop() == ESP_OK;
    const bool uninstalled = twai_driver_uninstall() == ESP_OK;
    return complete && stopped && uninstalled;
}

// Replaces the weak stand-in in main.cpp when both files are linked.
bool collect(Batch &out)
{
    if (!TX_LOCK_VERIFIED)
        return false;                   // the controller is never touched
    return capture_batch(out);
}

}
