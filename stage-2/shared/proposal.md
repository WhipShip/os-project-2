# Stage 2 · Proposed final behavior

**Proposal from Member 1 — needs team approval. Nothing here is implemented yet.** Until the team agrees, [contract.md](contract.md) and the member guides remain the plan of record. The 128-record format, the 34-byte serial line and the Stage 1 parser and driver stay unchanged.

## Agreed requirements and how they compare with the current contract

| # | Requirement | Current contract | Status |
|---|---|---|---|
| 1 | Connect only to an authorized, parked vehicle. | Same ([checklist](checklist.md)). | Not implemented |
| 2 | Never transmit CAN frames or diagnostic requests. | Same. | Not implemented |
| 3 | Run the ESP32 controller in listen-only mode. | Same (`TWAI_MODE_LISTEN_ONLY`). | Not implemented |
| 4 | Physically prevent transmission, including during startup and reset. | Same intent (transceiver `R_S` high). Not yet verified on our board. | Not verified |
| 5 | A BOOT press in recording mode captures exactly 128 valid frames. | Same, but only when the capture key is missing. | Not implemented |
| 6 | Stop automatically after 128 frames. | Same. | Not implemented |
| 7 | Fail after 30 seconds if fewer than 128 frames arrive. | Same. | Not implemented |
| 8 | Save the recording in non-volatile storage. | Same (Preferences, namespace `cartap`). | Not implemented |
| 9 | Keep the recording after power loss. | Same. | Not implemented |
| 10 | Another BOOT press in recording mode starts a new recording. | **Different:** a saved capture is never replaced and CAN never starts again. | Change needed |
| 11 | Replace the old recording only after the new one is saved and verified. | **Different:** replacement is not allowed. | Change needed |
| 12 | If capture or saving fails, keep the last valid recording. | Same principle; extended to replacement. | Not implemented |
| 13 | On the laptop, a BOOT press replays the saved recording over USB. | Replay happens whenever a valid key exists; no connection check. | Change needed |
| 14 | Replay 128 frames once, 34-byte lines, about 100 ms apart. | Same. | Not implemented |
| 15 | Later BOOT presses replay again. | Same. | Not implemented |
| 16 | Detect car versus laptop automatically only if the hardware supports it reliably. | **Different:** mode chosen at build time, no detection. | Change needed |
| 17 | Stay idle when the connection is ambiguous or unsafe. | New. Errors already stop operation. | Change needed |

Requirements 10 and 13 share one button, so the firmware must know which mode it is in at runtime. That is the main change.

## Proposed changes (for team decision)

**P1 · Runtime mode selection.** Replace the build-time `capture`/`practice` split in the final build. Keep the practice build for desk tests. Choose the mode from one physical input, in this order of preference:

1. Vehicle supply sense on GPIO32 through the existing divider, **only if** the divider exists on our carrier and measured thresholds separate "vehicle powered" from "USB only" with margin. Vehicle → recording mode. USB only → replay mode. Anything between the thresholds, or unstable → idle.
2. Otherwise a dedicated mode jumper or switch on a free GPIO.
3. Otherwise a BOOT gesture: short press replays, a long hold of at least 3 seconds records.

The firmware cannot sense USB on a standard ESP32 DevKit, so "laptop" means "no vehicle supply detected." A wrong decision is harmless to the vehicle: replay never starts CAN, and recording at the desk times out without saving. Bus safety depends on P4, never on mode detection.

**P2 · Safe replacement with two slots.** Store recordings under `cap_a` and `cap_b`, plus a one-byte `active` key. Write the new batch to the inactive slot, read it back, compare all 1792 bytes and validate every record. Only then switch `active` and read it back. A failure at any point leaves the previous recording active. Never erase storage automatically.

**P3 · Capture unchanged.** `collect` keeps its contract: listen-only, exactly 128 valid records, 30-second deadline, controller stopped before any flash write. Note: the installed framework (ESP-IDF 6.1) still links the legacy `driver/twai.h` API but marks it deprecated. The newer `esp_twai_onchip.h` API has an `enable_listen_only` flag. The team should pick one API.

**P4 · Hardware transmit lock as a gate.** Before any vehicle connection, at the desk with USB only, check the following:

- The transceiver part number from its marking.
- Its standby or silent pin is held at the disable level during power-up, run and reset (EN held).
- The bus differential stays recessive (about 0 V across a 60–120 Ω load) during reset and boot.

If the part has no such pin or the level cannot be guaranteed, isolate its transmit input and tie it to the recessive level instead.

The bus-voltage check is supporting evidence only. On its own it cannot prove the interface is unable to transmit. The gate passes only when all of the following are confirmed for this exact board: the transceiver model, the wiring from the ESP32 to the transceiver, and the transceiver's documented transmit-disable behavior.

## Impact by member

| Member | Work if approved |
|---|---|
| 1 | `collect` unchanged. Verify the transmit lock (P4) and the mode input (P1) on the real board. |
| 2 | Runtime state machine (mode, BOOT, idle), two-slot storage (P2), status LEDs. |
| 3 | Finish Stage 1 integration. The `--save 128` export is unchanged. |
| 4 | Add failure-path checks: timeout saves nothing, interrupted replacement keeps the old recording, ambiguous mode stays idle. |
