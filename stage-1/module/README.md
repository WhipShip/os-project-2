# 2 + 3 · One Linux kernel module

| Owner | Source | Guide |
|---|---|---|
| 2 | [wire.c](wire.c) and [wire.h](wire.h) | [Parser](parser.md) · [ZIP](member-2.zip) |
| 3 | [driver.c](driver.c) and [Makefile](Makefile) | [Driver](driver.md) · [ZIP](member-3.zip) |

From the repo root run `make -C stage-1 parser-test`. After any source change, rebuild `cartap.ko` below. [Verification](verification.md)

**Ubuntu VM · USB only · Car disconnected.** From the repo root, with matching kernel headers installed, run the following in Terminal A.

```bash
cd stage-1
make -C /lib/modules/$(uname -r)/build M="$PWD/module" W=1 modules
sudo modprobe -a can can_raw can_dev
sudo insmod module/cartap.ko
sudo ldattach -d -s 921600 29 /dev/ttyUSB0
```

Use the actual serial port. Leave A running. In Terminal B, check the new name with `ip -br link` and run `sudo ip link set can0 up`.

[Run both readers](../README.md). To stop, close the readers, run `sudo ip link set can0 down`, press Ctrl+C in A, then run `sudo rmmod cartap`.
