# Member 4 · Terminal translator in C

**Your result** — A Linux program that reads one Controller Area Network (CAN) frame at a time, always shows useful raw bytes and optionally interprets two signals. You can complete the decoder, verify its arithmetic and test socket error handling without a board or kernel module.

| You receive | You own | You deliver |
|---|---|---|
| Linux's standard `struct can_frame` | `user/show.h`, `user/show.c`, `user/translate.c`, `checks/decoder.c` | `./translate can0` for raw output and `./translate can0 --toyota-example` for the demonstration |

All commands assume a fresh project named `cartap-mini`. Leave the previous CarTap project intact. The snippets show interfaces or individual steps. Comments indicate work for you to implement. The checks use ordinary function calls or captured files. No virtual CAN device or laptop playback program is needed.

## 1 · Start from the kernel boundary

The ESP32 replays a recording over Universal Serial Bus (USB). Member 2 parses the text. Member 3's driver publishes validated frames to Linux's CAN networking interface, SocketCAN. Your program runs in userspace, where an error typically affects your process rather than the operating system. You only open a CAN socket. Leave the serial port to the driver.

A socket is an endpoint for receiving messages. Linux gives your program a small integer called a file descriptor. `read` uses that number to select the socket. Unlike reading raw serial bytes, a Classical CAN socket provides a whole frame per successful full-size read.

Keep the vehicle disconnected and use only USB power during Stage 1. In Ubuntu start with these commands. The user headers come with `linux-libc-dev`. You do not need the guest kernel build tree to develop the decoder.

```bash
sudo apt install build-essential linux-libc-dev can-utils iproute2
mkdir -p ~/cartap-mini/{user,checks}
cd ~/cartap-mini
grep -A 14 '^struct can_frame {' /usr/include/linux/can.h
```

