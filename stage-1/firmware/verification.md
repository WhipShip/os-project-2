# Stage 1 firmware checks

**Member 1 hardware verification complete. Team integration pending.** USB power only, car disconnected throughout.

| Check | Evidence |
|---|---|
| Source | The original test used commit `e7b0606`. See the [current source](src/), [encoder](../../lib/replay/src/) and [checks](../checks/). The reorganized build has not been reflashed for this report. |
| Build | PlatformIO Core 6.2.0, `espressif32` 9.0.0, `framework-arduinoespressif32` 4.40000.0, environment `esp32dev`. RAM 7.1% (23,216 B), flash 21.8% (285,677 B), `firmware.bin` 289,584 B. |
| Board identification | `esptool` 4.7 in the Ubuntu VM: ESP32-D0WD-V3, revision 3.1, dual core 240 MHz, 40 MHz crystal, 4 MB flash. The ROM loader required `--no-stub`. Matches `esp32dev` (ESP32, 4 MB). |
| Flash | Four images from the build, checked with SHA-256 inside the VM before writing, then written with `esptool` 4.7. Addresses come from `pio project metadata` and the Arduino builder, not from guesses (table below). |
| Serial output | 921600 baud, 8N1. A raw capture of 5,576 bytes contained two consecutive 49-frame cycles, each byte-for-byte identical to [expected.txt](../checks/expected.txt). |
| Power loss | After unplugging and reconnecting USB (and reattaching it to the VM), a 5,134-byte capture again matched all 49 frames. Replay resumes automatically without a button press. |
| Timing | The 100 ms delay is in `main.cpp`. Physical timing measured through VirtualBox USB passthrough was **inconclusive**; no timing claim is made. |
| Team pipeline | **Not yet run on hardware.** Parser → driver → `can0` → `candump` → translator remains for the [hardware sign-off](../module/verification.md#hardware-sign-off). |

## Flash layout used

| Offset | Image | Source |
|---|---|---|
| `0x1000` | `bootloader.bin` | `.pio/build/esp32dev/` |
| `0x8000` | `partitions.bin` | `.pio/build/esp32dev/` (Arduino default table: app0 at `0x10000`, 1.25 MB) |
| `0xe000` | `boot_app0.bin` | `framework-arduinoespressif32/tools/partitions/` |
| `0x10000` | `firmware.bin` | `.pio/build/esp32dev/` |

Flash settings from `boards/esp32dev.json`: mode `dio`, frequency `40m`, size `4MB`. `ota_data_initial.bin` belongs to ESP-IDF builds and is not used here.

```bash
sudo esptool --chip esp32 --port /dev/ttyUSB0 --baud 115200 --no-stub flash_id
sudo esptool --chip esp32 --port /dev/ttyUSB0 --baud 115200 --before default_reset --after hard_reset --no-stub \
  write_flash --flash_mode dio --flash_freq 40m --flash_size 4MB \
  0x1000 bootloader.bin 0x8000 partitions.bin 0xe000 boot_app0.bin 0x10000 firmware.bin
```

The image hash depends on the build directory, so a rebuild elsewhere can differ in a few checksum bytes while the code is identical. Raw captures and binaries stay with Member 1 and are not committed.
