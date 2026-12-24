# Member 1 · Passive CAN capture

Member 1's part starts with a received Controller Area Network (CAN) message and ends with 128 validated records in memory. The software is written and tested on a laptop. **It has not received a real CAN frame, and capture stays disabled** until the physical transmit lock is verified. Read the [shared contract](../shared/contract.md) first.

| Source | Purpose |
|---|---|
| [pack_record.hpp](../firmware/include/pack_record.hpp) | Checks one frame and packs it into 14 bytes. |
| [capture.cpp](../firmware/src/capture.cpp) | Runs the controller and fills one batch through `collect`. |
| [batch.hpp](../shared/batch.hpp) | Declares `Batch` and `collect` for both members. |
| [checks/pack.cpp](../firmware/checks/pack.cpp) | Laptop test of packing and the practice data. |
| [checks/collect.cpp](../firmware/checks/collect.cpp) | Laptop test of `capture.cpp` with a [simulated controller and clock](../firmware/checks/fake/). |
| [checks/simulate.cpp](../firmware/checks/simulate.cpp) | Laptop demonstration, from simulated CAN messages to serial lines. |

| Check | Status |
|---|---|
| Laptop tests of packing and collection | Passed |
| Laptop simulation, prerecorded and mixed messages | Passed |
| Simulated serial data through the Linux driver, display and exporter | Passed in an Ubuntu VM |
| `field` and `practice` builds | Compile with capture disabled |
| CAN reception on an isolated bench | Pending |
| Transmit lock, chip marking and wiring inspection | Pending |
| Mode input on GPIO32 | Pending |
| Authorized vehicle session | Pending |

> Start at the desk with the vehicle connector unplugged. Only you need the vehicle for the later recording session. Complete the [safety checklist](../shared/checklist.md) first.

## 1 · Pack a frame

The CAN transceiver receives electrical signals. The documented design uses an SN65HVD230, but the actual carrier-board chip marking and wiring still require verification. The ESP32 controller reconstructs frames. Espressif calls this controller the Two-Wire Automotive Interface (TWAI). Its driver puts messages into a receive queue, a buffer read in arrival order. Each message describes the identifier (ID), whether it is extended, its length and its bytes.

`pack_record` only handles numbers and memory. The driver calls stay in `capture.cpp`, so a laptop compiler can test the helper.

| Byte | Content |
|---|---|
| 0 | `F` for a standard ID, `E` for an extended ID |
| 1–4 | ID, most significant byte first (big-endian) |
| 5 | Payload length, 0–8 |
| 6–13 | Payload, with unused positions set to zero |

For ID byte index `i` from 0 to 3, the helper shifts by `24 - 8*i` bits and keeps the bottom eight bits. The driver's flag decides the format, never the numerical size of the ID. A small ID can still be extended.

All inputs are checked before the first write. An ID above `0x7FF` (standard) or `0x1FFFFFFF` (extended), a length above eight or a null data pointer with a nonzero length returns false and leaves the output unchanged. Values are never masked or clamped, because a changed ID or length would look like a real frame that never existed.

| Input | Expect |
|---|---|
| Standard `0x247`, length 5, `0C 17 32 00 00` | `46 00 00 02 47 05 0C 17 32 00 00 00 00 00` |
| Extended `0x1C4`, length 0 | `45 00 00 01 C4 00 00 00 00 00 00 00 00 00` |
| Standard `0x800`, extended `0x20000000` or length 9 | Rejected, output unchanged |

## 2 · Controller configuration

The code uses the legacy `driver/twai.h` interface. It is deprecated on the installed framework, so the field build prints a deprecation warning. Do not combine it with the newer on-chip driver.

The pins follow the team's [original assignments](https://github.com/WhipShip/os-project/blob/main/code/firmware/src/main.cpp). General-purpose input/output (GPIO) pin 4 is the controller transmit pin and 5 is receive. The controller configuration requires both. Never transmit. The pins and the rate of 500,000 bits per second are documented assumptions, not measurements. The 921600 serial setting is a separate link.

