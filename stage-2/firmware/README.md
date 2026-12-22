# Stage 2 firmware

Use the whole clone. Run these from the repository root.

| Command | Result |
|---|---|
| `pio run -d stage-2/firmware -e practice` | USB-only practice with [128 records](practice.bin) and the [shared encoder](../../lib/replay/src/). Contains no CAN code. |
| `pio run -d stage-2/firmware -e field` | One image for recording and replay. Defaults to idle until a mode policy is selected. |

The field build compiles [passive capture](src/capture.cpp) and [frame packing](include/pack_record.hpp), but capture is disabled. `collect` returns false without starting the controller until the physical transmit lock is verified. CAN reception on the board is still untested.

[Storage guide](../2-storage/guide.md) · [Capture guide](../1-capture/guide.md) · [Safety gates](../shared/checklist.md)

## Laptop tests

These need a C++17 compiler and no board. On Windows, use `g++` and replace `/tmp` with a temporary folder.

[Packing](checks/pack.cpp), including a comparison with the practice data:

```bash
c++ -std=c++17 -Wall -Wextra -Werror -Ilib/replay/src \
    stage-2/firmware/checks/pack.cpp lib/replay/src/replay.cpp \
    -o /tmp/cartap-pack
/tmp/cartap-pack stage-2/firmware/practice.bin stage-2/shared/practice.txt
```

[Collection](checks/collect.cpp), with a [fake controller and clock](checks/fake/):

```bash
c++ -std=c++17 -Wall -Wextra -Werror \
    -Istage-2/firmware/checks/fake -Istage-2/firmware/include \
    stage-2/firmware/checks/collect.cpp -o /tmp/cartap-collect
/tmp/cartap-collect
```

Each run ends with `ALL PASS`. Both tests use the real production code. They cannot prove CAN reception or that the transmitter is physically disabled.

**No vehicle connection until the hardware and firmware checks pass.**
