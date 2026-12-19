# Member 2 · Serial parser in C

**Your result** — Write one C function that accepts one incoming byte at a time. It reports success exactly once for a complete valid Controller Area Network (CAN) frame. You can finish and test the parser in ordinary Ubuntu userspace before the board or module exists.

| Input | Your files | Output |
|---|---|---|
| One byte and a serial error indicator | `module/wire.c`, shared [wire.h](../shared/wire.h), local `checks/parser.c` | A fully initialized Linux `struct can_frame` when the final line feed arrives |

All commands assume a fresh project named `cartap-mini`. Leave the previous CarTap project intact. The snippets show interfaces or individual steps. Comments indicate work for you to implement. The checks use ordinary function calls or captured files. No virtual CAN device or laptop playback program is needed.

## 1 · Prepare a user program first

A normal process runs in userspace. Kernel code runs with the operating system's privileges. Your parsing rules need no privileged operations. You will compile the **same** `wire.c` in both settings. In the real module Linux calls Member 3's function with chunks of bytes. Your function must preserve an incomplete line from one chunk to the next.

In Ubuntu, start in [stage-1/shared](../shared/) in your clone or in the extracted member ZIP. Install a C compiler and the headers that define the Linux userspace interfaces. No matching kernel build tree is needed for these checks.

```bash
sudo apt install build-essential linux-libc-dev
mkdir -p ~/cartap-mini/{module,checks}
cp wire.h ~/cartap-mini/module/
cp expected.txt clip.bin ~/cartap-mini/checks/
cd ~/cartap-mini
wc -lc checks/expected.txt
```

Expect 49 lines and 1666 bytes. Give Member 3 the same header immediately. It contains declarations only. Do not change its signature or layout privately.

```c
struct line_state {
    unsigned char bytes[33];
    unsigned int used;
    bool discard;
};

bool feed_byte(struct line_state *s, unsigned char byte,
               bool serial_error, struct can_frame *out);
```

- `s` points to the current port's persistent state. `used` counts bytes already stored. `discard` means the current line cannot be trusted. Member 3 initializes the state to zero once per attachment.
- `byte` is one incoming value. `serial_error` means the serial subsystem marked it unreliable.
- `out` points to memory owned by the caller. Write one complete result there only on success. The caller ignores it on false. Never return an address into your local stack.
- Never use a global line buffer. Two ports could interleave input. Never allocate memory or print in the byte loop.

## 2 · Learn the line format

The Stage 1 board is powered by Universal Serial Bus (USB) only, disconnected from the car. A frame includes an identifier (ID), length and data. A byte is eight bits. A hexadecimal digit represents four bits. The text `06` consists of two characters. Your parser must reconstruct one byte with numeric value six. All offsets below start at zero.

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

The marker line has length five. Its last two useful bytes are zeros. Determine length exclusively from offset 12. The supplied capture has no status lines. Drop old `$S` status messages without publishing them.

## 3 · Decode an already complete line

Start `module/wire.c` with the shared header. `__KERNEL__` is set by the kernel build. Ordinary C and kernel C use different include paths for memory functions.

```c
#include "wire.h"
#ifdef __KERNEL__
#include <linux/string.h>
#else
#include <string.h>
#endif

static int digit(unsigned char c) {
    if (c >= '0' && c <= '9') return c - '0';
    /* Map A through F to 10 through 15. */
    return -1;
}
```

Write a private helper such as `static bool parse_line(const unsigned char *b, unsigned int n, struct can_frame *out)`. Keep it out of the shared header. Implement these in order.

1. Require `n == 33` before indexing. Verify `$`, F or E and all four commas. There is no trailing zero byte. Do not use `strlen`, `strcpy` or `%s`.
2. Decode each digit. Store `digit` results in signed `int` so −1 remains an error. For an ID use a 32-bit unsigned accumulator initially zero. Each valid digit adds four bits via `id = (id << 4) | (unsigned int)d`. For a byte combine `(high << 4) | low` only after both are valid. Check all 16 data characters, including unused pairs.
3. Check the two checksum digits and compare their numeric byte with your XOR of the 29 original characters. Validate the length and ID ranges. Reject anything outside the table.
4. Create a zero-initialized local `struct can_frame`. Set `can_id` to the numeric ID, adding `CAN_EFF_FLAG` with bitwise OR for extended frame format. A small extended ID must remain extended. Set `len` and copy only that many decoded bytes. Leave unused bytes zero. Match the reference parser by ignoring unused pairs' values after validating syntax and checksum.
5. Assign the whole local frame to `*out` only at the end. The kernel module will place it in a network packet.

For the worked example, `"000001C4"` becomes the integer 452, `'8'` becomes 8 and the first two output bytes are `0x06` and `0x76`. Your job ends at these bytes.

## 4 · Handle arbitrary chunks safely

A serial callback might carry part of a line or many lines. A state machine stores the current situation and defines a transition for each event. Start with `struct line_state s = {0};` in the test program. Preserve it across chunks. Implement this table **top to bottom** in `feed_byte`.

