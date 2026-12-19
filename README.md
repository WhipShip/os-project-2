# CarTap

Stage 1 build guides and test data for **ESP32 → USB → Linux `can0` → terminal**.

**USB power only. Leave the car disconnected.**

| Member | Start here | First check |
|---|---|---|
| 1 | [ESP32 firmware](stage-1/1-firmware/) | Compare 49 serial lines |
| 2 | [C parser](stage-1/2-parser/) | Parse valid and broken lines |
| 3 | [Kernel driver](stage-1/3-driver/) | Register discipline 29 |
| 4 | [Terminal translator](stage-1/4-translator/) | Decode two sample frames |

[Team demo](stage-1/) · [Shared files](stage-1/shared/) · [Full guide, Stages 1–3](docs/build-guide.md)