```cpp
twai_general_config_t general = TWAI_GENERAL_CONFIG_DEFAULT(
    GPIO_NUM_4, GPIO_NUM_5, TWAI_MODE_LISTEN_ONLY);     // TX pin, RX pin
general.rx_queue_len = 32;
general.tx_queue_len = 0;           // nothing is ever sent
const twai_timing_config_t timing = TWAI_TIMING_CONFIG_500KBITS();
const twai_filter_config_t filter = TWAI_FILTER_CONFIG_ACCEPT_ALL();
```

A zero transmit queue saves memory. Listen-only mode suppresses transmissions, acknowledgment bits and error frames. Also use the physically disabled transmitter specified in the checklist. Never copy the old desk transmission branch. See [Espressif's TWAI guide](https://docs.espressif.com/projects/esp-idf/en/v4.4.8/esp32/api-reference/peripherals/twai.html).

## 3 · Collect one batch

1. `collect(Batch &out)` first checks the hardware authorization. While `CARTAP_TX_LOCK_VERIFIED` is undefined, it returns false and never touches the controller.
2. Install the driver, then start it in listen-only mode. If start fails, uninstall and return false. No other mode is tried.
3. Receive one message at a time. A receive timeout means a quiet bus, so wait again. Any other driver error ends the attempt.
4. Skip remote transmission requests (`msg.rtr`), which carry no data. Pack everything else with `pack_record`. A rejected frame is not counted and the next one reuses its position.
5. Stop after exactly 128 valid frames, or fail at the 30-second deadline.
6. Stop and uninstall the controller as two separate steps, so a failed stop does not skip the uninstall.
7. Return true only for a full batch **and** a successful stop and uninstall. If cleanup itself fails, the result is false even with 128 records. The driver may then still be installed, and the next attempt can fail too.

A failed attempt can leave some records in the caller's buffer. Never use the buffer after a false result.

### Timing and resources

- One deadline of 30,000 ms covers the whole batch, counted from after the controller starts. Received frames never extend it.
- Each receive waits at most 100 ms, or the remaining time if that is shorter. The clock is checked again after each wait, and a frame returned at or past the deadline is not used.
- Elapsed time is the unsigned difference `millis() - start`, which stays correct when `millis()` wraps around to zero.
- The receive queue holds 32 messages and the transmit queue has length zero. On a busy bus the queue can fill and frames can be lost. A batch is 128 valid received frames, not proof of 128 consecutive frames on the bus.

### Working with Member 2

Member 2 owns BOOT, storage and replay. [main.cpp](../firmware/src/main.cpp) contains a weak `collect` that always fails. The normal (strong) definition in `capture.cpp` replaces it at link time in the field build.

The caller supplies the `Batch`. Member 2 passes a scratch buffer, separate from the replay buffer, and saves it only when `collect` returns true. A failed attempt leaves both stored slots untouched. `collect` never writes to flash or prints serial text.

Practice mode is USB-only, so its build excludes `capture.cpp` and contains no CAN code. The default field build compiles it but stays idle: no mode policy is selected, and the transmit lock is not marked as verified. The capture code is then unreachable, so the linker leaves it out of the default image. That build checks the code against the real driver header, not its behavior on the board.

## 4 · Verify the hardware before enabling capture

Check the [physical lock](../shared/checklist.md) with the lab supervisor. The earlier USB replay did not exercise the transceiver. Record the chip marking, switch routing, disable level through startup and reset, and evidence source in [verification.md](../shared/verification.md). Never use the transceiver MODE switch as a user input. It is reserved for the safety lock.

`CARTAP_TX_LOCK_VERIFIED` must stay undefined until this evidence has been independently checked. The flag only records that check. Software cannot establish electrical safety. `capture.cpp` accepts the value 1 and refuses to compile with 0 or any other value, so leave the flag out to keep capture disabled.

GPIO32 sensing is unverified. For automated selection, first verify that the pin actually connects to a protected divider. Leave it input-only without internal pulls. Measure USB-only and vehicle-equivalent bench ranges separately with the approved setup, including power-up. Do not apply vehicle voltage to a GPIO. Give Member 2 recorded units, the two disjoint stable bands, margin, settling window and out-of-range behavior. A low reading cannot prove a USB connection. A disconnected or floating input must not arm capture. Do not reuse an old threshold without evidence.

If this cannot be qualified, select a separate verified switch or use the explicit manual policy in the contract. Never change policies automatically when a sensor fails.

## 5 · Test

Run the laptop tests and the simulation with the [one command in the firmware README](../firmware/README.md#laptop-tests). They compile the real packing and collection code. The collection test replaces only the driver and the clock. It calls the function behind the gate directly, so the gate itself stays disabled. It covers full batches, invalid frames, the deadline, driver errors, cleanup and the disabled gate. It cannot show that the board receives CAN traffic or that the transmitter is off. USB replay does not show this either, because it never uses the transceiver.

### Simulation

`simulate.cpp` sends messages through a simulated controller into the real collection and packing code, then through the [shared encoder](../../lib/replay/src/) that the board uses for replay. No board, USB cable or CAN bus is involved.

| Step | Expected result |
|---|---|
| Production `collect` with the gate disabled | Refused, no driver call |
| 128 prerecorded messages from `practice.txt` | 1792 record bytes equal to `practice.bin`, 4352 serial bytes equal to `practice.txt` |
| 128 mixed messages among 40 that must be skipped | Only the 128 valid ones, including ID `0x1C4` in both formats |
| 60 messages, then silence | Rejected at the 30-second deadline |
| Driver error on message 41 | Rejected, controller removed |
| New attempt into the same buffer | 128 records, nothing left from the failure |

The expected bytes come from the practice files, from values written by hand and from a separate check of every field. Time is simulated, so the run takes seconds. The simulation does not cover storage, BOOT or the USB link. `simulate.cpp` calls the encoder directly instead of Member 2's `replay_once`.

### Linux path with simulated serial data

The simulation's serial output was also replayed in an Ubuntu 26.04 VM with kernel 7.0.0-48, using commit `ee1e22b` and Member 3's exporter at `9f426c0`. A program wrote one line every 100 ms to a virtual serial port. From there everything was real: the kernel line discipline, its CAN interface, the display and `--save 128`.

| Batch | Result |
|---|---|
| Prerecorded, twice | Both exports equal `practice.bin` |
| Mixed standard and extended IDs, twice | Both exports equal the simulated records. `0x1C4` stays distinct in both formats. |
| Mixed, plus one damaged line | Damaged line rejected, the 128 good frames exported |
| 60 frames, then silence | Exporter reports failure and leaves no file |

The kernel received exactly 700 frames with every error and drop counter at zero. The display text matched in raw and Toyota mode. This run used no ESP32, USB link, storage or BOOT button, so it does not replace the board checks below.

### On the board, with Member 2

With the vehicle unplugged and the hardware lock verified, use a controlled desk test of `collect` with no incoming traffic. Expect failure in about 30 seconds, shutdown and no write. Repeat with a known saved test batch. Verify that it still replays. While the physical gate is unverified, stay with the laptop tests. Never bypass the gate.

Then follow the [team checklist](../shared/checklist.md) for a supervised passive session. A gateway may expose no usable traffic. Keep the verified desk demonstration available. Never try to make an unknown bus respond.

## Done when

- [x] All packing and simulated collection cases pass and the field build compiles.
- [x] The simulation reproduces the practice records and serial lines exactly.
- [x] `collect` matches the agreed header and builds together with `main.cpp`.
- [ ] The transmit lock and the mode evidence are verified and documented separately.
- [ ] A quiet desk run on the board times out with no partial save.
- [ ] The board receives known frames on an isolated bench, and a second request starts from count zero.
- [ ] For a vehicle claim, a verified save survives loss of vehicle power and exports correctly.

**Discussion** — “Our controller accepts traffic passively. I preserve the frame format, ID, length and useful data. We collect a bounded batch before touching flash.”
