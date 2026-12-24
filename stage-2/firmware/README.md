# Stage 2 firmware

Use the whole clone. Run these from the repository root.

| Command | Result |
|---|---|
| `pio run -d stage-2/firmware -e practice` | USB-only practice with [128 records](practice.bin) and the [shared encoder](../../lib/replay/src/). Contains no CAN code. |
| `pio run -d stage-2/firmware -e field` | One image for recording and replay. Defaults to idle until a mode policy is selected. |

The field build compiles [passive capture](src/capture.cpp) and [frame packing](include/pack_record.hpp), but capture is disabled. `collect` returns false without starting the controller until the physical transmit lock is verified. CAN reception on the board is still untested.

[Storage guide](../2-storage/guide.md) · [Capture guide](../1-capture/guide.md) · [Safety gates](../shared/checklist.md)

## Laptop tests

One command builds and runs everything below. It needs Bash and a C++17 compiler, no board. On Windows, use Git Bash with the compiler's folder on `PATH`.

```bash
bash stage-2/firmware/checks/run.sh
```

| Part | What it does |
|---|---|
| [pack.cpp](checks/pack.cpp) | Tests [packing](include/pack_record.hpp) and compares it with the practice data. |
| [collect.cpp](checks/collect.cpp) | Tests [collection](src/capture.cpp) against a [simulated controller and clock](checks/fake/). |
| [simulate.cpp](checks/simulate.cpp) | Demonstrates the whole path, from simulated CAN messages to serial lines. |

The run ends with `ALL PASS` and prints its output folder. To choose a folder, add it to the command. The folder then holds `practice.bin`, `practice.txt`, `mixed.bin` and `mixed.txt`. The first two are identical to the team's [practice data](practice.bin). The mixed pair contains standard and extended IDs.

All three use the real production code. They cannot prove CAN reception or that the transmitter is physically disabled.

**No vehicle connection until the hardware and firmware checks pass.**
