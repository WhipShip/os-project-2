# Stage 2 · Interfaces

[Member 2’s firmware](../firmware/) is in the repository. Capture, export and hardware verification are pending. Keep Stage 1 available for the 49-frame demo.

## Folders and ownership

Work from the repo root on separate branches. Each person owns the listed files. Commit source only. Keep real recordings and vehicle notes outside the public repository.

| Owner | Files | Reuse |
|---|---|---|
| 1 | `stage-2/firmware/src/capture.cpp` and mode-input evidence | The shared declarations in `stage-2/shared/batch.hpp` |
| 2 | `stage-2/firmware/platformio.ini`, `src/main.cpp`, `src/mode.cpp` and `src/storage.cpp` | Both projects build the [shared encoder](../../lib/replay/src/) through `lib_dir`. |
| 3 | `stage-2/translator/user/save.h`, `save.c`, `translate.c` and the translator Makefile | Reference the [Stage 1 display and checks](../../stage-1/translator/) directly as described in the [export guide](../3-export/guide.md). |
| 4 | Private test notes based on `verification.md` | [practice.bin](../firmware/practice.bin) and [practice.txt](practice.txt) |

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

## One button, one action

[Decision record](proposal.md) · [Required hardware checks](checklist.md) · [C++ declarations](batch.hpp)

The field image is built once and used unchanged in the car and at the desk. The saved data decides **what** can be replayed. It never decides **which action** BOOT requests.

| Build or policy | Action after a stable BOOT press and release |
|---|---|
| `practice`, default build | USB desk only. Seed `cartap/practice` once if missing, then replay it once per press. No CAN code or field-slot writes. |
| `field`, unconfigured | Idle. Neither capture nor replay. |
| `field`, verified GPIO32 divider or separate switch | Stable record selection → collect a new batch even if a recording exists. Stable replay selection → read and replay the selected slot once. |
| `field`, explicit manual policy | After a safe, operator-confirmed setup, a short press under 1 second requests replay. Hold at least 3 seconds for record. Release between 1 and 3 seconds does nothing. |

Select exactly one field policy deliberately. No automatic fallback between policies. Prefer the measured divider, then an independent mode switch, then manual control if reliable sensing is unavailable. The existing transceiver MODE switch is reserved for the safety lock. Manual gestures select an action and cannot detect power sources. Never use gestures to override a failed sensor or an unsafe connection.

Wait for an initial release. Debounce for 50 ms and act only on release. Ignore input while busy. Re-arm after a fresh stable release. A changing, conflicting or unqualified selection cancels the press. Keep the controller off in idle and replay. Reject a capture request unless the independent hardware gate is confirmed. A compile-time gate is a record of the human check, never proof on its own.

## Record and replace

1. Read the current selection before starting. Missing recording permits capture. Storage errors block it. Collect exactly 128 valid frames in RAM within 30 seconds. Stop and uninstall the controller before any flash write.
2. Use non-volatile storage namespace `cartap`. Keys `cap_a` and `cap_b` each hold one binary batch. Byte key `active` is 0 for a deliberately initialized empty store, 1 for A and 2 for B. For a genuinely fresh store, confirm all three keys are absent. Only after a valid first capture, initialize and verify 0 before the first slot write. Boot, idle and empty replay must not create field keys. Preserve any older single-key `capture` data for manual recovery. Do not silently migrate or erase it.
3. Target A when empty, otherwise the opposite slot. Validate, write exactly 1792 bytes, reopen, read back all bytes, compare and revalidate all records. Only then change `active` and re-read it. Never update the current slot in place.
4. On failure before switching, keep the prior selection. Once switching starts, an uncertain result means stop and reread on restart. Trust only a valid selector pointing to a validated batch. A confirmed 0 means empty even if an uncommitted candidate exists. Missing selector with populated slots, invalid selector, bad selected data or read error means idle and preserve both. Never guess which recording is newer.
5. On success, the next record request repeats the same process with the other slot. This retains the current batch during replacement, not a permanent history. Export important data before further sessions.

## Replay and export

If empty, indicate no recording and send nothing. Otherwise validate the full selected batch, start at record zero and emit 128 lines once. Allow 100 milliseconds between records. Expect roughly 12.8 seconds, 4352 serial bytes, then silence. Start both readers before BOOT. Wait for the exporter to say READY. Each later replay starts from zero. The Linux path has no slot, gesture or mode fields.

## Practice evidence

`practice.bin` contains two copies of the [Stage 1 clip](https://github.com/WhipShip/os-project-2/blob/main/stage-1/checks/README.md), then its first 30 records. `practice.txt` contains the corresponding serial bytes. They come from the same [public Prius log](https://github.com/Tombasium/OBD2-Prius3-Python/blob/master/candump-2019-10-04_125707%20-%20Copy.log). Timing is deliberately slowed. The first frame is `247`, the last is `1C4`. Only practice data has these known values. Never require a real vehicle to produce those IDs.

After a successful desk round trip the team can demonstrate persistent storage and USB export. Only claim a vehicle capture after an actual authorized session. Two matching exports establish repeatability. They cannot establish that the original bus had no dropped frames.
