# Stage 2 · Record again, replay on demand

**Design ready for implementation.** Keep the 128-frame format and Stage 1 Linux path. One field image handles recording and replay. Practice stays USB-only.

| Member | Next task |
|---|---|
| [1 · Capture](1-capture/) | Verify the physical transmit lock and mode input. Collect 128 frames. |
| [2 · Storage](2-storage/) | Interpret BOOT and replace a recording using two slots. |
| [3 · Export](3-export/) | Verify Stage 1 on hardware, then implement `--save 128`. |
| [4 · Moataz](4-verification/) | Check repeat replay, interrupted saves and idle behavior. |

[Contract](shared/contract.md) · [Decisions](shared/proposal.md) · [Vehicle safety gates](shared/checklist.md) · [Practice data](shared/practice.bin)

**Vehicle tests pending. Never connect USB and the vehicle together.**
