# Stage 2 storage and replay checks

**On the board, practice replay works, the recording survives power loss and the field build stays idle. Recording real CAN data has not been tested yet.**

This page covers Member 2’s part: BOOT, storage and replay. Member 1 ran the board tests on 2026-12-22 with USB power only and the car disconnected.

| Setup | Details |
|---|---|
| Board | ESP32-D0WD-V3, revision 3.1 |
| Firmware | [Commit `46472de`](https://github.com/WhipShip/os-project-2/tree/46472de49b6de89be102557d466c60c7634b5418/stage-2/firmware). The practice build replays a supplied 128-frame sample. The field build is the one meant for the car. |
| Method | The first round used manual commands. The second round used [one command per test](https://github.com/WhipShip/os-project-2/blob/1231610bbd0f491885580853e3348129ded4c614/stage-2/2-storage/retest.md). |

## Board results

These are the results of the second round.

| Test | Result | Evidence |
|---|---|---|
| 1 · One press sends one batch | Pass | 128 frames, identical to [practice.txt](../shared/practice.txt) byte for byte. |
| 2 · The recording survives power loss | Pass | The recording was in flash before USB was unplugged. After reconnecting, one press sent the same 128 frames. The storage area had not changed, so the firmware used the saved copy and did not write a new one. |
| 3 · A second press during replay is ignored | Pass | The second press was requested 3 seconds into the batch. One correct batch arrived, then no frames for 16 seconds. |
| 4 · The field build stays idle | Pass | Two short presses, a 2-second hold and a 5-second hold. No frames were sent and both lights stayed off. |

The script checked the serial data and the flash. The tester confirmed the presses and the lights. All four tests also passed in the first round, but Test 3 needed a second run.

## Unexplained problems

| Problem | First round | Second round |
|---|---|---|
| Brownout message | In three of five runs, before the replay | Once, about 5.8 seconds into the passing run of Test 4 |
| No serial data | Not reported | The first attempt at Test 1 received no frames. The next one stopped because `esptool` received nothing. Test 1 passed after USB was reconnected. |
| Repeated frames | Frame 0 arrived 88 times in one run of Test 3, about 1 ms apart | Not seen |
| Null bytes | Thousands in some serial logs | At most two per log |
| Failed flashing | Stopped at 40% at 115200 baud, then worked at 57600 after USB was reconnected | Not reported. The field build was written on the first attempt at 57600 baud. |
| Light labels | The light labelled D27 blinks in the practice build, but the code blinks GPIO26 | Same |

**No cause is confirmed.** The board, its USB chip, the cable, the power supply, VirtualBox and the Linux driver have not been ruled out. The firmware waits 100 ms between frames, so it is an unlikely source of the repeated frames.

**Brownout.** The ESP32 prints this message when its supply voltage drops too low, and then restarts. What caused the drop is unknown. [Espressif](https://docs.espressif.com/projects/esp-faq/en/latest/development-environment/debugging.html#i-found-a-brownout-detector-was-triggered-failure-on-my-esp32-how-to-resolve-such-issue) suggests a stable supply and another USB cable. A restart would lose a recording in progress, so before testing capture, repeat Test 4 with another cable or port until several runs in a row show no brownout. By byte count, the serial log of Test 4 holds only this message and two null bytes. It has no startup text, so a restart during that test is not confirmed.

**Lights.** The labels or the wiring may be swapped. Check this before relying on the lights, because the field build uses GPIO27 to show a verified save.

## Laptop results

These checks run the same firmware sources with a simulated button, clock and flash. They test the logic, not the hardware. The test files are kept outside the repository.

The field build keeps two recordings, A and B. A stored selector says which one to replay.

| Area | What passed |
|---|---|
| Button | With the manual policy, a 999 ms press replays, 1000 and 2999 ms do nothing, and 3000 ms records. Contact bounce counts as one press. A press is ignored if the mode changes during it or if BOOT was held through a reset. |
| Two slots | Saves alternate A → B → A. An invalid recording, full storage or a failed readback keeps the old recording selected. |
| Selector | If the switch to the new slot cannot be confirmed, the save is reported as uncertain. An invalid selector at startup blocks replay, recording and writing. |
| Record and replay | With a stand-in for Member 1’s capture, a new recording replays correctly and survives a restart. A failed capture keeps the previous recording. |

## Not tested on the board yet

- **Real capture.** No CAN data has been recorded. This needs Member 1’s [capture](../1-capture/guide.md) and a verified [transmit lock](../shared/checklist.md#before-any-vehicle-connection).
- **Field button actions.** The tested field build has no button policy selected, so its replay and record presses have only run on a laptop.
- **Replacing a recording in real flash,** including a power cut during a save. This needs a desk build that uses the separate `ct_test` namespace. See the [replacement cases](../4-verification/guide.md#5--check-replacement-and-idle-behavior).
- **The Linux path.** The [two-export check](../4-verification/guide.md#3--prove-one-complete-desk-export) is still to do with this firmware.
- **Power from the car.** Every test used USB power.
- **Timing.** The code waits 100 ms between frames. The interval was not measured.
