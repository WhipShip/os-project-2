# Stage 2 · Go or stay at the desk

## First prove the desk path

- [ ] Save the working Stage 1 build. Car disconnected, USB power only.
- [ ] Stage 1 works with both `candump` and the translator on the actual ESP32.
- [ ] Practice mode survives a power cycle. It waits silently for BOOT.
- [ ] Run the [two-export check](../4-verification/guide.md). Both 1792-byte files match `practice.bin` exactly.
- [ ] Test the failure indication. A timeout or bad stored length never produces the success signal.

## Before any vehicle connection

**Any uncertainty means stay at the desk.** Member 1 owns the board. Moataz can review evidence remotely or accompany Member 1. Members 2 and 3 need no car.

- [ ] Use an authorized, parked vehicle. Confirm carrier pinout, ground, supply and bus compatibility with the lab supervisor. Remove the extra desk 120 ohm resistor across diagnostic pins 6 and 14. Do not change vehicle wiring or termination.
- [ ] Verify the chip marking is SN65HVD230. Confirm its `R_S` pin stays high, including startup and reset. The team's earlier observation was MODE position 2 toward the chip. Check the actual board. [Texas Instruments](https://www.ti.com/product/SN65HVD230/part-details/SN65HVD230D) describes the high setting as driver disabled and receiver active for this part.
- [ ] Flash and check the exact capture image at the desk. Verify `TWAI_MODE_LISTEN_ONLY` on every controller start, no transmit calls, no diagnostic requests and no active fallback. [Espressif](https://docs.espressif.com/projects/esp-idf/en/v4.4.8/esp32/api-reference/peripherals/twai.html) documents why no-acknowledgment mode still transmits.
- [ ] Confirm the capture key is empty and the device is armed. Protect any existing recording. Remove USB completely **before** connecting the vehicle. Team measurements indicate the two 5 V supplies are connected. Battery operation of the laptop does not remove USB power.

## Record and recover

1. Use vehicle power alone. Wait for startup, press and release BOOT once. Wait for verified save or a clear failure. No saving during disconnection.
2. If silent, leave hardware protection enabled. Stop after the timeout. Never send a query or switch to an active driver.
3. Disconnect from the car completely. Return to the desk, then connect USB. Do not flash, erase or reset storage before exporting.
4. Export twice to new private files. Compare them and retain a backup. Keep the board contents until both copies are safe.
5. Replay through the same physical ESP32, Linux driver and translator. Unknown frames stay raw. No vehicle-specific signal claims without independent evidence.

The [team build guide](../../docs/build-guide.md) includes the original hardware notes and troubleshooting.
