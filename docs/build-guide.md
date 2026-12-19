# CarTap | From recorded frames to a Linux Controller Area Network (CAN) interface

**Operating Systems lab · Four people · Ubuntu 7.0.0-44-generic · Wednesday 23 December 2026**

**Build a small receive-only SocketCAN driver.** SocketCAN is Linux’s networking interface for CAN. Keep the reference project's two essential kernel jobs. Accept incoming serial bytes through a terminal line discipline and publish complete frames through a Linux network interface. Give two people the kernel work. Prove the whole path with a real recording before scheduling any car time.

> **First demonstration** — Embed the supplied [clip.bin](../stage-1/shared/clip.bin) in the ESP32 firmware and flash that firmware. Watch `candump` and your own C program independently receive the same frames. Stop the C program, show that `candump` keeps running, then detach the driver and show the interface disappear. This is already a complete operating systems project.

| Cairo date | Working target | Keep this fallback |
|---|---|---|
| Sat 19 Dec | Agree on the formats below. Everyone passes one isolated check. | Save the original project separately. Work in a fresh directory. |
| Sun 20 Dec | Stage 1 running through the physical board. Repeat after a reboot. | Save the working source, recording, firmware image, module and exact commands. |
| Mon 21 Dec | Stage 2 persistent recording and export. Try a parked car only after the safety checks. | Keep the Stage 1 image ready to reflash at the desk. |
| Tue 22 Dec | Stage 3 if feasible. Freeze the last passing build and rehearse twice. | A complete replay demonstration beats an unverified live claim. |
| Wed 23 Dec | Use the same virtual machine (VM), kernel, cable and saved clip. | Show only results you actually measured. |

## Interfaces

### 1. Agree on what each piece owns

A **bit** is 0 or 1. Eight bits make a byte. A hexadecimal digit represents four bits, so `07 D0` means two bytes. A **CAN** bus carries messages called frames. For this project a Classical CAN data frame contains an identifier (ID), a length and up to eight useful bytes. The ID selects a message definition. The bytes alone do not specify physical units.

The ESP32 is the microcontroller running your firmware. The SN65HVD230 transceiver converts between logic signals and the differential bus wires. The ESP32 CAN controller handles frame reception. The CP2102 bridge carries serial bytes over **Universal Serial Bus (USB)**. A serial read can end anywhere in a frame. The Linux terminal layer is called TTY, historically short for teletype. A `.ko` file is a loadable kernel object.

```text
Stage 1   recording in flash ─┐
Stage 2   saved car capture ──┼─> ESP32 formatter → CP2102 → /dev/ttyUSB0
Stage 3   live CAN receiver ──┘                                  │
                                            Linux cp210x → terminal layer
                                                                 │
                                     cartap.ko → line discipline → can0
                                                                 │
                                               ┌─────────────────┴──────┐
                                            candump             translator
```

The three sources are alternatives. Only the ESP32 plays data. The laptop flashes a recording beforehand and reads the resulting stream. No laptop playback process, virtual device or software vehicle model is involved.

### 2. Details to retain from the reference

