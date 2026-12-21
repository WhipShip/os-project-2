# Member 1 · ESP32 recording replay

**Board check complete.** [Member 1’s verified procedure](verification.md) used the Ubuntu VM and `esptool --no-stub`. The Windows upload below is an alternative. If the correct image is already running, skip flashing and check the serial output. Physical timing was inconclusive. The [team hardware check](../3-driver/verification.md#hardware-sign-off) is still pending.

**Your result** — The ESP32 repeatedly reads 49 stored frames and sends one exact text line per frame over Universal Serial Bus (USB). Your independent proof is a byte-for-byte comparison with [expected.txt](../shared/expected.txt). You need no kernel module or translator.

> **Desk only.** Leave the On-Board Diagnostics II (OBD-II) plug disconnected. Use USB power alone. Do not start the Controller Area Network (CAN) controller, add a resistor, connect a vehicle supply or call any bus transmit function. All outgoing bytes in this exercise go to the laptop.

| You receive | You write | You deliver |
|---|---|---|
| [clip.bin](../shared/clip.bin) and [expected.txt](../shared/expected.txt) | `firmware/platformio.ini`, `firmware/include/replay.hpp`, `firmware/src/replay.cpp`, `firmware/src/main.cpp` | The flashed board, your source, and one complete capture that passes `cmp` |

All commands assume a fresh project named `cartap-mini`. Leave the previous CarTap project intact. The snippets show interfaces or individual steps. Comments indicate work for you to implement. The checks use ordinary function calls or captured files. No virtual CAN device or laptop playback program is needed.

## 1 · Understand the two representations

A CAN data frame includes an identifier (ID), length and useful data bytes. An ID identifies a message definition. You preserve those fields without interpreting vehicle signals. Flash is memory on the ESP32 that persists through a power cycle. Firmware is the program stored there. You will embed a file in that program at build time.

A byte holds eight bits. One hexadecimal digit represents four bits. The number `0x76` is one byte. The printed characters `7` and `6` occupy two. **Your main job is to convert binary records to printable characters.** Serial is a sequence of bytes, so the receiving end needs a reliable boundary after each frame.

On Ubuntu, start in [stage-1/shared](../shared/) in your clone or in the extracted member ZIP. Keep the original line endings. The `$HOME` variable names your home directory.

```bash
mkdir -p ~/cartap-mini/firmware/{include,src} ~/cartap-mini/checks
cp clip.bin ~/cartap-mini/firmware/
cp expected.txt ~/cartap-mini/checks/
cd ~/cartap-mini
wc -c firmware/clip.bin checks/expected.txt
od -An -tx1 -v -w14 -N42 firmware/clip.bin
```

Expect 686 and 1666 bytes. `od` displays bytes without interpreting them as text. The second row is the one everyone will trace.

```text
46 00 00 01 c4 08 06 76 00 00 00 00 00 49
```

| Zero-based offset | Count | Meaning | Second record |
|---|---:|---|---|
| 0 | 1 | Character F for standard or E for extended | `46` hex is F |
| 1–4 | 4 | Unsigned ID, most significant byte first, called big-endian | `00 00 01 C4` → `0x1C4` |
| 5 | 1 | Binary length from 0 to 8 | `08` |
| 6–13 | 8 | Data, followed by zeros if shorter than eight bytes | `06 76 00 00 00 00 00 49` |

This is a new team recording format. It has no header, separators or timing fields. Record number `i` starting at zero begins at `14 * i`. The file contains `686 / 14 = 49` records. Check for zero size or a remainder before indexing. Never cast the file address to a C++ structure. Compilers can insert padding and the processor may store integers in a different order.

## 2 · Write the portable part first

Put this declaration in `firmware/include/replay.hpp` with `#pragma once` and `#include <stdint.h>`. Define it in `firmware/src/replay.cpp`, which includes that header. Use only ordinary C++ here so a laptop can run the same function. The caller guarantees that at least 14 input and 35 output bytes are available. Array parameters alone do not enforce sizes.

```cpp
bool encode_record(const uint8_t record[14], char line[35]);
```

1. Validate the type and length. Accumulate the ID using a `uint32_t` (unsigned 32-bit integer) initially zero. For each of bytes 1–4, shift the old number left by eight then combine it with the next byte using bitwise OR. The update is `id = (id << 8) | record[i]`. Check its range using the wire table below.
2. Reject a nonzero byte beyond the useful length. Zero **inside** the useful data is valid. The first record's length is five even though the last two useful bytes are zero.
3. Write a helper that encodes one byte at a time. Input `0xAF` should give the characters A and F. Right shift by four selects the top half. Bitwise AND with `0x0F` selects the bottom half.

```cpp
static void hex_pair(char *out, uint8_t value) {
    const char digits[] = "0123456789ABCDEF";
    out[0] = digits[value >> 4];
    // Write out[1] using the lower four bits.
}
```

4. Fill all fixed characters. Encode ID byte `record[1+i]` at `line + 3 + 2*i` for `i = 0..3`. Encode data byte `record[6+i]` at `line + 14 + 2*i` for `i = 0..7`. For a single length digit add the binary length to `'0'`. Calculate the checksum last. Return false on any failure.

### Output contract

Use the **American Standard Code for Information Interchange (ASCII)** character values. Offsets start at zero. The reference [formatter](https://github.com/WhipShip/os-project/blob/main/code/firmware/include/cartap_wire.h) and [parser](https://github.com/WhipShip/os-project/blob/main/code/module/cartap_proto.h) agree on these positions.

```text
$F,000001C4,8,0676000000000049,2E
```

A single line feed (LF, byte `0x0A`) follows `2E`. There are 33 printable bytes. No carriage return (CR, `0x0D`), space, null terminator or literal backslash is sent.

| Byte offsets | Width | Example | Rule |
|---|---:|---|---|
| 0 | 1 | `$` | Required start marker |
| 1 | 1 | `F` | `F` standard 11-bit ID or `E` extended 29-bit ID |
| 2 | 1 | `,` | Separator |
| 3–10 | 8 | `000001C4` | Uppercase hexadecimal, leading zeros. Maximum `000007FF` for F or `1FFFFFFF` for E |
| 11 | 1 | `,` | Separator |
| 12 | 1 | `8` | Data length code (DLC), one digit `0` through `8` in this subset |
| 13 | 1 | `,` | Separator |
| 14–29 | 16 | `0676000000000049` | Eight pairs of uppercase hexadecimal digits in bus order. Write zero pairs after the useful data. |
| 30 | 1 | `,` | Final separator, outside checksum |
| 31–32 | 2 | `2E` | Uppercase hexadecimal checksum |
| 33 | 1 | `0x0A` | LF only |

**Checksum.** Start an unsigned byte at zero. Apply bitwise exclusive OR (XOR, C operator `^`) to the **character bytes** at offsets 1 through 29 inclusive. XOR sets each result bit if the two input bits differ. Include the commas at 2, 11 and 13. Exclude `$`, offset 30 and everything after it. In `06` the inputs are `0x30` and `0x36`. A checksum detects some corruption. It cannot prove a signal is meaningful.

Use `line[34] = '\0'` for local debugging only. The transmitted size stays 34. Do not use `println` or send labels to this port.

## 3 · Test the formatter without hardware

Create `checks/format.cpp`. Include `<cstdio>` and `"replay.hpp"`. This small check converts a file once and exits. It has no timing, socket or serial code.

```cpp
int main() {
    uint8_t rec[14];
    char line[35];
    // Read 14 bytes at a time from stdin with std::fread.
    // Zero read at clean EOF ends the loop. Reject a partial read.
    // Call encode_record. Return a nonzero status on failure.
    // Write exactly 34 bytes to stdout with std::fwrite; check its result.
    // Require exactly 49 records for this particular fixture.
}
```

Here standard input (`stdin`) receives file data. Standard output (`stdout`) goes into the comparison file. Send diagnostics to standard error. End of file (EOF) is normal only at a record boundary. Use `std::fread(rec, 1, sizeof rec, stdin)` so the return value counts bytes. From `~/cartap-mini` in Ubuntu run each step after the previous one succeeds.

```bash
sudo apt install build-essential
c++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/include \
    firmware/src/replay.cpp checks/format.cpp -o check-format
./check-format < firmware/clip.bin > checks/actual.txt
wc -lc checks/actual.txt
cmp checks/expected.txt checks/actual.txt && echo '49 lines match'
```

Expect 49 lines and 1666 bytes. With a temporary copy of one input record, test length 9, an invalid tag, ID `0x800` with F and short input. Each must fail without transmission. For the valid extended case `45 00 00 01 C4 00 00 00 00 00 00 00 00 00` expect `$E,000001C4,0,0000000000000000,2F` followed by a line feed.

## 4 · Embed the recording on the board

Move the same `firmware` folder to the Windows project root. Use the existing PlatformIO terminal. PlatformIO compiles your files, links them into one firmware image and uploads that image. The [reference configuration](https://github.com/WhipShip/os-project/blob/main/code/firmware/platformio.ini) identifies the board and framework. Add the [binary embedding option](https://docs.platformio.org/en/latest/platforms/espressif32.html#embedding-binary-data) in `firmware/platformio.ini`.

```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 921600
board_build.embed_files = clip.bin
```

Place `clip.bin` next to `platformio.ini`. The linker exposes its first byte and its end address, one byte past the file. The names below depend on this spelling and location. In `firmware/src/main.cpp` write the following outline.

```cpp
#include <Arduino.h>
#include "replay.hpp"
extern const uint8_t first[] asm("_binary_clip_bin_start");
extern const uint8_t limit[] asm("_binary_clip_bin_end");

static size_t offset = 0;
static bool ready = false;
void setup() {
    Serial.begin(921600);
    // Get the byte span from limit and first. Validate the entire clip.
    // Set ready only after every record passes.
}
void loop() {
    // If not ready, wait briefly and return.
    // Encode first + offset into a 35-byte array. Stop on failure.
    // Write exactly 34 bytes. Advance by 14, wrap at the end, wait 100 ms.
}
```

Arduino calls `setup` once per reset and `loop` repeatedly. `static` keeps the offset between calls. Use `Serial.write(reinterpret_cast<const uint8_t *>(line), 34)` and check the result. Put `delay(100)` between records. The 100 millisecond interval gives approximately ten frames per second and a 4.9 second cycle. The serial link runs at 921600 baud with eight data bits, no parity and one stop bit. That rate controls the individual bits, independently of your replay interval.

Release the device from VirtualBox before uploading. On Windows run the following from the folder containing `firmware`. Replace `COM7` with the Silicon Labs CP2102 port listed on your machine.

```powershell
pio run -d firmware
pio device list
pio run -d firmware -t upload --upload-port COM7
```

Upload the built firmware. Never write `clip.bin` directly to a flash address. Close any Windows serial monitor afterward.

## 5 · Prove board output independently

In the Ubuntu virtual machine (VM) select **VirtualBox → Devices → USB → Silicon Labs CP2102** as in [the tested setup](https://github.com/WhipShip/os-project/blob/main/run-with-esp32.md). The bridge normally appears as `/dev/ttyUSB0`. Substitute its actual name. Check that no old CarTap service, `ldattach` process or monitor owns the port. If one does, stop that specific session first.

```bash
cd ~/cartap-mini
lsusb -d 10c4:ea60
ls -l /dev/ttyUSB*
sudo fuser -v /dev/ttyUSB0
sudo stty -F /dev/ttyUSB0 921600 raw -echo -crtscts cs8 -parenb -cstopb
sudo timeout 15 cat /dev/ttyUSB0 > checks/bench.raw
```

The timeout is intentional. Raw mode prevents terminal character conversion. Opening the port may reset the board. Capture from the first complete marker and compare **unaltered bytes**, including line endings.

```bash
python3 - <<'PY'
from pathlib import Path
raw = Path('checks/bench.raw').read_bytes()
want = Path('checks/expected.txt').read_bytes()
assert len(want) == 1666
start = raw.find(want[:34])
assert start >= 0, 'No complete marker'
assert raw[start:start+len(want)] == want, 'First full cycle differs'
print('PASS: one full hardware cycle')
PY
```

| If this fails | Inspect first |
|---|---|
| No `pio` or no port | Open the PlatformIO terminal. Check Windows owns the CP2102 and the cable carries data. |
| Undefined linker symbol | Check the file location, spelling, binary embed setting and active build environment. Clean and rebuild. |
| Empty capture | Check USB ownership, old automatic attachment, the correct port and the `ready` flag. |
| Wrong lines | Use `od -An -tx1 -N 136 checks/bench.raw`. Look for an extra `0d` or `00`, and verify checksum boundaries. |

## Handoff and discussion

- [ ] Laptop conversion matches all 49 lines. Invalid input cannot reach the serial write.
- [ ] After a power cycle, the physical board passes the raw comparison.
- [ ] Send Member 2 the actual capture and tell Member 3 the device path. Leave the board in the VM with the serial port free.

**Explain aloud** — “I store 14 binary bytes per record. I convert them to 33 printable characters plus one line feed. The ESP32 controls replay timing. Its CAN peripheral stays off throughout Stage 1.”

## Final team check

Keep the car disconnected. Use the physical ESP32 playing the embedded recording. Member 1 closes all serial monitors and passes the Silicon Labs CP2102 to Ubuntu. Member 3 loads the **combined** module, attaches it to the actual port and brings up the resulting interface. Member 2 starts `candump can0`. Member 4 starts `./translate can0 --toyota-example` from the project root in a second reader terminal. Substitute the actual interface name.

Wait for the unique five-byte marker. Both readers can join midway through the loop. Compare the same three consecutive frames in each window.

```text
247  [5]  0C 17 32 00 00            raw
1C4  [8]  06 76 00 00 00 00 00 49   1292.19 rpm
0B4  [8]  00 00 00 00 A9 0B C0 30   30.08 km/h
```

The last column belongs to the translator. These values are example interpretations in revolutions per minute and kilometres per hour using the [reference Corolla signal map](https://github.com/WhipShip/os-project/blob/main/code/dashboard/dbc/toyota_corolla_opendbc.dbc). The [recording comes from a Prius](https://github.com/Tombasium/OBD2-Prius3-Python/blob/master/candump-2019-10-04_125707%20-%20Copy.log), lines 40000–40549, selecting the first marker and the two signal identifiers. It has 49 frames at a deliberately slowed pace. It does not establish the mapping for your car.

Stop the translator. Raw reception should continue. Stop the raw reader, then Member 3 brings the link down, detaches and unloads. **This is the kernel demonstration.** The kernel owns the serial receive callback, creates a network device and distributes validated frames to independent sockets. Computing the numbers alone would not require kernel space.
