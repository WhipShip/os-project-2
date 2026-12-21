# Member 2 · Persistent storage and one-shot replay

**Deliver** `stage-2/firmware/platformio.ini`, `src/main.cpp`, `src/mode.cpp` and `src/storage.cpp`. Your Stage 1 parser stays unchanged. This time you work on the ESP32. You need the board at the desk, with USB power only. No car is needed.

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

[env:field]
build_flags = -DCARTAP_FIELD
```

Check that exactly one build flag is defined. Practice never uses the controller. The field build handles **both** recording and replay at runtime. Leave it idle until one mode policy has been explicitly selected. Keep all references to `collect` out of the practice build. Only the practice build can refer to `_binary_practice_bin_start` and `_binary_practice_bin_end`. Your partner can finish capture later.

From the repo root, run `pio run -d stage-2/firmware -e practice`. After confirming the correct port with `pio device list`, add `-t upload --upload-port COM7` with your actual port. Never flash during a car connection.

## 2 · Separate the button from the operation

Write `read_mode` and `on_release` in `src/mode.cpp` using the declarations in [batch.hpp](../shared/batch.hpp). Keep `on_release` independent of Arduino so that you can test it in ordinary C++. Member 1 supplies the measured mode input and separate physical safety evidence.

1. Read BOOT on general-purpose input/output pin 0 with `INPUT_PULLUP`. Low means pressed. Ignore a button held through reset until it has been released. Require 50 milliseconds of stable input for both edges.
2. On a fresh press remember the qualified mode and `millis()`. Monitor the selection until release. A change, unknown value or conflict cancels this entire press even if the value stabilizes again.
3. On release, compute unsigned elapsed milliseconds by subtraction. In verified record or replay mode use that mode. In manual mode use the table below. Never trigger a short action at the start of a long press.
4. Validate the mode again before acting. A recording also needs Member 1’s physical lock sign-off. Ignore presses during a batch, then wait for release before arming again. Do not start the controller at boot.

| Stable mode | Press length after debounce | Action |
|---|---|---|
| Idle or cancelled | Any | None |
| Replay | Any | Read the selected batch or indicate empty |
| Record | Any | Start a fresh attempt if the gate passes |
| Manual | Under 1000 ms | Replay |
| Manual | 1000–2999 ms | None |
| Manual | 3000 ms or more | Record if the gate passes |

Use an explicit manual build policy only after deciding that automated sensing is unavailable. Never infer the presence of a laptop from an unconnected pin. If using the verified divider, accept only the measured stable bands. A verified independent switch must leave unqualified states idle.

Agree on visible indicators with Member 1. For example use GPIO26 blinking slowly for replay-ready, steady for record-ready, a distinct alternating pattern for manual, GPIO27 steady after verified save and rapid blinking on error. Both off means idle. Check the actual light polarity. Keep serial output reserved for complete frames.

## 3 · Keep two recordings safely

Random-access memory (RAM) loses its contents at reset. Non-volatile storage (NVS) keeps named byte sequences in flash. Arduino [Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/preferences.html) provides typed reads and writes. Follow the [shared selector contract](../shared/contract.md). Store 1792 bytes per slot and one unsigned byte for the selector. Use static buffers to avoid large stack allocations.

```cpp
#include <Arduino.h>
#include <Preferences.h>
#include "../../shared/batch.hpp"
#include "replay.hpp"

static cartap::Batch candidate{}, readback{};
```

**Practice.** Use only key `practice` in namespace `cartap`. Confirm it is genuinely absent before seeding from the embedded 1792 bytes. Verify the write and reload on the next boot without writing again. Use `load_practice`, never `load_active`, for USB practice. Keep replacement experiments in a separate disposable namespace such as `ct_test`, never in the field namespace.

**Field startup.** Check storage read-only. Do not create keys on boot. Read `active` with `getUChar("active", 255)`. A returned 255 is not proof of absence. Distinguish an absent key from an access error. When necessary use [NVS return codes](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/storage/nvs_flash.html) so only `ESP_ERR_NVS_NOT_FOUND` counts as missing. Check namespace open, key types and lengths. Never auto-format storage. Preserve older `capture` data for manual recovery. A verified 0 means empty. For 1 or 2, read only the corresponding `cap_a` or `cap_b`. Require the full count and validate every record with `encode_record` before using it.

**Each new record request.** Confirm storage is healthy, then call `collect(candidate)`. Failure leaves storage alone. Only after 128 valid frames and a stopped controller may you enter replacement. On the first successful collection only, verify the empty selector initialization described in the contract. The following is an outline for your own implementation.

```cpp
cartap::SaveResult cartap::replace_verified(const Batch &in) {
    // Re-read active and validate the candidate. Select the inactive key.
    // Write its bytes. Close, reopen, verify size, read, compare, validate.
    // Only then write the selector. Check it again after reopening.
    // If the selector write was attempted but cannot be confirmed, return uncertain.
    return SaveResult::failed;  // replace as you implement each path
}
```

| Step | Required result |
|---|---|
| `putBytes(target, in.bytes, BATCH_BYTES)` | Exactly 1792 written. Leave current slot untouched. |
| `getBytesLength` then `getBytes` into readback | Both return 1792 after reopen. |
| `memcmp` and per-record validation | Byte equality and all 128 valid. |
| `putUChar("active", next)` | Exactly one byte written. Only now may the selection change. |
| Reopen and read selector | The new value must match. Indicate success only then. |

Release every storage handle on all paths. If space is insufficient, stop and preserve the old recording. Do not erase it to make room. A selector write can take effect even when the following read fails. On uncertain status, block more writes, restart and verify the stored selection. Do not try to roll back blindly. If the selected data is invalid, preserve both and stay idle.

## 4 · Replay one batch

Reload the selected batch, especially after a failed capture. Never replay the scratch buffer left by a partial attempt. Validate all records before sending any. At 921600 baud, call `encode_record` into a 35-byte buffer and `Serial.write` exactly 34 bytes per record. Check the return value. Wait 100 ms between records. On a short write, stop and signal failure. Each new press starts at offset zero. Empty storage sends nothing.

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

## 6 · Integrate

Build `pio run -d stage-2/firmware -e field` when Member 1 supplies `collect`. Use the same field image across both power sources, never both supplies at once. [Run the replacement and idle cases](../4-verification/guide.md) before vehicle use. The original Stage 1 image accepts 49 records only. Keep it unchanged. Replay a field recording through the field build itself.

## Done when

- [ ] Practice survives reset and sends exactly one batch per press.
- [ ] Test 999, 1000, 2999 and 3000 ms manually selected events, a cancelled press, a held button through reset and a second press during replay.
- [ ] Successful replacements alternate A → B → A. A partial batch, timeout or failed candidate check never advances the selector.
- [ ] A selector readback failure reports uncertainty. Invalid startup data cannot trigger a write or CAN operation.

**Discussion** — “The button requests an action. The selector identifies the last committed recording. We never replace the selected bytes while preparing the next recording.”
