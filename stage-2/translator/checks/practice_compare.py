import socket
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

source = Path(sys.argv[1]).read_bytes()

if len(source) != 1792:
    raise SystemExit("Invalid practice.bin size")

records = [source[i:i+14] for i in range(0, len(source), 14)]

with tempfile.TemporaryDirectory() as tmp:
    output = str(Path(tmp) / "export.bin")

    process = subprocess.Popen(
        ["./translate", "vcan0", "--save", "128", output],
        stderr=subprocess.PIPE,
        text=True
    )

    ready = process.stderr.readline()
    if "READY:" not in ready:
        raise SystemExit(f"Translator did not start: {ready}")

    sender = socket.socket(socket.AF_CAN, socket.SOCK_RAW, socket.CAN_RAW)
    sender.bind(("vcan0",))

    try:
        for record in records:
            kind = record[0]
            can_id = int.from_bytes(record[1:5], "big")
            length = record[5]
            data = record[6:14]

            if kind == ord("E"):
                can_id |= 0x80000000
            elif kind != ord("F"):
                raise ValueError("Invalid frame type")

            if length > 8:
                raise ValueError("Invalid frame length")

            frame = struct.pack(
                "=IB3x8s", can_id, length, data
            )
            sender.send(frame)
            time.sleep(0.002)
    finally:
        sender.close()

    if process.wait(timeout=5) != 0:
        raise SystemExit("Export failed")

    exported = Path(output).read_bytes()

    if exported != source:
        raise SystemExit("FAIL: exported file differs from practice.bin")

    print("PASS: practice.bin matches all 128 exported records")