Use `#include <linux/can.h>`. Linux already defines the structure. Its [standard Classical CAN layout](https://github.com/torvalds/linux/blob/v7.0/include/uapi/linux/can.h) occupies 16 bytes. The wire text, recording on disk and socket frame all have different lengths.

| Byte offsets | Member | Meaning |
|---|---|---|
| 0–3 | `can_id` | 32-bit integer in the computer's native byte order. Contains an identifier (ID) plus flags. |
| 4 | `len` | Count of meaningful payload bytes, 0–8. |
| 5–7 | Other fields | Padding, reserved space and optional extra length information. Ignore here. |
| 8–15 | `data[8]` | Payload in bus order. Index 0 is the first payload byte. Only the first `len` bytes are meaningful. |

A flag is one designated bit. A mask keeps the bits you want using bitwise AND (`&`). For example, `f->can_id & CAN_EFF_FLAG` is nonzero if the extended frame format flag is set. It need not equal one. The mask for a standard frame format ID is `CAN_SFF_MASK`. For an extended ID use `CAN_EFF_MASK`. Never infer the format from how small the number is.

The flags for an error (`CAN_ERR_FLAG`) or a remote transmission request (`CAN_RTR_FLAG`) exclude a frame from our data display. Even when the current driver never emits them, your decoder should avoid reading their bytes as a vehicle measurement.

## 2 · Work out two examples on paper

A signal definition describes which bits belong to a measurement, their order, whether they can be negative, a scale factor and an offset. A hexadecimal digit holds four bits, so `06 76` is two bytes. Big-endian means the first byte has greater numerical weight. Combine two unsigned bytes as `256 × high + low`.

| Signal | Standard ID | Required length | Payload bytes, starting at zero | Interpretation |
|---|---|---:|---|---|
| Engine speed | `0x1C4`, decimal 452 | 8 | 0 and 1 | Signed 16-bit big-endian × 0.78125 revolutions per minute (RPM) |
| Vehicle speed | `0x0B4`, decimal 180 | 8 | 5 and 6 | Unsigned 16-bit big-endian × 0.01 kilometres per hour (km/h) |

These rules come from the [reference CAN database file](https://github.com/WhipShip/os-project/blob/main/code/dashboard/dbc/toyota_corolla_opendbc.dbc), message definitions 452 and 180. The previous [dashboard server](https://github.com/WhipShip/os-project/blob/main/code/dashboard/server.py) also received socket frames. Here two explicit rules replace the full decoder and web server.

### Engine speed

```text
Index     0  1  2  3  4  5  6  7
Data     06 76 00 00 00 00 00 49
          └──┘
```

`0x06` is 6 and `0x76` is 118. Combining them gives `6 × 256 + 118 = 1654`. Signed 16-bit two's complement represents −32768 through 32767. If the combined unsigned value is 32768 or larger, subtract 65536 using a wider signed integer. Here 1654 stays positive. Multiply by 0.78125 to get 1292.1875. Printing two decimal places gives **1292.19 RPM**.

### Vehicle speed

```text
Index     0  1  2  3  4  5  6  7
Data     00 00 00 00 A9 0B C0 30
                         └──┘
```

`0x0B` is 11 and `0xC0` is 192. Combining them gives `11 × 256 + 192 = 3008`. The value is unsigned, so no sign adjustment applies. Multiply by 0.01 to obtain **30.08 km/h**. The final byte `30` is outside this signal.

The ID alone is insufficient to establish a mapping across vehicles. Default to raw output. Label the interpretation explicitly when enabled. The database does not supply a coolant temperature rule. Do not request diagnostic data or send frames.

## 3 · Build a pure decoder

Keep display logic independent of reading the socket. In `user/show.h` declare a function that accepts a pointer to a frame and a switch controlling the example profile. `const` means this function should not change the frame.

```c
#pragma once
#include <stdbool.h>
#include <linux/can.h>
void show(const struct can_frame *f, bool toyota);
```

In `user/show.c` include `"show.h"` and `<stdio.h>`. Write a helper that returns a combined unsigned value. The cast before shifting makes the arithmetic unsigned. The sign conversion belongs only in the engine rule.

```c
static unsigned int big16(const unsigned char *p) {
    unsigned int high = (unsigned int)p[0] << 8;
    /* Combine high with p[1] and return the result. */
}
```

Then write `show` in this order. A guard is an early return that prevents later code from using invalid input.

```c
void show(const struct can_frame *f, bool toyota) {
    /* Guard against len > 8, error frames and remote requests. */
    bool ext = (f->can_id & CAN_EFF_FLAG) != 0;
    canid_t id = f->can_id & (ext ? CAN_EFF_MASK : CAN_SFF_MASK);
    /* Print the format, id, length and f->len raw bytes. */
    /* Decode only if toyota, standard format and length exactly eight. */
    /* End every accepted frame with a newline, including raw fallback. */
}
```

1. Print standard IDs with `%03X` and extended IDs with `%08X`. Use `%02X` for each byte. Cast arguments to `unsigned int` when using those formats. Never print binary data with `%s`.
2. For `0x1C4` pass `&f->data[0]` to `big16`. Store the result in a signed `int` on Ubuntu before subtracting 65536 when appropriate. If negative, show an implausible-value warning and raw bytes.
3. For `0x0B4` pass `&f->data[5]`. Multiply using a decimal floating-point constant. Use `%.2f` with a `double` for both displayed values. Integer division would discard the fraction.
4. Print raw only for other IDs, extended frames, other valid lengths or the disabled profile. No default zero measurements. No old readings retained.

## 4 · Prove the decoder without the driver

Create `checks/decoder.c`. It calls your real display function on fixed inputs. It never opens a socket, transmits frames or generates a stream.

```c
#include "show.h"
int main(void) {
    struct can_frame engine = {
        .can_id = 0x1C4, .len = 8,
        .data = {0x06, 0x76, 0, 0, 0, 0, 0, 0x49}
    };
    show(&engine, false);
    show(&engine, true);
    /* Add the speed and five-byte examples. */
    /* Change one field at a time for the guard cases below. */
}
```

C integer literals beginning with a zero can be octal. Use `0x` for hex data such as `0x76`. The first two calls must print the same raw data. Only the second may print the scaled value.

```bash
cc -std=c11 -Wall -Wextra -Werror -Iuser \
   user/show.c checks/decoder.c -o check-decoder
./check-decoder
```

| Test | Expected result |
|---|---|
| Engine example, profile enabled | `1292.19 RPM` |
| Speed example, profile enabled | `30.08 km/h` |
| `0x247`, length 5, `0C 17 32 00 00` | Exactly five raw bytes, preserving useful zeros |
| Engine with `CAN_EFF_FLAG` added | Extended raw output only |
| Engine with length 1, then 0 | Only the available raw bytes. No RPM. |
| Engine with first two bytes `FF FF` | Raw signed value −1, flagged as implausible |
| Length 9 or error/remote flag | Skip without reading outside the array |

Use a fresh copy of the original frame for each variation. Test `big16` with `01 00` if you suspect byte order. It must yield 256. For a stronger check save output with `./check-decoder > checks/seen.txt`, write your expected lines independently, and run `diff -u checks/want.txt checks/seen.txt`.

## 5 · Add the real socket

Create `user/translate.c`. Include `"show.h"`, `<linux/can/raw.h>`, `<sys/socket.h>`, `<net/if.h>`, `<unistd.h>`, `<errno.h>`, `<string.h>` and `<stdio.h>`. Use `int main(int argc, char **argv)`. The argument count includes the program itself.

1. Require an interface argument. Accept only one optional argument, exactly `--toyota-example`. Compare text with `strcmp`. Unknown arguments should print usage and return nonzero.
2. Resolve the interface name with [if_nametoindex](https://man7.org/linux/man-pages/man3/if_nametoindex.3.html). Zero means lookup failed. Stop immediately because binding to index zero could accept data from all CAN interfaces.
3. Open a socket with the CAN address family (`AF_CAN`), raw type (`SOCK_RAW`) and raw CAN protocol (`CAN_RAW`). Raw here means you receive the frame fields directly. A negative result signals failure.
4. Bind the socket to the selected interface. A zero-initialized address ensures all unused fields start clear.

```c
unsigned int index = if_nametoindex(argv[1]);
/* Reject zero before proceeding. */
int fd = socket(AF_CAN, SOCK_RAW, CAN_RAW);
/* Check fd. */
struct sockaddr_can addr = {
    .can_family = AF_CAN, .can_ifindex = (int)index
};
/* Check bind(fd, (struct sockaddr *)&addr, sizeof addr). */
```

5. Read one frame per iteration. `ssize_t` is signed because a system call can return an error. A blocking read waits quietly for a frame. See [Linux SocketCAN](https://docs.kernel.org/networking/can.html) and [read semantics](https://man7.org/linux/man-pages/man2/read.2.html).

```c
struct can_frame f;
ssize_t n = read(fd, &f, sizeof f);
/* Negative and errno == EINTR: retry the interrupted read. */
/* Other negatives: report the error. Zero: stop. */
/* Only n == (ssize_t)sizeof f may reach show(&f, toyota). */
```

A full Classical CAN frame is `CAN_MTU` bytes, the maximum transmission unit of 16 here. A five-byte payload still arrives inside 16 bytes. Never use a partial read or append the next socket message to it. Use `perror` immediately on failed calls and `close(fd)` on normal and error exits after opening. There is no timestamp inside `struct can_frame`. Omit timing for this first build.

## 6 · Check program behavior before integration

```bash
cc -std=c11 -Wall -Wextra -Werror -O2 \
   user/show.c user/translate.c -o translate
./translate
./translate ct_missing0
./translate ct_missing0 --wrong
```

Expect a usage message, an unknown-interface error, then another usage message, each with a nonzero exit status. Check with `echo $?` immediately after each. These tests require no board. They establish argument handling and lookup failure. A successful physical receive still needs the team.

| Symptom when integrated | Check |
|---|---|
| Interface missing | Run `ip -br link`. Confirm Member 3 attached the board and identify the actual new name. |
| Program appears frozen | In another terminal run `candump can0`. If both wait, check link state and board output. If only yours waits, check the bound index and your read loop. |
| Raw data works, no values | Confirm profile switch, standard flag, exact length and hexadecimal constants. Check `strcmp` returns zero on equality. |
| Values wrong | Compare the raw bytes with both worked examples. Verify offsets, signed subtraction and decimal scaling. |
| Output appears late when redirected | A file stream may buffer lines. Flush after each printed frame for the demo if necessary. |

## Handoff and discussion

- [ ] Both calculations, raw fallback and all guard cases pass locally.
- [ ] The translator rejects bad arguments and never opens the serial port.
- [ ] During integration both socket readers show the marker sequence. Stop the translator and verify `candump` continues.
- [ ] Save the build command and exact demonstration command alongside your source.

**Explain aloud** — “The kernel delivers a typed frame. My program checks its format, ID and length before using a vehicle-specific rule. Byte order and scale are properties of the signal. I can change this map without recompiling the kernel module.”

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
