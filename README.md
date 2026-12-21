# CarTap

**ESP32 → USB → Linux `can0` → terminal**

[Stage 1 demo](stage-1/) · [Offline checks](stage-1/checks/) · [Stage 2](stage-2/) · [Build guide](docs/build-guide.md)

| Member | Stage 1 | Stage 2 |
|---|---|---|
| 1 | [Replay firmware](stage-1/firmware/) | [Passive capture](stage-2/1-capture/) |
| 2 | [Parser](stage-1/module/parser.md) | [Modes and storage](stage-2/2-storage/) |
| 3 | [Kernel driver](stage-1/module/) | [File export](stage-2/3-export/) |
| 4 · Moataz | [Translator](stage-1/translator/) | [Round-trip checks](stage-2/4-verification/) |

[Board replay verified](stage-1/firmware/verification.md) · [Team hardware test pending](stage-1/module/verification.md#hardware-sign-off) · [Vehicle safety gates](stage-2/shared/checklist.md)

**USB power only at the desk.** Disconnect the vehicle before connecting USB.
