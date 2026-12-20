# Member 2 · Persistent storage and one-shot replay

**Deliver** `stage-2/firmware/platformio.ini`, `src/main.cpp` and `src/storage.cpp`. Your Stage 1 parser stays unchanged. This time you work on the ESP32. You need the board at the desk, with USB power only. No car is needed.

## 1 · Start with the practice build

Use the [shared contract](../shared/contract.md) and `stage-2/shared/batch.hpp`. From `stage-1/1-firmware/cartap-mini/firmware/` take the existing `include/replay.hpp` and `src/replay.cpp`. Put them in the same relative locations in the new firmware directory. They already implement `encode_record`. Do not copy the old continuously looping `main.cpp`.

Use the existing PlatformIO settings for `esp32dev`, Arduino, `espressif32` and monitor speed 921600. Create two environments, defaulting to practice. Only the practice environment embeds data. Copy `stage-2/shared/practice.bin` into the new firmware folder for that build. Use these settings as a starting point.

```ini
[platformio]
default_envs = practice

[env]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 921600

[env:practice]
build_flags = -DCARTAP_PRACTICE
board_build.embed_files = practice.bin
build_src_filter = +<*> -<capture.cpp>

[env:capture]
build_flags = -DCARTAP_CAPTURE
```

Select exactly one mode with compile-time conditions. Reject both or neither. Keep all references to `collect` out of the practice build. Only the practice build can refer to `_binary_practice_bin_start` and `_binary_practice_bin_end`. Your partner can finish capture later.

From the repo root, run `pio run -d stage-2/firmware -e practice`. After confirming the correct port with `pio device list`, add `-t upload --upload-port COM7` with your actual port. Never flash during a car connection.

## 2 · Understand what survives reset

Random-access memory (RAM) is temporary. Non-volatile storage (NVS) stores named values in flash. Arduino's [Preferences library](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/preferences.html) can store one binary value, called a blob. A namespace groups keys. Use namespace `cartap` and separate keys `practice` and `capture`. One blob holds all 1792 bytes. Never save the struct's pointer or store the 34-byte serial lines.

Keep your two batches in static storage. One is the input, the other holds readback. Large local arrays consume the task's limited stack.

```cpp
#include <Arduino.h>
#include <Preferences.h>
#include "../../shared/batch.hpp"
#include "replay.hpp"

static cartap::Batch batch{}, verify{};
static_assert(cartap::BATCH_BYTES == 128 * 14);
```

## 3 · Implement three operations

**Read.** Open the namespace and check `begin`. Return `LoadResult::error` on open failure. Distinguish a missing key from a wrong length. Never treat a failed read as permission to overwrite. Prefer a read-write namespace for first creation. An absent read-only namespace can itself fail to open.

```cpp
cartap::LoadResult cartap::load_once(const char *key, Batch &out) {
    // Open Preferences. Check isKey, then getBytesLength.
    // Require getBytes to return BATCH_BYTES. Close on every path.
    // Validate every 14-byte record with encode_record.
    return LoadResult::error;  // safe default until implemented
}
```

**Save once.** Require a confirmed missing key, a valid full batch and an open writable namespace. Refuse any existing key, including one with an unexpected length. Check `putBytes(key, in.bytes, BATCH_BYTES)` returns the full byte count. Close, reopen and load into `verify`. Require `memcmp(in.bytes, verify.bytes, BATCH_BYTES) == 0` before signaling success. No automatic erase, no per-frame writes and no write on every power-up.

**Replay once.** Validate the entire batch before emitting the first byte. Use a local `char line[35]`. For each record call `encode_record(in.bytes + 14*i, line)`. Write exactly 34 bytes with `Serial.write`. Check the result. Wait 100 milliseconds between lines. Finish the batch and return to waiting. A partial serial write is an error. Do not retry in the middle of a batch. Keep logs off the data port.

## 4 · Make the button behavior unambiguous

The BOOT button uses general-purpose input/output (GPIO) pin 0. Configure `INPUT_PULLUP`. A press reads low. Wait for a stable release after startup, then accept a press only after it remains stable for about 50 milliseconds. Re-arm only after release. Holding BOOT during reset can enter the bootloader.

| State at startup | Action |
|---|---|
| Practice key missing | Verify embedded size is 1792. Copy into the batch, validate, save once, read back, then wait. |
| Capture key missing | Arm and wait. BOOT calls Member 1's `collect` once. Save only on true. Signal successful save and stay idle until reset. |
| Selected key valid | Keep CAN off. One BOOT press sends exactly one batch. A second press starts again at record zero. |
| Invalid data or storage failure | Indicate error, preserve storage and do nothing else. |

Use the existing indicators on GPIO26 and GPIO27. Agree on armed, verified-save, replay-ready and failure indications with Member 1. For example, use 26 steady for armed, 27 steady for saved, 26 slowly blinking for ready and both blinking rapidly for failure. Confirm polarity at the desk. Do not use printed diagnostics on the frame stream.

## 5 · Prove persistence independently

1. Flash practice mode. Verify first-boot save. Remove USB power, reconnect, and verify the existing-key path. For stronger evidence, use a temporary desk-only build with seeding disabled and the same partition layout. It must load the saved key. Never erase storage.
2. Close serial monitors. Pass the CP2102 to the Ubuntu virtual machine. Stop any existing `ldattach` on this port for this raw check. Use the correct device name.
3. From the repository root run the following. Press BOOT once a few seconds after capture begins. Let the timeout finish. Do not press again.

```bash
sudo stty -F /dev/ttyUSB0 921600 raw -echo -crtscts cs8 -parenb -cstopb
sudo timeout 22 cat /dev/ttyUSB0 > /tmp/cartap-practice.raw
wc -lc /tmp/cartap-practice.raw
cmp /tmp/cartap-practice.raw stage-2/shared/practice.txt
```

Expect 128 lines, 4352 bytes and a silent comparison. If opening the port resets the board, keep the same reader open until startup ends and capture the next whole batch. Treat extra lines as a defect until identified. Verify holding the button never starts a second batch. Close the raw reader before Member 3 attaches.

## 6 · Integrate and protect the fallback

Build `pio run -d stage-2/firmware -e capture` only after Member 1 supplies `collect`. Confirm the no-traffic timeout with USB only. Hand back the board to Member 1 after the [joint checks](../shared/checklist.md).

For re-embedding an exported recording, use a private copy of the desk replay project. Stage 1 rejects files other than 49 records in `main.cpp` and `checks/format.cpp`. In the private copy support 49 or 128 complete records, reject other sizes, and iterate to the actual end. Never publish vehicle data or overwrite a known-good clip.

## Done when

- [ ] Practice works before Member 1 finishes. USB removal preserves all records.
- [ ] A single press yields exactly one matching batch. No writes on ordinary replay.
- [ ] A bad length or failed read preserves the original key. A failed capture saves nothing.
- [ ] The team can repeat a saved batch through the unchanged Stage 1 parser.

**Discussion** — “I keep capture and playback separate. The recording survives reset because we save one validated blob, read it back and compare every byte before declaring success.”
