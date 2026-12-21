# Member 3 · Export a socket recording

**First verify the Stage 1 driver on hardware.** The board’s USB output has passed. [Check the two socket readers](../../stage-1/module/verification.md#hardware-sign-off) before the team demo. No kernel changes are required. Your Stage 2 addition is a small userspace save mode. The independent packing check can run without the board.

## 1 · Keep existing commands working

Work in `stage-2/translator/`. Create a Stage 2 version of `user/translate.c` based on the [Stage 1 reader](../../stage-1/translator/user/translate.c). Add `user/save.c` and `user/save.h` for export. Keep the original reader working independently.

Reuse Moataz’s display and tests in place. In your new Makefile define `S1 := ../../stage-1/translator`. Include `-I$(S1)/user` and link `$(S1)/user/show.c` with your reader and `user/save.c`. Build `check-decoder` from `$(S1)/checks/decoder.c` and that same display source. Have `make test` build both programs and run `bash $(S1)/checks/test.sh` from the new translator folder. No kernel changes.

| Command from the new translator folder | Behavior |
|---|---|
| `./translate can0` | Existing raw display |
| `./translate can0 --toyota-example` | Existing example interpretation |
| `./translate can0 --save 128 /private/path/a.bin` | Read exactly 128 valid data frames, close the new file and exit |

Accept exactly five command-line arguments including the program name in save mode. For this milestone compare the count argument with the literal string `"128"`. Reject other counts and unknown combinations. Reuse Moataz's lookup, socket and bind checks. Open the output only after binding. The actual interface name may differ from `can0`.

## 2 · Pack one frame

A [Linux CAN socket](https://docs.kernel.org/networking/can.html) returns a native `struct can_frame`. A native structure contains flags, padding and machine-specific integer order. The [recording format](../shared/contract.md) is a 14-byte record with explicit byte order. Do not write `sizeof(struct can_frame)` bytes to disk.

```c
#include <linux/can.h>
#include <stdbool.h>
#include <stdint.h>

bool pack_frame(const struct can_frame *f, uint8_t out[14]) {
    // Validate flags and length first.
    // Store format and four big-endian ID bytes.
    // Store length. Zero the remaining slots, then copy useful bytes.
    return false;  // replace when complete
}
```

1. Reject a length over 8 and frames with `CAN_ERR_FLAG` or `CAN_RTR_FLAG`. They represent errors and remote transmission requests. Keep unknown data identifiers.
2. Check `CAN_EFF_FLAG` for extended frame format. Use `CAN_EFF_MASK` for extended IDs. For a standard frame, reject bits outside `CAN_SFF_MASK`. Never convert an extended frame into a standard one just because its ID is small.
3. Put `'E'` or `'F'` at offset 0, then write four ID bytes most significant first. Byte 1 is `(id >> 24) & 0xFF`. Byte 4 is `id & 0xFF`.
4. Put `f->len` at offset 5 and copy that many useful bytes at offset 6. Fill every unused position with zero even if unused socket memory contains other values.

## 3 · Test the helper alone

Write `checks/pack.c`. Call the helper on literal structures. Use `memcmp` against hand-written arrays. No device, virtual interface or sender is involved.

```c
struct can_frame f = {
    .can_id = 0x247, .len = 5,
    .data = {0x0C, 0x17, 0x32, 0, 0, 0xAA, 0xAA, 0xAA}
};
// Require a 14-byte result. The final three bytes must be zero.
```

Expected hex is `46 00 00 02 47 05 0C 17 32 00 00 00 00 00`. Also test extended `0x1C4` with length zero, standard `0x7FF`, a length of 9, an error flag and a remote request. An extended ID starts with `45` hex. Invalid input must never increase the saved count.

```bash
cd stage-2/translator
cc -std=c11 -Wall -Wextra -Werror -Iuser user/save.c checks/pack.c -o check-pack
./check-pack
make test
```

Keep the original 11 decoder and 4 command-line checks passing. Add cases for missing filename, count 0, count 129 and an existing output file. A failed command must return nonzero.

## 4 · Save a bounded batch

Use `poll` from `<poll.h>` to wait for input. It lets you distinguish an idle socket from a transfer that has stalled. Allow 30 seconds for BOOT, then a maximum gap of 3 seconds between frames. At the desk each frame is approximately 100 milliseconds apart. A timeout or rejected frame during export fails that attempt. Never combine two button presses in one file.

```text
bind socket → exclusively open new output → print READY to standard error
repeat until 128 records
  wait → read full frame → validate → pack → write all 14 bytes
check final close → report saved record count and byte count
```

- Use `umask 077` in the shell. Use `fopen(path, "wbx")` on Ubuntu to avoid overwriting existing files. Check failure before use. A path must be new.
- Retry an interrupted system call as appropriate. On timeout, short read or a write failure report an incomplete export. Check `fwrite(record, 1, 14, file) == 14` and final `fclose`. Discard only the incomplete file created by this attempt. Never remove a pre-existing path.
- Print READY after opening both resources. Ask the operator to press BOOT only then. When the count is 128 return success and close the socket. Do not log vehicle payloads in the kernel.
- Never send bytes to the serial port or a CAN interface. The driver already provides everything this program needs.

## 5 · Test with the board

Keep the car disconnected. Have Member 2 load practice mode. Attach your Stage 1 driver and bring up the interface using your working procedure. Leave `ldattach` running. Close all direct serial readers first. For field playback use the verified replay input or a short manual press only after READY. Record selection, storage faults and empty recordings produce no replay data. Let the reader time out and investigate the board state. Never join two batches or issue a CAN request. Run the [round trip](../4-verification/guide.md) twice with Moataz.

If the first frame is missing, check the reader was bound before BOOT. Cancel, wait until playback stops and start a fresh file. A 1792-byte file can still have wrong data. The reference comparison is required.

## Done when

- [ ] The original translator commands and checks still work.
- [ ] The helper distinguishes standard and extended frames and zeros padding.
- [ ] The new command refuses overwrites, times out cleanly and saves one batch per press.
- [ ] Two independent practice exports match the supplied binary exactly.

**Discussion** — “The kernel still delivers the standard Linux structure. My userspace exporter removes Linux-specific flags and padding, preserves frame format and writes a portable recording.”
