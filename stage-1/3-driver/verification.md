# Stage 1 driver checks

**Source complete. Physical replay pending.** Build `cartap.ko` inside the Ubuntu guest. Never load a binary built for a different kernel.

| Check | Evidence |
|---|---|
| Build and registration | Member 3 reported successful load, discipline 29 registration, detach and unload on Ubuntu 26.04.1, `7.0.0-44-generic`. |
| Virtual serial test | Member 3 reported `can0` in listen-only mode at 500000 bits/s. One valid `1C4` line increased receive counters by one packet and eight bytes, with zero errors or drops. This checks counters only. |
| Independent build | The submitted source built with `W=1` against Ubuntu `7.0.0-44-generic` headers. `modinfo` confirmed the target. The build reported toolchain and debug metadata notices. The module was not loaded during this check. |
| Offline parser | The [Member 2 checks](../2-parser/cartap-mini/checks/parser.c) passed split, recovery, boundary and recording cases with the submitted parser. All 49 frames and 389 payload bytes matched. |
| Offline handoff | Member 1’s formatter produced the expected 1666 serial bytes. Member 2’s parser handed 49 frames to Moataz’s display function. The first three matched the expected output. This check bypassed the kernel and sockets. |

## Hardware sign-off

- [ ] Pass the USB-powered ESP32 running the Stage 1 clip to Ubuntu. Close serial monitors and follow the [driver steps](README.md).
- [ ] Run `ip -details -statistics link show can0`. Confirm `LISTEN-ONLY` and rising receive counts.
- [ ] Run the [two readers](../README.md). Compare the same `247 → 1C4 → 0B4` sequence in both.
- [ ] Stop the translator and verify `candump` keeps receiving.
- [ ] Stop the reader, bring the link down, detach and confirm the interface disappears. Unload, inspect `sudo dmesg | tail -40` and repeat once.

## Parser consistency

The module folder includes a buildable snapshot of [Member 2’s parser](../2-parser/cartap-mini/module/). After a parser change, update both files together and rebuild. These comparisons should be silent from the repo root.

```bash
cmp stage-1/{2-parser,3-driver}/cartap-mini/module/wire.c
cmp stage-1/{2-parser,3-driver}/cartap-mini/module/wire.h
```
