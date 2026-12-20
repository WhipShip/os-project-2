# Stage 2 · Interfaces

This is a build plan. The team writes the implementations. Keep Stage 1 intact so its 49-frame demo remains available.

## Folders and ownership

Work from the repo root on separate branches. Each person owns the listed files. Commit source only. Keep real recordings and vehicle notes outside the public repository.

| Owner | New files to write | Reuse |
|---|---|---|
| 1 | `stage-2/firmware/src/capture.cpp` | The shared declarations in `stage-2/shared/batch.hpp` |
| 2 | `stage-2/firmware/platformio.ini`, `src/main.cpp` and `src/storage.cpp` inside that firmware folder | Copy `include/replay.hpp` and `src/replay.cpp` from `stage-1/1-firmware/cartap-mini/firmware/` unchanged. |
| 3 | `stage-2/translator/user/save.h`, `save.c`, `translate.c` and the translator Makefile | Start from `stage-1/4-translator/`. Keep its display behavior and tests. |
| 4 | Private test notes based on `verification.md` | `practice.bin` and `practice.txt` in this folder |

Members 1 and 2 include `"../../shared/batch.hpp"` from their new `firmware/src/*.cpp`. Use the namespace `cartap` in the header. Keep `collect` out of the practice build so testing does not depend on Member 1. The Stage 1 parser and kernel driver require no protocol changes.

## Three representations

A Controller Area Network (CAN) data frame carries an identifier (ID), a length and data. All offsets start at zero. Keep data frames only.

| File byte offsets | Meaning |
|---|---|
| 0 | ASCII character F for standard ID or E for extended ID. Preserve E even for a small number. |
| 1–4 | Unsigned ID, most significant byte first. Maximum `0x7FF` for F and `0x1FFFFFFF` for E. No Linux flags. |
| 5 | Binary length, 0–8. |
| 6–13 | Useful bytes in order. Fill unused positions with zero. |

Each binary record occupies 14 bytes. The whole file is 128 records, **1792 bytes**. No header, timestamps, status messages or end marker. On serial, reuse `encode_record` to generate 34 bytes per line, including one line feed. Write 34 bytes at 921600 baud. Linux delivers a 16-byte `struct can_frame` per socket read. Never write that native structure directly to the recording.

```text
File     46 00 00 01 C4 08 06 76 00 00 00 00 00 49
Serial   $F,000001C4,8,0676000000000049,2E     (then LF)
Socket   1C4 [8] 06 76 00 00 00 00 00 49
```

## One action per BOOT press

| Firmware build | Selected storage key | If missing | If valid |
|---|---|---|---|
| Practice, desk only | `practice` | Seed once from the supplied practice file, then wait. | Wait for BOOT, replay once, then wait. |
| Capture, standalone | `capture` | Wait for BOOT, collect a complete batch and save once. | Do not start CAN. Wait for BOOT, replay once, then wait. |

Use namespace `cartap` in non-volatile storage. Select the mode at build time. No automatic detection, fallback or erase. A failed read, invalid record or unexpected size must stop operation and preserve the saved bytes. A failed capture must never be labeled successful.

Replay starts at record zero. Allow 100 milliseconds between records. Expect about 12.8 seconds, 128 frames and 4352 serial bytes. After that, stay silent. Start both laptop readers **before** pressing BOOT. Every press requires a release first.

## Practice evidence

`practice.bin` contains two copies of the [Stage 1 clip](https://github.com/WhipShip/os-project-2/blob/main/stage-1/shared/README.md), then its first 30 records. `practice.txt` contains the corresponding serial bytes. They come from the same [public Prius log](https://github.com/Tombasium/OBD2-Prius3-Python/blob/master/candump-2019-10-04_125707%20-%20Copy.log). Timing is deliberately slowed. The first frame is `247`, the last is `1C4`. Only practice data has these known values. Never require a real vehicle to produce those IDs.

After a successful desk round trip the team can demonstrate persistent storage and USB export. Only claim a vehicle capture after an actual authorized session. Two matching exports establish repeatability. They cannot establish that the original bus had no dropped frames.
