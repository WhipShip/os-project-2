# Stage 2 · Go or stay at the desk

## First prove the desk path

- [ ] Save the working Stage 1 build. Car disconnected, USB power only.
- [ ] Member 1 verified Stage 1 USB replay. Separately confirm Stage 1 works with both `candump` and the translator on the actual ESP32.
- [ ] Practice mode survives a power cycle. It waits silently for BOOT.
- [ ] Run the [two-export check](../4-verification/guide.md). Both 1792-byte files match `practice.bin` exactly.
- [ ] Test the failure indication. A timeout or bad stored length never produces the success signal.
- [ ] In a disposable test namespace prove repeat replacement, timeout, interrupted selector and ambiguous-input behavior using [Moataz’s cases](../4-verification/guide.md). Keep the real slots untouched.

## Before any vehicle connection

**Stay at the desk if any safety gate is unresolved.** The USB checks did not verify the transceiver. Member 1 owns the vehicle session. Record evidence in [verification.md](verification.md).

- [ ] Use an authorized, parked vehicle. Confirm carrier pinout, ground, supply and bus compatibility with the lab supervisor. Remove the extra desk 120 ohm resistor across diagnostic pins 6 and 14. Do not change vehicle wiring or termination.
- [ ] Read the actual chip marking and trace the controller, driver input, control pin and bus connections. For the SN65HVD230 confirm `R_S` is held high independently of firmware during power-up, running and reset, including EN held low. MODE position 2 was an earlier observation only. [Texas Instruments](https://www.ti.com/product/SN65HVD230/part-details/SN65HVD230D) documents standby with the driver disabled and receiver active for this specific part.
- [ ] With the lab supervisor, check the isolated desk bus stays recessive across a suitable bench load through startup and reset. A near-zero differential reading alone cannot prove the driver is disabled. Do not send test traffic. Remove the desk load before vehicle use. If the lock cannot be verified, stop at desk replay. No improvised wiring changes.
- [ ] Use one field image. Verify `TWAI_MODE_LISTEN_ONLY` on every controller start. No transmit calls, diagnostic requests, self-test transmission or transmit fallback. [Espressif](https://docs.espressif.com/projects/esp-idf/en/v4.4.8/esp32/api-reference/peripherals/twai.html) distinguishes this from no-acknowledgment mode.
- [ ] Confirm one [mode policy](contract.md). Automated input needs documented stable readings with margin or a separately verified switch. If neither is available, deliberately configure manual gestures and rehearse the timing first. Unknown selection stays idle. A button gesture cannot verify wiring or power.
- [ ] Export and back up important existing recordings before another session. Disconnect USB completely before vehicle power. The team measured continuity between supply rails. A battery-powered laptop still supplies USB power.

## Record and recover

1. With vehicle power alone, confirm record-ready or the deliberate manual policy. Wait for startup and an initial release. Press and release BOOT once, holding at least 3 seconds in manual mode. Wait for verified save or failure. Never disconnect during a write.
2. Expect 128 records or a 30-second collection timeout. A quiet port can be normal. Never switch the transceiver to active operation to investigate silence. A subsequent record request **replaces** the selected batch only after verification. Avoid another request if you need the previous data.
3. Disconnect from the car completely before connecting USB. Do not erase or flash. On uncertain commit, restart and wait for a validated selector. Preserve both slots if the device reports a storage fault.
4. Confirm replay selection. Start readers and wait for READY before pressing BOOT. In manual mode use a short press under 1 second. Export twice to new private files and compare. A replay does not change the selector.
5. Keep unknown IDs raw. Do not attribute practice signal rules to a different vehicle. Only claim the stages backed by saved evidence.
