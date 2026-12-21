# Stage 2 firmware

Use the whole clone. Run these from the repository root.

| Command | Result |
|---|---|
| `pio run -d stage-2/firmware -e practice` | USB-only practice with [128 records](practice.bin) and the [shared encoder](../../lib/replay/src/). |
| `pio run -d stage-2/firmware -e field` | Field build defaults to idle. The temporary capture function always fails. |

[Storage guide](../2-storage/guide.md) · [Capture guide](../1-capture/guide.md) · [Safety gates](../shared/checklist.md)

**No vehicle connection until the hardware and firmware checks pass.**
