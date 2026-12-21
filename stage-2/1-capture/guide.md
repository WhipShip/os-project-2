# Member 1 · Passive CAN capture

The current [field entry point](../firmware/src/main.cpp) provides a weak `collect` that always fails. Supply one normal definition in `capture.cpp` to replace it at link time. Leave the physical transmit lock and field policy checks in place.

**Deliver** `stage-2/firmware/src/capture.cpp`. Your part starts with a received Controller Area Network (CAN) message and ends with 128 validated records in memory. You also document the physical transmit lock and mode input. Member 2 owns the button, flash and serial replay. Read the [shared contract](../shared/contract.md) first.

> Start at the desk with the vehicle connector unplugged. Only you need the vehicle for the later recording session. Complete the [safety checklist](../shared/checklist.md) first.

## 1 · Pack a frame before using hardware

The SN65HVD230 transceiver receives electrical signals. The ESP32 controller reconstructs frames. Espressif calls this controller the Two-Wire Automotive Interface (TWAI). Its driver puts messages into a receive queue, a buffer read in arrival order. Each message describes the identifier (ID), whether it is extended, its length and its bytes.

Write a helper that only handles numbers and memory. Keep the driver calls separate so a laptop compiler can exercise the helper. Use `<cstdint>` and `std::uint32_t` for an unsigned 32-bit ID.

```cpp
bool pack_record(bool extended, std::uint32_t id, unsigned length,
                 const unsigned char *data, unsigned char out[14]) {
    // Reject an invalid ID or length before indexing.
    // Set F or E. Write the four ID bytes most significant first.
    // Write length, then copy useful data and zero remaining slots.
    return false; // replace after implementing the checks
}
```

Big-endian means the most significant byte comes first. For ID byte index `i` from 0 to 3, shift by `24 - 8*i` bits and keep the bottom eight bits. Do not use the numerical size of an ID to decide extended format. Check that lengths above eight are rejected, never clamped.

### Independent proof

Write a short `checks/pack.cpp` using `assert`. Keep it outside the Arduino `src` directory. Compile just the portable helper and this check using `c++ -std=c++17 -Wall -Wextra -Werror`. If the helper lives in a separate file, include it in the build. You can do all this before the shared board is free.

| Input | Expect |
|---|---|
| Standard `0x247`, length 5, `0C 17 32 00 00` | `46 00 00 02 47 05 0C 17 32 00 00 00 00 00` |
| Extended `0x1C4`, length 0 | `45 00 00 01 C4 00 00 00 00 00 00 00 00 00` |
| Standard `0x800`, extended `0x20000000` or length 9 | Reject before copying |

## 2 · Configure once per recording request

Keep the legacy `driver/twai.h` interface for this milestone. It is deprecated on the reported framework. Do not combine it with the newer on-chip driver. Compile the field build on the same PlatformIO installation used for Stage 1.

Use the team's [original pin assignments](https://github.com/WhipShip/os-project/blob/main/code/firmware/src/main.cpp). General-purpose input/output (GPIO) pin 4 is the controller transmit pin and 5 is receive. The controller configuration requires both. Never transmit. Use 500,000 bits per second as the team's starting assumption. The 921600 serial setting is a separate link.

```cpp
#include <Arduino.h>
#include <driver/twai.h>
#include "../../shared/batch.hpp"

// Inside cartap::collect(Batch &out)
twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT(
    GPIO_NUM_4, GPIO_NUM_5, TWAI_MODE_LISTEN_ONLY);
g.rx_queue_len = 32;
g.tx_queue_len = 0;
twai_timing_config_t timing = TWAI_TIMING_CONFIG_500KBITS();
twai_filter_config_t filter = TWAI_FILTER_CONFIG_ACCEPT_ALL();
```

A zero transmit queue saves memory. Listen-only mode suppresses transmissions, acknowledgment bits and error frames. Also use the physically disabled transmitter specified in the checklist. Never copy the old desk transmission branch. See [Espressif's TWAI guide](https://docs.espressif.com/projects/esp-idf/en/v4.4.8/esp32/api-reference/peripherals/twai.html).

## 3 · Implement the collection function

1. Define `bool cartap::collect(Batch &out)`. Member 2 calls it on **every** accepted record request, including when a previous batch exists. The old slot must remain untouched while you collect. Keep a count initially zero. The caller supplies the buffer.
2. Check `twai_driver_install(&g, &timing, &filter)` before calling `twai_start()`. If start fails, uninstall the installed driver. Never retry in a different mode.
3. Record `millis()` on start. Use unsigned elapsed time `millis() - start` with a 30,000 millisecond deadline. Limit each wait to the smaller of 100 ms and the remaining budget. Check elapsed time again after the receive returns. Reject a frame arriving at or past the deadline.
4. Read into `twai_message_t msg{}` using `twai_receive(&msg, pdMS_TO_TICKS(wait_ms))`. This converts the bounded wait in milliseconds to scheduling ticks. A timeout allows another wait until the deadline. Any other error stops collection.
5. Only on `ESP_OK` inspect the message. Skip `msg.rtr` (remote transmission request) and unsupported lengths. Pack `msg.extd`, `msg.identifier`, `msg.data_length_code` and `msg.data` into `out.bytes + count * RECORD_BYTES`. Increment only after success and only while below 128.
6. Stop and uninstall the controller on every path after it starts. Check both results. Return true only for a full valid batch and successful cleanup. Do not write to flash or print serial text inside this function.

## 4 · Verify the hardware before enabling capture

Check the [physical lock](../shared/checklist.md) with the lab supervisor. The earlier USB replay did not exercise the transceiver. Record the chip marking, switch routing, disable level through startup and reset, and evidence source in [verification.md](../shared/verification.md). The enable gate stays false until verified. Never use the transceiver MODE switch as a user input.

For automated selection, first verify that GPIO32 actually connects to a protected divider. Leave it input-only without internal pulls. Measure USB-only and vehicle-equivalent bench ranges separately with the approved setup, including power-up. Do not apply vehicle voltage to a GPIO. Give Member 2 recorded units, the two disjoint stable bands, margin, settling window and out-of-range behavior. A low reading cannot prove a USB connection. A disconnected or floating input must not arm capture. Do not reuse an old threshold without evidence.

If this cannot be qualified, select a separate verified switch or use the explicit manual policy in the contract. Never change policies automatically when a sensor fails.

## 5 · Test with Member 2

With the vehicle unplugged and the hardware lock verified, use a controlled desk test of `collect` with no incoming traffic. Expect failure in about 30 seconds, shutdown and no write. Repeat with a known saved test batch. Verify that it still replays. If the physical gate is unverified, test the failure return in ordinary code with no peripheral startup. Never bypass the gate.

Then follow the [team checklist](../shared/checklist.md) for a supervised passive session. A gateway may expose no usable traffic. Keep the verified desk demonstration available. Never try to make an unknown bus respond.

## Done when

- [ ] All packing cases pass and the field build compiles.
- [ ] A quiet desk run times out with no partial save.
- [ ] Member 2 can link your function with the agreed header.
- [ ] A second valid request starts from count zero. Mode evidence and the hardware gate are documented separately.
- [ ] For a vehicle claim, a verified save survives loss of vehicle power and exports correctly.

**Discussion** — “Our controller accepts traffic passively. I preserve the frame format, ID, length and useful data. We collect a bounded batch before touching flash.”
