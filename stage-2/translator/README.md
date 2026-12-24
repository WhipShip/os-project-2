# Stage 2 · Translator with file export

Reads `can0` and can save one 128-frame replay to a file. It never writes to the serial port or a CAN interface. The display code and its checks come from [Stage 1](../../stage-1/translator/), so use the whole clone.

| Command from this folder | Result |
|---|---|
| `make test` | Build, then run the offline checks. No board needed. |
| `./translate can0` | Raw frames |
| `./translate can0 --toyota-example` | Example RPM and speed |
| `./translate can0 --save 128 FILE` | Save one replay to a new file and exit |

## Save one replay

**USB power only. Car disconnected.**

1. [Attach the Stage 1 driver](../../stage-1/module/README.md) and bring up `can0`. Use the actual interface name if it differs.
2. Run `umask 077`, then start the save with a new file name outside the repository.
3. Wait for `READY`, then press and release BOOT once. After about 13 seconds expect `Saved 128 frames (1792 bytes)`.

It waits 30 seconds for the first frame and 3 seconds between frames. A timeout, a rejected frame or a lost interface ends with status 1 and removes the unfinished file. Wait for the board to go quiet, then start a new file. Existing files are never overwritten. Ctrl+C can leave an empty file behind.

To check two exports, follow [Moataz's round trip](../4-verification/guide.md). [Record format](../shared/contract.md#three-representations) · [Export guide](../3-export/guide.md)

## Optional virtual CAN checks

These need `can-utils` and send test frames into `vcan0` only.

```bash
sudo modprobe vcan
sudo ip link add dev vcan0 type vcan
sudo ip link set vcan0 up
make test-vcan
make test-practice
```

`make test-practice` replays [practice.bin](../firmware/practice.bin) through `vcan0` and requires an identical export.