The paths below refer to the [original CarTap repository](https://github.com/WhipShip/os-project). For the current build, [choose your Stage 1 guide](../README.md).

| Item | Keep | Where to verify |
|---|---|---|
| Board and build | 30-pin ESP32. PlatformIO platform `espressif32`, board `esp32dev`, Arduino framework, monitor speed 921600. Use the toolchain already installed on the working laptop. | [code/firmware/platformio.ini](https://github.com/WhipShip/os-project/blob/main/code/firmware/platformio.ini) |
| Controller | Espressif calls the controller the Two-Wire Automotive Interface (TWAI). General-purpose input/output (GPIO) 4 is transmit (TX), GPIO5 is receive (RX). The bus setting is 500,000 bits/s. This is a starting assumption for a particular car. | [code/firmware/src/main.cpp](https://github.com/WhipShip/os-project/blob/main/code/firmware/src/main.cpp) |
| Other pins | BOOT button GPIO0, mode and activity light-emitting diodes (LEDs) GPIO26 and GPIO27. GPIO32 senses battery voltage via an external divider. Leave it unused or input-only without internal pulls. | [main.cpp](https://github.com/WhipShip/os-project/blob/main/code/firmware/src/main.cpp) |
| Serial | 921600 baud, eight data bits, no parity, one stop bit (8N1), no flow control. A baud is one symbol per second. Here each symbol carries one bit. | [main.cpp](https://github.com/WhipShip/os-project/blob/main/code/firmware/src/main.cpp) and [run-with-esp32.md](https://github.com/WhipShip/os-project/blob/main/run-with-esp32.md) |
| VM | Close Windows serial tools. VirtualBox → Devices → USB → Silicon Labs CP2102, vendor/product `10c4:ea60`. Expect `cp210x` and usually `/dev/ttyUSB0`. | [run-with-esp32.md](https://github.com/WhipShip/os-project/blob/main/run-with-esp32.md) |
| Driver | `cartap.ko` registers discipline 29. Attaching it creates `can0` if that name is free. Bringing it up enables delivery. | [code/module/cartap.c](https://github.com/WhipShip/os-project/blob/main/code/module/cartap.c) and [before-after-demo.md](https://github.com/WhipShip/os-project/blob/main/before-after-demo.md) |
| Old dashboard | Opens a raw CAN socket, unpacks 16 bytes and looks up signals in a CAN database file (`.dbc`). Replace the web server and general decoder with two rules in C. | [server.py](https://github.com/WhipShip/os-project/blob/main/code/dashboard/server.py), [car_systems.py](https://github.com/WhipShip/os-project/blob/main/code/dashboard/dbc/car_systems.py) and [Toyota map](https://github.com/WhipShip/os-project/blob/main/code/dashboard/dbc/toyota_corolla_opendbc.dbc) |

**Deliberate changes.** The old desk firmware can transmit real frames with `TWAI_MODE_NO_ACK` and self-reception. It decides when to switch using a voltage threshold. Remove that entire branch. Replay never starts TWAI. Every build that starts TWAI uses `TWAI_MODE_LISTEN_ONLY` from the first initialization, including after reset. No transmit function or serial-to-CAN command exists. The old [recording helper](https://github.com/WhipShip/os-project/blob/main/code/scripts/record_car.sh) saves a laptop text log. The binary recording format and standalone capture below are new.

### 3. ESP32 to driver · exactly 34 bytes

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

**Acceptance.** Check length before indexing. Check marker, type, commas, digit alphabet, checksum, ID and length. Parse only after validating digits. Initialize the result to zero, copy only the first DLC bytes, preserve extended format even for small IDs. For compatibility the receiver ignores the values of unused pairs after checking their syntax and checksum. The reference sender always zeroes them. Legacy `$S` lines carry status and must never become data. Skip them. Skip remote requests and unsupported frame types at the board.

| Independent check | Expected result |
|---|---|
| `$F,00000247,5,0C17320000000000,2A` plus LF | ID `0x247`, length 5, bytes `0C 17 32 00 00`. Both trailing useful zeros count. |
| `$F,000001C4,8,0676000000000049,2E` plus LF | ID `0x1C4`, length 8, payload begins `06 76` |
| Change only `2E` to `2F` | Reject the line. Accept the next correct line. |
| Lowercase `c`, extra CR, missing comma, length 9, or ID `0x800` with F | Reject even if the checksum is recomputed. |
| Two valid lines in a single callback or one split into 7 and 27 bytes | Deliver two frames or one frame respectively. |

### 4. Kernel to translator · SocketCAN

The kernel owns the terminal and networking subsystems. A **line discipline** is a registered handler that the terminal layer calls with incoming bytes. **SocketCAN** is Linux's CAN networking interface. A socket is a file descriptor used to receive messages. A raw CAN socket gives your program whole CAN frames without interpreting their signals.

| Choice | Work you own | Decision |
|---|---|---|
| Read USB in a program and write records to a character device | A forwarding process, a custom device and a convincing reason to copy data back into the kernel | Avoid. The program already owns the stream. |
| TTY discipline with its own binary `read`, or a separate character device | Real kernel receive callback plus record queue, locking, blocking reads, overflow, disconnects and reader policy | Viable for one reader, more custom behavior to debug. |
| TTY discipline plus a small SocketCAN network device | Attach, register, receive packets and clean up. Linux supplies socket queues, filtering and independent readers. | **Recommended.** Same tested attachment, standard frame layout and independent verification with `candump`. |

**What actually needs kernel space?** Parsing hexadecimal and computing engine speed can both run in userspace. Your requirement is for the existing USB serial driver to hand incoming bytes directly to a registered TTY discipline, and for that discipline to create a CAN network device whose receive path delivers packets into the kernel network stack. Those callbacks, device lifetime and packet submission execute inside the kernel. `ldattach` selects the discipline and holds the port open. It never forwards your data. A userspace-only reader could display the same numbers. It could not implement these in-kernel callbacks itself. There is no speed claim here.

Use `<linux/can.h>` and `<linux/can/raw.h>` in the translator. Bind `socket(AF_CAN, SOCK_RAW, CAN_RAW)` to the interface index returned by `if_nametoindex("can0")`. `AF_CAN` selects the CAN address family. Read exactly `CAN_MTU` bytes, the Classical CAN maximum transmission unit, into Linux's own `struct can_frame`. Do not declare a replacement.

| Offset | Width | Field | Translator rule |
|---|---:|---|---|
| 0–3 | 4 | `can_id` | Native-order integer with flags. Reject error and remote frames first. Test `CAN_EFF_FLAG` for extended frame format. Mask with `CAN_EFF_MASK` or `CAN_SFF_MASK` for standard frame format. |
| 4 | 1 | `len` | 0–8. Use `len`, the current name of the old `can_dlc` field. |
| 5–7 | 3 | Padding, reserved, `len8_dlc` | Ignore for this project. |
| 8–15 | 8 | `data` | Read only `data[0]` through `data[len-1]`. Byte order within a signal comes from its definition. |

There is **no timestamp inside these 16 bytes**. For a Linux receive time, use the input/output control function (`ioctl`). Immediately after a successful read use `ioctl(fd, SIOCGSTAMP, &tv)` with `struct timeval tv`, including `<sys/ioctl.h>`, `<sys/time.h>` and `<linux/sockios.h>`. Check the return value. Display seconds and six digits of microseconds or omit the time on failure. This measures arrival in Linux during this run. Original vehicle timing is absent. See [Linux SocketCAN](https://docs.kernel.org/networking/can.html) and the [Linux 7.0 frame definition](https://github.com/torvalds/linux/blob/v7.0/include/uapi/linux/can.h).

### Recording format

**Team decision for this build.** Upload the recording as data embedded in the firmware. Changing it means rebuilding and reflashing at the desk. This avoids an upload command protocol, a filesystem and serial port contention. `clip.bin` is input to the build. **Never flash the data file directly to a flash address.**

| Record byte offsets | Width | Encoding |
|---|---:|---|
| 0 | 1 | ASCII `F` (`46` hex) or `E` (`45` hex) |
| 1–4 | 4 | Unsigned numeric ID, most significant byte first (big-endian), without Linux flags |
| 5 | 1 | Binary length 0–8, so eight is `08` hex, not the character `8` |
| 6–13 | 8 | Binary data in bus order, zero-filled after the length |

Concatenate **14-byte records**, no header, separators, timestamps or footer. Reject empty files, incomplete records, invalid tags, out-of-range IDs, invalid lengths and nonzero padding. Use shifts and byte indexing, never dump a compiler's C structure to disk. Replay one record every 100 milliseconds in order, then repeat. The speed is deliberately slowed for reading. Preserve the original log separately if timing matters later.

**Included data.** [clip.bin](../stage-1/shared/clip.bin) contains 49 recorded frames, 686 bytes. [expected.txt](../stage-1/shared/expected.txt) contains the corresponding 49 serial lines, 1,666 bytes including LF. It is a comparison file only. The source is [Tombasium's Prius data collection](https://github.com/Tombasium/OBD2-Prius3-Python), [recorded log](https://github.com/Tombasium/OBD2-Prius3-Python/blob/master/candump-2019-10-04_125707%20-%20Copy.log), one-based lines 40000–40549. Keep line 40000 as a short frame and then only IDs `1C4` and `0B4` in order. There are 24 of each. Payloads are unchanged. These are external Prius observations, not measurements of your vehicle. The Corolla rules below are example interpretations.

| Follow record 2 through the project | Expected value |
|---|---|
| File bytes at offset 14 | `46 00 00 01 C4 08 06 76 00 00 00 00 00 49` |
| Serial | `$F,000001C4,8,0676000000000049,2E` and LF |
| Socket | Standard ID `0x1C4`, length 8, data `06 76 00 00 00 00 00 49` |
| Terminal using the reference profile | `0x0676 = 1654`, then `1654 × 0.78125 = 1292.1875` revolutions per minute (RPM) |

## Stage 1 — Working replay through the physical ESP32

**Goal.** Deliver the minimum viable product (MVP). One flashed board sends recorded data through your own `cartap.ko` to two independent readers, including a terminal translator. Leave the On-Board Diagnostics II (OBD-II) connector completely disconnected.

### Divide the work immediately

Use a new `cartap-mini/` directory. The following file boundaries let everyone start before anyone plugs in the board. Code fragments are intentionally incomplete. Write the missing logic, check return values and explain each boundary to the adjacent owner.

| Owner | Learn first, in order | Own these files and test alone |
|---|---|---|
| Member 1 | Bytes → big-endian numbers → flash memory that survives reset → serial output | `firmware/platformio.ini`, `firmware/clip.bin`, `firmware/src/main.cpp`. Compare the first three serial lines with the reference text. |
| Member 2 | Byte offsets → partial input across calls → a state machine, meaning saved state plus a rule for each new byte | `module/wire.h` and `module/wire.c`. Compile the pure parser in ordinary C using literal inputs. No board needed. |
| Member 3 | A loadable module adds kernel code. A callback is a function Linux calls. A network device is registered before it can deliver packets. | `module/driver.c`, `module/Makefile` and VM setup. Test load/unload, then attach with a temporary receive callback that discards bytes. |
| Member 4 | A file descriptor identifies an open socket. A read returns a byte count. Signedness and byte order determine a number before scaling. | `user/show.h`, `user/show.c` and `user/translate.c`. Call the decoder on a local `struct can_frame` literal, then add the socket loop. Own the two-reader demonstration. |

**One meeting before coding.** Members 2 and 3 agree on these declarations in `wire.h`. Use `<linux/can.h>` in both builds, `<linux/types.h>` in the kernel, `<stdbool.h>` in ordinary C. For memory helpers use `<linux/string.h>` or `<string.h>` under `#ifdef __KERNEL__`. Separate compilation lets the same parsing function run in a tiny standalone check.

```c
struct line_state {
    unsigned char bytes[33];
    unsigned int used;
    bool discard;
};
bool feed_byte(struct line_state *s, unsigned char byte,
               bool serial_error, struct can_frame *out);
```

Start with a zeroed state per port. Return true only on the LF of a valid frame. On true, `out` is fully initialized including any extended flag. On false, the caller must ignore `out`. A literal input to a single function is an isolated check. It never supplies the demo.

### Member 1 · Build replay first

1. On the Windows host, use the existing PlatformIO installation or its editor terminal. Create `firmware/src`. Place [clip.bin](../stage-1/shared/clip.bin) next to `platformio.ini`. Keep Windows in control of USB while flashing. At the desk, use USB power alone. The reference bench used MODE position 1 and a 120 ohm resistor across pins 6 and 14 with no 12 volt supply. This replay never uses CAN, so it needs neither a bus nor a resistor.
2. Set these [PlatformIO board](https://docs.platformio.org/en/latest/boards/espressif32.html) and [binary embedding](https://docs.platformio.org/en/latest/platforms/espressif32.html#embedding-binary-data) options. The last line is new.

```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 921600
board_build.embed_files = clip.bin
```

3. Reference the beginning and end addresses from the linker. Validate the size before fetching a record. For each ID byte, shift the accumulated unsigned 32-bit value left eight bits and add the new byte. Check the whole file once before playback. Stop on invalid input. Never call TWAI in this build.

```cpp
#include <Arduino.h>
extern const uint8_t first[] asm("_binary_clip_bin_start");
extern const uint8_t limit[] asm("_binary_clip_bin_end");

void setup() {
    Serial.begin(921600);
    // Check the byte count and all records. Set a ready flag.
}
void loop() {
    // If ready, unpack the next 14 bytes, format and write one line.
    // Advance to the next record, wrap at the end, wait 100 ms.
}
```

4. Write one formatter that accepts type, ID, length and eight bytes. Use a 35-byte array. Fill the fixed positions from the table, using `"0123456789ABCDEF"` for both halves of each byte. Calculate the XOR after offsets 1–29 are complete. Put LF at 33 and zero at 34 for local debugging. `Serial.write((const uint8_t *)line, 34)` must return 34. Avoid `println`, which adds a different ending. No progress text on this port.
5. From the Windows project root, identify the correct communications port with `pio device list`. In this example replace `COM7` with the listed CP2102. If the VM owns the board, release it in VirtualBox first.

```powershell
pio run -d firmware
pio device list
pio run -d firmware -t upload --upload-port COM7
```

6. Close the monitor, pass USB to the VM and test raw bytes **before** attaching the discipline. Use the actual device name. One complete cycle lasts about 4.9 seconds. In the first seconds after reset, an incomplete line or boot text can precede the first good line.

```bash
lsusb -d 10c4:ea60
ls -l /dev/ttyUSB*
sudo stty -F /dev/ttyUSB0 921600 raw -echo -crtscts cs8 -parenb -cstopb
sudo timeout 12 cat /dev/ttyUSB0 > bench.raw
LC_ALL=C awk '/^\$F,/ {print length($0), $0}' bench.raw | head
```

The timeout ending the capture is intentional. Expect 33 before each LF. Find the first complete `247` marker, then compare a cycle with `expected.txt` copied into the current VM directory. Use a binary-safe transfer so Windows does not change line endings.

```bash
LC_ALL=C awk '/^\$F,00000247,/ {start=1} start {print; if (++n==49) exit}' bench.raw > cycle.txt
cmp cycle.txt expected.txt
```

No output from `cmp` and exit status 0 means an exact match. If the capture started late, repeat it. Close all raw readers before using `ldattach`.

### Member 2 · Convert a byte stream to frames

1. Write a function accepting a pointer and an explicit length. Give it the 33 printable bytes, without LF. Implement the validation order from Interfaces. A digit helper returns 0–15 or a negative error. Test that result **before** shifting. Use an unsigned 32-bit accumulator for the ID. Never call `strlen`, `strcpy` or an unbounded scanner on receive memory.
2. Write the streaming function around it. Only the receive callback changes `line_state`. The 33-byte array needs no string terminator.

```text
flagged byte          → clear used, enter discard, ignore this byte
clean LF              → validate only if not discarding and used == 33
                        clear used and discard, return validation result
other while discarding → ignore
other with used == 33 → enter discard, do not write
other                 → append one byte and increment used
```

3. On successful validation, zero the entire output structure, set `can_id` and add `CAN_EFF_FLAG` only for E. Set `len` and copy exactly that many decoded bytes. A length of zero is valid. Never forward a partial result.
4. In a temporary `check.c` write a loop calling `feed_byte` on the first two examples. Split the second at byte 7 and retain state. Try a bad checksum, 34 printable characters followed by LF, and a flagged byte. After each bad case the next valid line must succeed. Add a short extended-ID case below. Compile from `module/` with `cc -std=c11 -Wall -Wextra -Werror wire.c check.c -o check` and run `./check`. Keep `check.c` out of the module build.

```text
$E,000001C4,0,0000000000000000,2F
```

Verify `2F` with the calculation below. An extended ID with the same numeric value as the RPM frame must stay extended. The following one-line shell check reads a literal, never a device.

```bash
python3 -c 'from functools import reduce; from operator import xor; print("%02X" % reduce(xor,b"E,000001C4,0,0000000000000000"))'
```

### Member 3 · Build a small driver in the VM

**Checkpoint A — prove that a module loads.** Take a VM snapshot first. Keep the source in the guest's home directory. A Windows shared folder may lack the filesystem behavior the kernel build needs. In Ubuntu run the following from the new project root.

```bash
uname -r
sudo apt update
sudo apt install build-essential linux-headers-$(uname -r) can-utils iproute2 util-linux-extra usbutils python3
test -f /lib/modules/$(uname -r)/build/Makefile && echo headers-found
command -v ldattach
cat /proc/tty/ldiscs
lsmod | grep cartap
systemctl list-units 'cartap@*' --all
```

Expect `7.0.0-44-generic` on the planned VM. If the old project autostarts, stop its specific service, for example `sudo systemctl stop cartap@ttyUSB0.service`. Check again on replug. Detach any old manual session and unload its module before reusing the name or discipline. Use a clean VM snapshot if the old setup keeps returning. Number 29 is `N_DEVELOPMENT`, reserved for manual development. Never replace another owner's registration. See [Linux 7.0 discipline numbers](https://github.com/torvalds/linux/blob/v7.0/include/uapi/linux/tty.h).

Use [Linux's external module build](https://docs.kernel.org/kbuild/modules.html). In `module/Makefile` put these two lines. During independent development omit `wire.o` until Member 2 hands it over. Do not name a source file `cartap.c` in this combined-object layout.

```makefile
obj-m := cartap.o
cartap-y := driver.o wire.o
```

Start `driver.c` with `<linux/module.h>`, `<linux/init.h>` and two tiny functions. One returns 0 after `pr_info` at load, the other logs at unload. Connect them using `module_init` and `module_exit`. Use a compatible license such as the GNU General Public License (GPL) for the team's module and declare `MODULE_LICENSE("GPL")` accordingly. Run `sudo dmesg -w` in a separate terminal.

```bash
make -C /lib/modules/$(uname -r)/build M="$PWD/module" W=1 modules
sudo insmod module/cartap.ko
sudo rmmod cartap
```

**Checkpoint B — attach and create a network device.** Add `<linux/tty.h>`, `<linux/tty_ldisc.h>`, `<linux/capability.h>`, `<linux/netdevice.h>`, `<linux/can/dev.h>`, `<linux/can/skb.h>` and `"wire.h"`. Check the installed headers against [Linux 7.0 TTY operations](https://github.com/torvalds/linux/blob/v7.0/include/linux/tty_ldisc.h) and [CAN device helpers](https://github.com/torvalds/linux/blob/v7.0/drivers/net/can/dev/dev.c). Checkpoint B can run while the parser is still being written.

```c
struct port {
    struct can_priv can;   /* must be first for the CAN helpers */
    struct line_state rx;
};

static void receive(struct tty_struct *tty, const u8 *bytes,
                    const u8 *flags, size_t count)
{
    // Get dev from tty->disc_data. Get port from netdev_priv(dev).
    // Handle each byte, then submit each completed frame.
}
```

Use **one pointer convention** throughout. `tty->disc_data` holds a `struct net_device *`. `netdev_priv(dev)` returns your `struct port *`. Mixing these pointers can crash the VM. A callback table is a structure containing function pointers. Write two separate tables with static lifetime.

| Event | What to implement, in order |
|---|---|
| Module load | Set `struct tty_ldisc_ops` fields `.owner = THIS_MODULE`, `.num = N_DEVELOPMENT`, `.name = "cartap"`, `.open`, `.close` and `.receive_buf`. Return the result of `tty_register_ldisc(&ops)`. All callbacks must already be initialized. |
| Discipline opens | Require `capable(CAP_NET_ADMIN)` for network administration. Allocate `dev = alloc_candev(sizeof(struct port), 0)`. On null return `-ENOMEM`. Initialize the private line state and set `p->can.bittiming.bitrate = 500000`. This reports the assumed hardware rate and satisfies `open_candev`. |
| Before registering the device | Assign `dev->netdev_ops` to your `struct net_device_ops` table. Check `can_set_static_ctrlmode(dev, CAN_CTRLMODE_LISTENONLY)`. Set `tty->receive_room = 65536` as the maximum chunk accepted, with a loop consuming all bytes. Store `dev` in `tty->disc_data` and call `register_candev(dev)`. On failure clear the pointer, free the unregistered device and propagate the error. |
| `.ndo_open` on link up | Call `open_candev(dev)` and propagate failure. After success mark the local CAN interface active, e.g. `p->can.state = CAN_STATE_ERROR_ACTIVE`, start its queue with `netif_start_queue` and return 0. This is local bookkeeping only. |
| `.ndo_stop` on link down | Stop the queue, call `close_candev(dev)`, set local state to `CAN_STATE_STOPPED` and return 0. Leave parser state owned by the receive callback. |
| `.ndo_start_xmit` if a program tries to send | A networking transmit callback must consume or return its packet. Count a drop, free the supplied packet once with `dev_kfree_skb_any` and return `NETDEV_TX_OK` to indicate consumption. Never write to the TTY. Never exercise transmission against a car. |
| Discipline closes | Get `dev`, handle a null pointer, clear `tty->disc_data`, call `unregister_candev(dev)` and only then `free_candev(dev)`. Use this as the sole release path. No timers or background jobs. |
| Module unload | Call `tty_unregister_ldisc(&ops)` only after detaching. The module owner reference prevents ordinary unload while attached. |

Rebuild, load and attach using the group commands below. At this checkpoint `ip link` should show a CAN device even with an empty receive callback. Then stop and unload before the next build. See [TTY lifetime rules](https://docs.kernel.org/driver-api/tty/tty_ldisc.html) and the [Linux 7.0 serial CAN driver](https://github.com/torvalds/linux/blob/v7.0/drivers/net/can/slcan/slcan-core.c) for the callback boundaries.

**Checkpoint C — deliver frames.** Add `wire.o` to the build. Each callback receives `count` bytes. `flags` may be null. For each index pass `flags && flags[i] != TTY_NORMAL` as the serial error indicator. Drain bytes even while down, but submit only complete valid frames when `netif_running(dev)` is true. Do not retain pointers into the callback's arrays.

```c
struct can_frame *dst;
struct sk_buff *packet = alloc_can_skb(dev, &dst);
// On allocation failure, count a receive drop and return from this helper.
// Fill *dst from the zero-initialized parsed frame.
// Update dev->stats.rx_packets and rx_bytes using the useful length.
// Hand packet to netif_rx(packet) exactly once.
```

A [socket buffer](https://docs.kernel.org/networking/kapi.html) (`struct sk_buff`) owns the packet memory used by the network stack. `alloc_can_skb` prepares a CAN packet and gives you a pointer to its frame. Once you call `netif_rx`, Linux owns it even if delivery fails. Never touch or free it again. Free an allocated packet yourself only if you abandon it before submission. Keep this callback short, with no sleeping, per-byte logging or direct userspace accesses. The TTY core excludes new users at close. Keep all parsing synchronous so there is no private worker still using freed memory. The driver has no timers, pending writes or separate hangup cleanup. Check an unplug at the desk only after ordinary detach is reliable.

### Member 4 · Turn two frames into terminal values

A signal is a specified group of bits with a signedness, byte order, scale and offset. A two-byte big-endian value is `256 × first + second`. A signed 16-bit value uses two's complement. If the unsigned result is at least 32768, subtract 65536 using a wider signed integer. Apply the scale after that conversion.

Use the [reference signal definitions](https://github.com/WhipShip/os-project/blob/main/code/dashboard/dbc/toyota_corolla_opendbc.dbc) only when a user explicitly selects `--toyota-example`. Default to raw output for an unknown vehicle.

| Standard ID, decimal | Length required | Zero-based bytes | Example rule |
|---|---:|---|---|
| `0x1C4`, 452 | 8 | 0 and 1, signed big-endian | Raw × 0.78125 RPM. The supplied `06 76` yields 1292.19 RPM rounded. |
| `0x0B4`, 180 | 8 | 5 and 6, unsigned big-endian | Raw × 0.01 kilometres per hour (km/h). Record 3 has `0B C0` = 3008 → 30.08 km/h. |
| Any other ID, extended format or unexpected length | 0–8 | Only useful bytes | Print format, ID, length and raw bytes. Never guess a value. |

1. Write `show(const struct can_frame *f, bool toyota)` first. Start with literal frames for the two rows, plus the same numeric ID with the extended flag and a short frame. Check both fallbacks. Include the raw ID next to each decoded value. Test the sign rule separately with `FF FF` → −1 before scaling. Negative engine speed should be flagged as implausible.
2. Add `<sys/socket.h>`, `<net/if.h>`, `<linux/can.h>`, `<linux/can/raw.h>`, `<unistd.h>`, `<errno.h>`, `<stdbool.h>` and the usual C printing and string headers. Use this opening sequence as a skeleton.

```c
int fd = socket(AF_CAN, SOCK_RAW, CAN_RAW);
struct sockaddr_can addr = { .can_family = AF_CAN };
// Check fd, then resolve the interface argument with if_nametoindex.
// Reject index zero. Set addr.can_ifindex and bind to addr.
// Loop reading one struct can_frame and call show only on a full read.
```

3. Check `bind(fd, (struct sockaddr *)&addr, sizeof addr)`. For `read(fd, &f, sizeof f)` use a signed `ssize_t`. Retry `EINTR`, an interrupted call. Report other errors with `perror` and exit cleanly. Ignore a short read, an invalid length, `CAN_ERR_FLAG` or `CAN_RTR_FLAG` (remote transmission request). Never use bytes left over from a previous read. Close the descriptor on exit. A blocking read waits for the next frame.
4. Build from the VM project root. Use `./translate can0` for raw mode and `./translate can0 --toyota-example` for a clearly labeled interpretation.

```bash
cc -std=c11 -Wall -Wextra -O2 user/show.c user/translate.c -o translate
```

Do not apply a generic diagnostic RPM formula to `0x1C4`. A diagnostic parameter identifier (PID) is part of a different protocol that often requires an active request. This project never sends one. The supplied map does not define engine coolant temperature. Leave it out.

### Integrate · the exact run order

Use guest terminals in the same project root. Keep raw serial readers closed. The [reference attachment procedure](https://github.com/WhipShip/os-project/blob/main/run-with-esp32.md) uses `ldattach -d`. Keep it in the foreground in its own terminal so Ctrl+C stops just your session. See [ldattach manual](https://man7.org/linux/man-pages/man8/ldattach.8.html).

**Terminal A — build, load and attach**

```bash
make -C /lib/modules/$(uname -r)/build M="$PWD/module" W=1 modules
sudo modprobe -a can can_raw can_dev
sudo insmod module/cartap.ko
cat /proc/tty/ldiscs
sudo ldattach -d -s 921600 29 /dev/ttyUSB0
```

Look for `cartap` and 29. Loading alone creates no interface. Terminal A should stay occupied after attachment. If it returns immediately, inspect the error before continuing.

**Terminal B — inspect the actual name, enable it and read raw packets**

```bash
ip -br link
sudo ip link set can0 up
ip -details -statistics link show can0
candump can0
```

Use the newly created name everywhere if it is `can1`. Expect `LISTEN-ONLY` and rising receive packet counts. At ten frames per second, after one marker the next marker comes 49 frames later. A complete cycle carries `5 + 48 × 8 = 389` useful data bytes. Without a start handshake, the first observed record may be anywhere in the cycle.

**Terminal C — interpret the same packets**

```bash
./translate can0 --toyota-example
```

Compare the contiguous sequence beginning at `247` in both readers. Expected content, with presentation spacing left to you, is shown below.

```text
247  [5]  0C 17 32 00 00           raw
1C4  [8]  06 76 00 00 00 00 00 49  Toyota example   1292.19 RPM
0B4  [8]  00 00 00 00 A9 0B C0 30  Toyota example     30.08 km/h
```

**Stop and repeat.** Stop the translator and observe `candump` continue. Stop `candump`, run `sudo ip link set can0 down`, interrupt `ldattach` in A, then check `ip link show can0` and run `sudo rmmod cartap`. The device should disappear on detach. Check `sudo dmesg | tail -40`. Repeat the load and attachment before calling the build stable.

### Done when

- [ ] One embedded recording produces a byte-exact cycle matching `expected.txt`. No CAN controller starts.
- [ ] Split lines, back-to-back lines, bad syntax, overflow, a serial error and the extended frame pass the isolated parser checks.
- [ ] Attaching creates a device. Both readers see the same marker and next two frames. Stopping one reader does not stop the other.
- [ ] The two values and five-byte raw fallback match. Detach and unload work twice without a kernel warning or crash.

**If you stop here, say** “The board is playing an external recording at a fixed pace. We wrote the kernel bridge from serial bytes to a standard CAN network device. Two ordinary socket clients can read it independently. These physical values use an example Toyota map. We have not validated a car connection.”

## Stage 2 — Capture on the ESP32 and bring the recording back

**Goal.** Save one short, ordered recording in the ESP32's own flash while powered only by the vehicle. Disconnect it, return to the desk, recover the file through Stage 1, and reflash it as a new replay clip. This stage needs no simultaneous car and laptop power.

### Safety gate before any vehicle connection

> **Keep the laptop unplugged from the ESP32 during standalone capture.** The team’s hardware notes report continuity and a zero diode reading both ways between USB supply and the board power input. Treat those supplies as directly connected. A battery-powered laptop still supplies USB power. Do not rely on improvised tape. Espressif also warns against simultaneous supplies on its [development board](https://docs.espressif.com/projects/esp-idf/en/v5.2/esp32/hw-reference/esp32-devkitc.html). Your carrier's exact wiring controls what is safe.

1. Use only an authorized, parked vehicle. Do all flashing and inspection at the desk, with the vehicle plug disconnected. Remove the **desk** 120 ohm resistor across OBD-II pins 6 and 14 before any car connection. Do not alter the car's existing termination or wiring. Check the actual carrier's connector, supply and ground arrangement with the lab supervisor.
2. Verify the chip marking is **SN65HVD230**. The team’s hardware notes report MODE position 2, toward the chip, raised its `R_S` control pin to 3.3 volts. [Texas Instruments](https://www.ti.com/product/SN65HVD230/part-details/SN65HVD230D) specifies that a high level disables this model's driver while retaining its receiver. Use that **verified receive-only hardware setting** for the vehicle, including startup and reset. This intentionally changes the old bench setting. Confirm the switch routing and high level on this board at the desk before connecting. If uncertain, stay at the desk. Do not switch to a transmitting mode to troubleshoot silence.
3. Independently enforce `TWAI_MODE_LISTEN_ONLY` in firmware. [Espressif's controller documentation](https://docs.espressif.com/projects/esp-idf/en/v4.4.8/esp32/api-reference/peripherals/twai.html) states that this suppresses transmissions, acknowledgment bits and error frames. No-acknowledgment mode can still send. Setting the transmit queue length to zero only saves storage. The Linux interface label cannot prove physical silence. SocketCAN may also echo locally generated traffic to other sockets. Run only receive clients and never interpret a local echo as a bus observation.
4. Check the exact image you flashed. No demo transmission, diagnostic requests, automatic mode switching or transmit fallback. Failure to initialize must stop capture. Never run a send test on a car. If a check fails, demonstrate stored data only.

### Divide the work

| Owner | Learn first, in order | Build and test independently |
|---|---|---|
| Member 1 | A controller queues received frames. A blocking receive waits for data up to a limit. A filter chooses which frames are accepted. | Configure listen-only reception. Write a conversion from one TWAI message to a 14-byte record. Test it on a literal message without starting the controller. |
| Member 2 | Temporary memory disappears on reset. Non-volatile storage (NVS) survives it. A blob is a fixed sequence of bytes. | Own storage, validation, one-shot replay and the BOOT button. Test with the desk seed described below. |
| Member 3 | Frame flags are separate from an ID. A binary file requires explicit byte order and exact write counts. | Add `--save 128 capture.bin` to the socket tool in a separate `user/save.c`. Test the packing helper against record 2 before the board is ready. |
| Member 4 | The source and capture conditions determine what the recording proves. A round trip must preserve every byte in order. | Prepare the safety checklist, check the selected firmware build, run the desk round trip and record source, date, frame count, rate assumption and unknown IDs in a sidecar note. |

### Build in this order

**1. Define one bounded capture.** Use 128 records, exactly `128 × 14 = 1792` bytes, in one static array in random-access memory (RAM). Save a single blob only after receiving all 128. At 1,000 frames per second that is only 0.128 seconds. This proves capture, not a drive log. Keep capture order. Retain both F and E. Do not infer elapsed time from the replay.

**2. Prove persistence on the desk first.** Use Arduino [Preferences](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/preferences.html), namespace `cartap`. Let a desk-only build store the first 49 supplied records under a separate key `practice`. For the 128-record export rehearsal, clear only the practice key at the desk and use the same 49 records twice followed by the first 30, all from the physical board's embedded clip. This is a storage check. Keep the real `capture` key separate. Refuse to replace an existing vehicle capture until exported and deliberately cleared at the desk.

```cpp
Preferences store;                // include <Preferences.h>
// Open namespace "cartap" and check success.
// Check getBytesLength(key) before reading or writing.
// After collecting the entire batch, call putBytes(key, buffer, size).
// Require the returned size, read back with getBytes and compare.
// Mark success only on a byte-for-byte match. End the session.
```

**3. Make the control behavior explicit.** On every boot look for the selected saved key first. With a valid blob, leave TWAI off and wait. A BOOT press **after startup** sends that batch once through the Stage 1 formatter, 100 milliseconds per record, then returns to waiting. Require a release before the next press. If the stored size or contents are wrong, signal failure and preserve them. With no saved key, only the dedicated capture build may arm the receiver. Wait for a BOOT press after startup to begin the 30-second window, so power-up checks at the desk cannot accidentally start a capture. An empty desk build must stay idle. Keep the practice key at one fixed test size per run. An existing key with a failed length read is an error. Check `isKey` separately before deciding the key is absent.

Use GPIO0 with an internal pull-up. A button press reads low. Wait for stable input for about 50 milliseconds so switch bounce gives one event. Holding BOOT during reset may enter the bootloader. Assign GPIO26 to indicate armed, GPIO27 steady for verified save, and a visibly different blinking pattern for failure. Test the actual LED polarity first.

**4. Implement the receiver using the same driver family as the repo.** Include `<driver/twai.h>`. GPIO4 is required by the configuration even though the controller stays silent. Use explicit configuration types with the initialization macros.

```cpp
twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT(
    GPIO_NUM_4, GPIO_NUM_5, TWAI_MODE_LISTEN_ONLY);
g.tx_queue_len = 0;
g.rx_queue_len = 32;
twai_timing_config_t timing = TWAI_TIMING_CONFIG_500KBITS();
twai_filter_config_t filter = TWAI_FILTER_CONFIG_ACCEPT_ALL();
// Check twai_driver_install(&g, &timing, &filter), then twai_start().
// Collect with twai_receive(&msg, pdMS_TO_TICKS(100)) and a deadline.
```

The system schedules work in units called ticks. `pdMS_TO_TICKS` converts milliseconds to those units. Check for `ESP_OK` before accessing `msg`. A timeout means no message arrived in that wait. Any other error should stop the attempt. Skip `msg.rtr` and lengths above 8. Read `msg.extd`, `msg.identifier`, `msg.data_length_code` and only the valid bytes of `msg.data`. Validate and pad like `clip.bin`. If no complete batch arrives within 30 seconds, indicate failure and save nothing. Stop and uninstall TWAI after collection, before writing flash. Check results and never reinitialize it in a different mode. Do not write flash once per frame.

**5. Export through the kernel path.** Add a save mode that captures every valid data frame, including unknown IDs. For each frame write the tag, its masked ID in big-endian order, length and zero-padded data. Check each write and final close. Use a new output file and report an incomplete transfer. Never use `fwrite(&f, sizeof f, 1, ...)` for the recording.

```text
socket frame → check flags and length → pack 14 bytes → write exactly 14
after N complete records → close successfully → report saved count
```

Start the board at the desk, attach and bring up the network link as before. Start `candump can0` and `./translate can0 --save 128 capture.bin` **before** pressing BOOT. A quiet wait ensures capture starts at record zero. Only the save process writes the file. Allow at least 13 seconds. If a frame is missed, cancel that run, restart with a new file and repeat the button press. There is no transfer end marker in the serial protocol.

**6. Test together before the car.** For a 128-record practice seed, create the expected comparison file locally. These commands only compare files. They never send bytes to the driver.

```bash
{ cat clip.bin clip.bin; head -c 420 clip.bin; } > practice-reference.bin
wc -c capture.bin
cmp practice-reference.bin capture.bin
```

Expect 1792 and a silent comparison. Disconnect and reconnect USB, repeat the export to a second file and compare again. The saved key must survive. For the initial 49-record check, use `--save 49` and compare directly with `clip.bin`.

**7. Record for real only after the gate passes.** Flash the capture build at the desk with an empty `capture` key. Disconnect USB completely. Use the verified passive carrier and the vehicle supply alone. After startup press BOOT once to capture. Wait for a verified save or a clear failure indication before disconnecting. Back at the desk power only by USB. Do not reflash or erase before export. Use `umask 077` in the guest before saving vehicle data. Export twice and compare. Archive the original privately. In a copy of the Stage 1 project replace `firmware/clip.bin` with the exported file, rebuild, flash at the desk and rerun the same two readers. Never overwrite the known-good project.

### Done when

- [ ] Practice data survives a power cycle and both exports compare exactly with the input.
- [ ] A saved batch cannot be overwritten by rebooting. Failure cannot be mistaken for a successful save.
- [ ] For a **vehicle capture** claim, the safety checks passed, the ESP32 saved an actual batch, and two desk exports match.
- [ ] The exported recording can be embedded again, sent over USB by the ESP32 and read through the unchanged kernel module.

**If you stop here, say** “We collected a finite batch, saved it once in flash and replayed it after removing vehicle power. The driver and reader use the same format throughout.” If only the practice round trip passed, say “We verified persistence and byte-for-byte recovery with the public recording. Vehicle capture is still untested.” A stored batch can be valid even when no familiar IDs appeared.

## Stage 3 — Live reception and signal validation

**Goal.** Stream received frames through the same formatter and driver when a safe simultaneous data connection is available. Validate a signal only against independent observations from that vehicle. Keep the Stage 2 replay as the classroom demo.

**Hardware condition.** The project notes do not establish a safe simultaneous USB and carrier power arrangement. With the reported power continuity, assume ordinary USB is unsafe here. Proceed with simultaneous live viewing only if your lab has already verified a suitable single-supply, data-capable arrangement for this exact assembly, including ground, no backfeed and correct USB enumeration. Keep the Stage 2 passive hardware setting and controller mode. With the current parts, standalone capture followed by desk replay may be the highest safe stage. No extra parts are required for the first two stages.

| Owner | Learn first, in order | Independent task and check |
|---|---|---|
| Member 1 | A queue absorbs short bursts. Sustained input faster than output fills it. | Connect the Stage 2 receive function directly to the Stage 1 formatter. Compare one received-message literal and the corresponding replay output at the desk. |
| Member 2 | A fixed-size buffer must stay bounded even on continuous input. | Review the parser's longest path. Feed the real recording from the ESP32 at 10 milliseconds per record at the desk and compare complete cycles. No driver redesign. |
| Member 3 | Link counters measure packets at Linux. Earlier controller losses can be invisible. | Verify power conditions with the supervisor, check attachment and compare raw socket data with the translator. Record before/after packet counts. |
| Member 4 | A plausible number is a hypothesis. Independent reference measurements test scaling and offset. | Make a table of recorded ID, actual bytes, candidate value, reference reading and source. Practice with record 2, leaving the real reference blank. |

### Steps and tests

1. Define a separate live build. It never falls back to a recording and never accepts commands from the laptop. Do not start the storage routine in live mode. Keep the source label in the build notes and terminal command, outside the 34-byte stream.
2. Use one common output function. The 100 millisecond pause belongs only to replay. In live mode send as frames arrive. Fail closed on initialization error. A timeout should leave the display waiting.

```text
replay   → read next saved record → emit(frame) → wait for replay interval
live     → receive valid message  → emit(frame) → return to receive immediately
emit     → format 34 bytes once   → write USB serial only
```

3. Estimate the serial budget. With start and stop bits each byte takes ten bits. `921600 ÷ (10 × 34) ≈ 2711` complete lines per second is an ideal upper bound. A busy CAN bus can exceed it. USB scheduling and other work can reduce throughput. Do not promise lossless capture. A bounded recording or filtering for observed IDs is a later option.
4. Run the faster replay check, then restore the readable speed. If the hardware condition is met, switch to the live build at the desk, observe the safety procedure and use the same Linux commands. Start in raw mode. A silent diagnostic connector can be legitimate. Some gateways do not expose passive traffic. Never send a request to make data appear.
5. For a safely parked, authorized observation compare candidate RPM against an independent tachometer at several naturally occurring readings. A single zero cannot validate scaling. A parked reading cannot validate moving speed. Leave speed labeled as a candidate until you have independent time-aligned evidence. Never ask a driver to watch a laptop. Do not infer coolant temperature from cabin climate data.
6. If simultaneous viewing is unavailable, analyze separate Stage 2 recordings with notes on conditions. Demonstrate the captured bytes at the desk and clearly identify the result as replay.

### Done when

- [ ] Live and replay use the same formatter and Linux module. The faster **desk** run still produces complete frames.
- [ ] For a **live** claim, simultaneous operation was verified safe and real incoming frames were observed while connected.
- [ ] The output distinguishes raw values, example interpretations and signals independently confirmed for the vehicle.

**If you stop here, say** “The source changed from stored records to the passive controller. We kept the serial and kernel interfaces fixed.” Use that sentence only if live reception actually worked. Report which signals were verified and which remained unknown.

## Debugging by symptom

Work from the board toward the translator. Compare the **first boundary that disagrees** with the example. Never start by changing both firmware and kernel code.

| Symptom | Check and action |
|---|---|
| Upload fails or no USB device | A charge-only cable can light the board. Use the tested data cable. Return USB to Windows for `pio device list` and flashing. Close monitors, then pass it back via VirtualBox. `lsusb -d 10c4:ea60` checks guest ownership. |
| USB exists but no serial node | Check `sudo dmesg -w` while reconnecting at the desk, `sudo modprobe cp210x`, `ls -l /dev/serial/by-id/` and `ls /dev/ttyUSB*`. A replug can change the suffix. A VirtualBox CP2102 USB filter is optional after manual attachment works. |
| Permission denied or port busy | Check `id`, `ls -l /dev/ttyUSB0` and `sudo fuser -v /dev/ttyUSB0`. Use `sudo` for raw setup and attachment. For regular serial access use the device's group, typically `sudo usermod -aG dialout "$USER"` then log out and in. Stop only the identified owner. Never make the port world-writable. |
| Garbage or every line rejected | Check 921600 on both sides. CAN uses 500000 bits/s independently. Stop the discipline before raw capture. Inspect `od -An -tx1 -N 136 bench.raw`. Expect `24` for dollar, `2c` for comma and `0a` once per 34 bytes. Extra `0d` suggests CR or `println`. |
| First line broken or some IDs missing | Starting midway is normal. Repeated failures suggest competing readers, a bad checksum range or resetting state per callback. Ensure both consumers read sockets. Check the 33-byte bound before writing. |
| Build errors or invalid module format | Compare `uname -r` with `modinfo -F vermagic module/cartap.ko` and the installed headers. Rebuild in the guest after kernel changes. Check `receive_buf` parameter types in the guest's `include/linux/tty_ldisc.h`. Read the first compiler error. |
| `insmod` reports unknown symbol, file exists or key rejected | Load `can`, `can_raw` and `can_dev` first. Check `lsmod`, `/proc/tty/ldiscs` and old automatic services. For signature enforcement check `mokutil --sb-state` if installed and use the lab-approved [Ubuntu module signing process](https://documentation.ubuntu.com/security/security-features/platform-protections/secure-boot/). Do not force-load. |
| No `can0` or link stays down | `insmod` registers only the discipline. Read foreground `ldattach` errors. Check number 29, actual interface name, `register_candev` result and device bitrate before `open_candev`. Run `ip -details -statistics link show can0`. |
| Interface up, no packets | Check `tty->receive_room`, callback table and parsing with the known line. In the saved-batch build press BOOT after opening both sockets. Check that `netif_rx` is actually called. Use a temporary `pr_info_ratelimited` at each boundary. Remove it before presenting. |
| `candump` works but values are wrong | Verify the socket is bound to the expected index. Check bytes against the raw capture. Verify flags, exact length, decimal versus hexadecimal ID, signedness, big-endian order and scale. An unrelated car may use the same ID for another signal. |
| Kernel warning, crash or VM freeze | Stop the demo. Photograph the first warning and call trace. Reboot or restore the snapshot. Inspect `sudo journalctl -k -b -1` if previous logs persist. Revert to the last good checkpoint, review array bounds, pointer types, double frees and close ordering. Restart from a clean guest before testing again. |
| Module still in use | Stop the two readers, bring the link down, stop the exact `ldattach` session or old service, check `lsmod`, then unload. Never force removal. |
| Saved data missing or shorter | Check selected key, expected size, write result and verified LED state. Avoid erase and reflash before export. Reopen the socket before pressing BOOT. Export twice. Compare files without changing the original. |
| No car frames | Keep receive-only protection in place. Check controller initialization, correct pin mapping and documented vehicle bitrate. The gateway may be quiet, use another protocol, or expose only diagnostic responses. A quiet port is not evidence of a failed kernel module. Return to replay. |

## Ten-minute discussion

| Time | Speaker | Show and explain |
|---|---|---|
| 0:00–1:30 | Member 1 | Identify the recording source and the actual board. Explain the two independent bit rates. Show record 2 and its text line. |
| 1:30–3:30 | Member 2 | Point to the commas and checksum. Explain one split line and how an oversized line is discarded without writing past the array. |
| 3:30–6:00 | Member 3 | Load the module, attach, bring up the link and run `candump`. Explain what is allocated, who owns each packet and when the device disappears. |
| 6:00–8:00 | Member 4 | Start the translator alongside `candump`. Trace `06 76` to 1292.19 RPM. Show the five-byte fallback and identify the mapping assumption. |
| 8:00–9:00 | Members 3 and 4 | Stop the translator while raw packets continue. Stop the reader, bring the link down, detach and show the interface disappear. |
| 9:00–10:00 | All | State the last completed stage, physical safety limits and one limitation. Leave room for a question. |

**Instructor question — why a kernel module?** “We could calculate RPM in any program. Our module owns the TTY receive callback and registers a SocketCAN device with Linux. It turns an arbitrary stream into validated network packets once. Linux distributes them to independent sockets, including an unmodified tool. We can stop our translator without stopping reception.”

**Limits to state plainly.** A socket can drop data if its reader falls behind. A Linux receive time is not the original bus time. A static listen-only flag reports a driver setting. The controller and physical transceiver enforce bus silence. No car-specific value is proven by a plausible example alone.

**Optional only after the working demo is saved.** Preserve original timing in a versioned recording format, add one drop counter, or display one verified signal on the small screen. Pick at most one. Leave the web dashboard, automatic startup, watchdog, fault injection, black box and simulation out of the deadline build.
