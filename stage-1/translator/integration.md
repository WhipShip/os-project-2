# CarTap | Moataz’s terminal translator

This receive-only C program reads Classical CAN frames from a Linux SocketCAN interface. It prints raw bytes by default. The optional Toyota example profile adds RPM and speed for two known messages.

The driver and translator run in the same Linux environment and network namespace. Build the [combined driver and parser](../module/) from `stage-1/`. The translator has its own Makefile in `stage-1/translator/`.

## 1. Build and check on Ubuntu

From the repository root, run the following commands.

```bash
sudo apt update
sudo apt install build-essential linux-libc-dev can-utils iproute2
cd stage-1/translator
make
make test
```

Expect 11 decoder cases and 4 command-line checks to pass. These checks need no hardware or driver. To build the translator alone without Make, run this from `stage-1/translator/`.

```bash
gcc -std=c11 -Wall -Wextra -Werror -O2 user/show.c user/translate.c -o translate
```

## 2. Integrate with Member 3's driver

For Stage 1, use the ESP32 replay firmware on USB power with the car disconnected. Close serial monitors. The combined parser and driver, matching kernel headers and firmware come from the team. The driver owns the serial port. The translator only opens a CAN socket.

**If the driver already exposes an active interface, go straight to Terminal C.** Otherwise follow the [team build guide](../../docs/build-guide.md) as summarized below.

### Terminal A — Member 3, from the repository root

```bash
cd stage-1
make -C /lib/modules/$(uname -r)/build M="$PWD/module" W=1 modules
sudo modprobe -a can can_raw can_dev
sudo insmod module/cartap.ko
cat /proc/tty/ldiscs
```

Confirm cartap is registered as discipline 29. Substitute the actual ESP32 serial port below. Leave this command running in the foreground.

```bash
sudo ldattach -d -s 921600 29 /dev/ttyUSB0
```

### Terminal B — verify raw reception

Run `ip -br link` and identify the new interface. Substitute its actual name everywhere below if it differs from can0.

```bash
sudo ip link set can0 up
ip -details -statistics link show can0
candump can0
```

### Terminal C — from `stage-1/translator/`

```bash
./translate can0 --toyota-example
```

For raw output alone, run `./translate can0`.

Wait for the five-byte marker in the repeating recording. Both readers should show the same IDs, lengths and bytes in order. The translator should print the following lines with decoding enabled.

```text
STD 247 [5] 0C 17 32 00 00
STD 1C4 [8] 06 76 00 00 00 00 00 49 | Toyota example: 1292.19 RPM
STD 0B4 [8] 00 00 00 00 A9 0B C0 30 | Toyota example: 30.08 km/h
```

The sample uses Corolla rules on a Prius recording. Treat the numbers as example interpretations only. Extended frames, unknown IDs and other valid lengths stay raw.

## 3. Stop and troubleshoot

1. Press Ctrl+C in C. Confirm candump keeps receiving frames.
2. Stop candump in B. Run `sudo ip link set can0 down`.
3. Have Member 3 stop ldattach with Ctrl+C in A, verify the interface disappears with `ip -br link`, then run `sudo rmmod cartap`.

If interface lookup fails, check the interface name and that both processes are in the same Linux environment. Loading the module alone does not create can0. Check ldattach errors if the interface is absent. If both readers wait, check the firmware replay and RX counters. If only raw bytes appear, verify the profile flag, standard frame format and eight-byte length.

## Source files

- user/translate.c handles arguments, interface lookup, socket binding and blocking reads.
- user/show.h and user/show.c declare and implement frame validation, display and scaling.
- checks/decoder.c and checks/decoder-expected.txt define the offline cases and expected output.
- checks/test.sh runs the offline decoder and argument checks. The existing optional vcan.sh script is outside the team workflow.