| First matching event | Update | Return |
|---|---|---|
| Serial error, even on a newline | Clear `used` and set `discard`. The marked byte is unreliable. | false |
| Clean line feed | Parse only if not discarding and `used == 33`. Save the result, then reset both fields unconditionally. | Saved result or false |
| Currently discarding | Ignore the byte. | false |
| Already holding 33 bytes | Do not write. Enter discard mode until a clean line feed. | false |
| Any other byte | Write at `bytes[used]`, then increase `used` by one. | false |

Check the invariant `used <= 33` after every call. An array of 33 bytes has indices 0–32. A clean newline after 33 bytes is success-candidate input. An ordinary byte at that point would be an out-of-bounds write. Do not restart halfway through a damaged line on another dollar sign.

```c
bool feed_byte(struct line_state *s, unsigned char byte,
               bool serial_error, struct can_frame *out)
{
    /* Handle a flagged byte first. */
    if (byte == '\n') {
        /* Decide whether to call parse_line, then reset and return. */
    }
    /* Discard, reject overflow, or append exactly one byte. */
    return false;
}
```

## 5 · Test independently in Ubuntu

In `checks/parser.c` include `<assert.h>`, `<stdio.h>`, `<string.h>` and `"wire.h"`. A failed `assert` stops a test at the violated condition. Keep these calls in the user program. Never compile the test's `main` into the module.

### First proof · split the example

```c
int main(void) {
    struct line_state s = {0};
    struct can_frame f = {0};
    const char a[] = "$F,000001C4,8,0676000000000049,2E\n";
    for (unsigned int i = 0; i < 7; ++i)
        assert(!feed_byte(&s, a[i], false, &f));
    assert(s.used == 7);
    /* Feed indices 7 through 33. Only index 33 may return true. */
    /* Check f.can_id, f.len, all eight bytes and reset state. */
}
```

The literal occupies 35 bytes in memory. Feed `sizeof a - 1` total bytes. The compiler's terminating zero is outside the protocol. Use `memcmp` for the payload. Compare all fields instead of checking only the return count.

```bash
cc -std=c11 -Wall -Wextra -Werror -g -Imodule \
   module/wire.c checks/parser.c -o check-parser
./check-parser && echo 'Parser checks passed'
```

For a second local build add `-fsanitize=address,undefined -fno-omit-frame-pointer` to that compiler command. These diagnostics help catch invalid memory access or undefined arithmetic in the ordinary C check.

### Second proof · boundaries and recovery

Use each text row followed by exactly one LF. The invalid range and lowercase rows have **correct checksums** so a checksum-only parser would fail this exercise. After every rejected row feed one good line with the same state. Require exactly one success, on the good line's LF.

| Printable bytes | Expected |
|---|---|
| `$F,00000247,5,0C17320000000000,2A` | Length 5. Last three storage bytes zero. |
| `$E,000001C4,0,0000000000000000,2F` | Extended flag set, length zero, data all zero. |
| `$F,000007FF,0,0000000000000000,5D` | Largest standard ID accepted. |
| `$E,1FFFFFFF,8,FFFFFFFFFFFFFFFF,26` | Largest extended ID accepted. |
| `$F,00000800,0,0000000000000000,52` | Reject standard ID overflow. |
| `$E,20000000,0,0000000000000000,5B` | Reject extended ID overflow. |
| `$F,000001C4,9,0676000000000049,2F` | Reject length 9. |
| `$F,000001c4,8,0676000000000049,0E` | Reject lowercase. |
| `$F,000001C4,8,0676000000000049,2F` | Reject incorrect checksum. |

Also try a blank line, a missing comma, 100 printable bytes then LF, two valid lines back to back, and a serial error at data offset 15. A flagged LF must keep discarding until the next **clean** LF. Test that distinction separately.

### Third proof · the whole shared recording

In your checker open `checks/expected.txt` and `checks/clip.bin` with `"rb"`. Read the text with `fgetc` into an `int` so you can detect end of file before conversion to a byte. On every successful `feed_byte` read exactly 14 comparison bytes from the binary file. Compare tag at offset 0, ID in big-endian bytes 1–4, length at 5 and data at 6–13. This is a file comparison, never a serial feed.

| Check | Expected |
|---|---|
| Accepted lines and useful bytes | 49 frames, 389 bytes |
| IDs | One `247`, 24 `1C4`, 24 `0B4`, all standard |
| End state | Both files exhausted, `used == 0` and `discard == false` |

## Handoff and discussion

- [ ] The test compiles with warnings treated as errors. Every assertion actually runs.
- [ ] All 49 frames match. Bad data cannot produce an extra frame or corrupt the following valid line.
- [ ] Give Member 3 `wire.c` and the unchanged `wire.h`. Member 3 adds `wire.o` to the module build. Keep `checks/parser.c` separate.
- [ ] On the real board run `candump can0`. If it differs, compare Member 1's captured lines against `expected.txt` before changing the parser.

**Explain aloud** — “I preserve up to 33 printable bytes across callbacks. A clean line feed is the only point where I may release a frame. Overflow or a serial error makes me discard through the next clean boundary.”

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
