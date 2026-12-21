# CarTap

**ESP32 → USB → Linux `can0` → terminal**

| Member | [Stage 1 · Replay](stage-1/) | [Stage 2 · Record and replay](stage-2/) |
|---|---|---|
| 1 | [Firmware](stage-1/1-firmware/) | [Passive capture](stage-2/1-capture/) |
| 2 | [Parser](stage-1/2-parser/) | [Modes and storage](stage-2/2-storage/) |
| 3 | [Kernel driver](stage-1/3-driver/) | [File export](stage-2/3-export/) |
| 4 · Moataz | [Translator](stage-1/4-translator/) | [Round-trip checks](stage-2/4-verification/) |

[Stage 1 board replay verified](stage-1/1-firmware/verification.md) · [Team hardware test pending](stage-1/3-driver/verification.md#hardware-sign-off) · [Stage 2 design](stage-2/shared/contract.md)

**Desk work uses USB power only.** Disconnect the car before connecting USB.

[Stage 1 demo](stage-1/) · [Stage 2 checklist](stage-2/shared/checklist.md) · [Full build guide](docs/build-guide.md)
