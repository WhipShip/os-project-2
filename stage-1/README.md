# Stage 1 · Team demo

**USB only. Car disconnected.** [Board replay verified](firmware/verification.md) · [Team hardware test pending](module/verification.md#hardware-sign-off)

From the repository root run `make -C stage-1 test` on Ubuntu. This checks the formatter, parser and translator without a board or a loaded module.

| Member | Source and instructions | Offline guide |
|---|---|---|
| 1 | [Firmware](firmware/) and [shared encoder](../lib/replay/src/) | [ZIP](firmware/member-1.zip) |
| 2 | [Parser](module/parser.md) and [checks](checks/) | [ZIP](module/member-2.zip) |
| 3 | [Kernel module](module/) using the same `wire.c` | [ZIP](module/member-3.zip) |
| 4 · Moataz | [Translator](translator/) | [ZIP](translator/member-4.zip) |

1. Pass the flashed CP2102 to Ubuntu. Close serial monitors. Replay starts automatically.
2. Member 3 [attaches the driver](module/README.md) in Terminal A and brings up `can0` in B.
3. Member 2 runs `candump can0` in B.
4. Moataz runs `./stage-1/translator/translate can0 --toyota-example` from the repo root in C.

Watch for `247 → 1C4 → 0B4`. Stop C and verify B continues. [Detach and unload](module/README.md).

**Upgrading an old clone?** Save local work, pull from the repository root and reopen the folders above. Rebuild from source. Ignore old local build directories.
