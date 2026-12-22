# Stage 2 — CAN Translator and Exporter

This folder contains the userspace SocketCAN translator and fixed-record exporter. The translator itself only reads frames; it does not modify the kernel driver or transmit CAN frames. The virtual-CAN integration scripts inject test frames into `vcan0` only.

## Build and basic tests

Run from this folder:

```bash
make
make test
```

`make test` checks decoding, command-line validation, frame packing, file protection, and a 128-frame export using a local test socket.

## Virtual CAN integration tests

These tests are for the Linux virtual CAN interface `vcan0` only. They inject test frames into that virtual interface; they are not hardware or vehicle tests.

If `vcan0` is not already available, create it with:

```bash
sudo modprobe vcan
sudo ip link add dev vcan0 type vcan
sudo ip link set vcan0 up
```

Then run:

```bash
make test-vcan
```

If the interface already exists, do not run the `ip link add` command again.

## Practice dataset comparison

With the team's `practice.bin` file available, run:

```bash
make test-practice PRACTICE=/path/to/practice.bin
```

The script replays the 128 records through `vcan0` and checks that the exporter produces an identical file.

## Running the translator

```bash
./translate vcan0
./translate vcan0 --toyota-example
./translate vcan0 --save 128 /tmp/export.bin
```

The save mode creates a new file and refuses to overwrite an existing one. Each record is 14 bytes, so a successful 128-frame export is 1,792 bytes.

## Export record format

| Byte(s) | Meaning |
|---|---|
| 0 | `F` for standard ID, `E` for extended ID |
| 1–4 | CAN ID, big-endian |
| 5 | Payload length (0–8) |
| 6–13 | Payload, zero-padded to 8 bytes |

Remote frames, error frames, invalid identifiers, and frames longer than 8 bytes are rejected by the exporter.

## Hardware handoff notes

The current implementation expects a Linux SocketCAN interface name as its first argument. The next developer should first verify the firmware and adapter in an isolated desk/lab setup using the team's USB-only practice firmware. Keep the test disconnected from any vehicle network. Confirm the adapter exposes a receive-only SocketCAN interface, note its actual Linux interface name, and pass that name in place of `vcan0`. Do not change the exporter format or send frames from this program.

If the hardware uses a different interface setup, document that setup separately and make only the necessary interface/configuration changes after the isolated lab setup is verified. The current code does not configure a physical CAN adapter or firmware.

## Cleanup

```bash
make clean
```
