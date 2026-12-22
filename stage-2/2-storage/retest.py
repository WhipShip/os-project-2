#!/usr/bin/env python3
"""Stage 2 Member 2 board retest. Run one test: python3 stage-2/2-storage/retest.py 1

Flashes the right build if needed, says when to press BOOT, checks every byte
and appends the result to ~/cartap-retest/report.txt. Standard library only.
"""
import argparse
import glob
import hashlib
import os
import re
import select
import shutil
import subprocess
import sys
import termios
import time
from datetime import datetime
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
FIRMWARE = REPO / "stage-2/firmware"
WANT = (REPO / "stage-2/shared/practice.txt").read_bytes()
RECORDING = (FIRMWARE / "practice.bin").read_bytes()
OUT = Path.home() / "cartap-retest"

APP_ADDR = "0x10000"
NVS_ADDR, NVS_SIZE = "0x9000", "0x5000"     # Arduino default partition table
FLASH_BAUD = "57600"                        # the speed that worked last time

# firmware.bin files already tested on the board (Member 1's report).
KNOWN = {
    "practice": "34b94165a2e4b4fe35fa066ff7f2442e868b429fe6fe89c9a9e3111393898563",
    "field": "bbfeed7a9f6e58bad39dfba724f16402d26c52dd961efac9134e6a88eda4d428",
}
FRAME = re.compile(rb"\$[FE],[0-9A-F]{8},[0-8],[0-9A-F]{16},[0-9A-F]{2}\n")
# The ESP32 prints this (44 bytes with line endings), then restarts itself.
BROWNOUT = re.compile(rb"[\r\n]*(?:[A-Z] BOD: )?Brownout detector was triggered[\r\n]*")


class Stop(Exception):
    """The test could not run. This is not a firmware failure."""


def say(text):
    print(f"\n>>> {text}", flush=True)


def ask(question):
    return input(f"\n>>> {question} ").strip().lower()


# ---- Port ------------------------------------------------------------------
def find_port(chosen):
    ports = [chosen] if chosen else sorted(glob.glob("/dev/ttyUSB*"))
    ports = [p for p in ports if os.path.exists(p)]
    if not ports:
        raise Stop("No board found. In VirtualBox: Devices > USB > CP2102, then rerun.")
    if len(ports) > 1:
        raise Stop(f"Several ports found: {ports}. Rerun with --port and the right one.")
    port = ports[0]
    if not os.access(port, os.R_OK | os.W_OK):
        print("Your password may be needed once to open the USB port.")
        subprocess.run(["sudo", "chmod", "a+rw", port], check=True)
    if subprocess.run(["pgrep", "-x", "ldattach"], stdout=subprocess.DEVNULL).returncode == 0:
        raise Stop("ldattach is running and takes the serial data. Stop it, then rerun.")
    return port


def open_port(port):
    fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    attr = termios.tcgetattr(fd)
    attr[0] = attr[1] = attr[3] = 0                             # raw bytes
    attr[2] = termios.CS8 | termios.CREAD | termios.CLOCAL      # 8N1
    attr[4] = attr[5] = termios.B921600
    termios.tcsetattr(fd, termios.TCSANOW, attr)
    termios.tcflush(fd, termios.TCIFLUSH)
    return fd


class Capture:
    """Collects serial bytes and remembers when each chunk arrived."""

    def __init__(self, port):
        self.fd = open_port(port)
        self.start = time.monotonic()
        self.raw = bytearray()
        self.chunks = []            # (seconds, offset of first byte)
        self.first = self.last = None   # time of the first and last '$'

    def now(self):
        return time.monotonic() - self.start

    def read_for(self, seconds, until=lambda: False):
        end = self.now() + seconds
        while self.now() < end and not until():
            if not select.select([self.fd], [], [], 0.05)[0]:
                continue
            try:
                data = os.read(self.fd, 4096)
            except BlockingIOError:
                continue
            except OSError as e:
                raise Stop(f"USB connection lost during the capture ({e}).")
            if not data:
                raise Stop("USB connection lost during the capture.")
            t = self.now()
            self.chunks.append((t, len(self.raw)))
            self.raw += data
            if b"$" in data:
                self.first = t if self.first is None else self.first
                self.last = t

    def time_at(self, offset):
        t = 0.0
        for when, start in self.chunks:
            if start > offset:
                break
            t = when
        return t

    def close(self):
        os.close(self.fd)

    def save(self, name):
        OUT.mkdir(exist_ok=True)
        base = OUT / f"{datetime.now():%Y%m%d-%H%M%S}-{name}"
        base.with_suffix(".raw").write_bytes(self.raw)
        with base.with_suffix(".times").open("w") as f:
            f.writelines(f"{t:.6f} {offset}\n" for t, offset in self.chunks)
        return base.with_suffix(".raw")


# ---- Flashing --------------------------------------------------------------
def esptool(port, *args):
    tool = shutil.which("esptool") or shutil.which("esptool.py")
    if not tool:
        raise Stop("esptool is missing. Install it with: sudo apt install esptool")
    cmd = [tool, "--chip", "esp32", "--port", port, "--baud", FLASH_BAUD, "--no-stub"]
    r = subprocess.run(cmd + [str(a) for a in args], text=True,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    return r.returncode == 0, r.stdout


def same_in_flash(port, addr, path):
    """The chip hashes its own flash, so serial noise can't fake a match."""
    for _ in range(3):
        ok, text = esptool(port, "verify_flash", addr, path)
        if ok:
            return True
        if re.search(r"verif\w+ failed", text, re.I):
            return False
    raise Stop("esptool could not talk to the board:\n" + text[-600:])


def find_firmware(env):
    """Use the binary that was already tested, otherwise build it."""
    for folder, dirs, files in os.walk(Path.home()):
        dirs[:] = [d for d in dirs if d == ".pio" or not d.startswith(".")]
        for name in files:
            path = Path(folder) / name
            try:
                if name.endswith(".bin") and 100_000 < path.stat().st_size < 1_400_000 \
                        and hashlib.sha256(path.read_bytes()).hexdigest() == KNOWN[env]:
                    return path
            except OSError:
                continue
    pio = next((p for p in (shutil.which("pio"), Path.home() / ".local/bin/pio",
                            Path.home() / ".platformio/penv/bin/pio")
                if p and os.path.exists(p)), None)
    if not pio:
        raise Stop(f"No {env} firmware.bin found and PlatformIO is missing. Install it with:\n"
                   "    sudo apt install pipx && pipx install platformio")
    print(f"Building the {env} firmware...")
    if subprocess.run([str(pio), "run", "-d", str(FIRMWARE), "-e", env]).returncode:
        raise Stop("The firmware build failed. Send the output above.")
    return FIRMWARE / f".pio/build/{env}/firmware.bin"


def ensure_firmware(port, env):
    path = find_firmware(env)
    print(f"Checking that the board has the {env} firmware ({path})...")
    if same_in_flash(port, APP_ADDR, path):
        print("Already installed.")
        return
    for attempt in (1, 2, 3):
        print(f"Flashing, attempt {attempt} of 3. This can take a minute or two...")
        ok, text = esptool(port, "write_flash", APP_ADDR, path)
        if ok and same_in_flash(port, APP_ADDR, path):
            print("Flashed and verified.")
            return
    raise Stop("Flashing failed three times:\n" + text[-600:])


# ---- Checks ----------------------------------------------------------------
def describe(cap):
    """Facts about a capture, whether it passed or not."""
    raw = bytes(cap.raw)
    found = [(m.start(), m.group()) for m in FRAME.finditer(raw)]
    at = raw.find(WANT)
    drops = [cap.time_at(m.start()) for m in BROWNOUT.finditer(raw)]
    other = BROWNOUT.sub(b"", FRAME.sub(b"", raw)).replace(bytes(1), b"")
    lines = [f"frames: {len(found)} (expected {len(WANT) // 34})" if found else "frames: 0",
             f"complete correct batches: {raw.count(WANT)}",
             f"null bytes: {raw.count(0)}",
             f"brownout messages: {len(drops)}"
             + (f" (first at {drops[0]:.1f} s)" if drops else ""),
             f"other unexpected bytes: {len(other)}"]
    if at > 0:
        lines.append(f"unexpected bytes before the batch: {at}")
    gaps = [cap.time_at(b[0]) - cap.time_at(a[0])
            for a, b in zip(found, found[1:]) if a[1] == b[1]]
    if gaps:
        lines.append(f"frames repeated back to back: {len(gaps)}, "
                     f"median gap {sorted(gaps)[len(gaps) // 2] * 1000:.1f} ms")
    return lines


def one_batch(cap):
    raw = bytes(cap.raw)
    return raw.count(WANT) == 1 and raw.count(b"$") == len(WANT) // 34


def record_batch(port, name, press_again=False):
    """Prompt for BOOT and capture until the line has been quiet for a while."""
    cap = Capture(port)
    try:
        print("Waiting for the board to settle...")
        cap.read_for(4)
        if cap.first is None:
            say("PRESS BOOT ONCE NOW (press and release).")
            cap.read_for(30, until=lambda: cap.first is not None)
        if cap.first is not None:
            print("Receiving. A full batch takes about 13 seconds.")
            if press_again:
                cap.read_for(3)
                say("PRESS BOOT AGAIN NOW (press and release).")
            quiet = 16 if press_again else 5
            cap.read_for(60, until=lambda: cap.now() - cap.last > quiet)
    finally:
        cap.close()
        path = cap.save(name)
    return cap, path


def finish(test, verdict, lines, path=None, cap=None):
    OUT.mkdir(exist_ok=True)
    code = 0 if verdict == "PASS" else 1
    if cap and BROWNOUT.search(cap.raw):
        verdict += " (BROWNOUT SEEN: the board's supply dipped, check the USB cable and port)"
    commit = subprocess.run(["git", "-C", str(REPO), "rev-parse", "--short", "HEAD"],
                            text=True, capture_output=True).stdout.strip()
    text = [f"TEST {test}: {verdict}"] + [f"  {line}" for line in lines]
    if path:
        text.append(f"  capture: {path}")
    print("\n" + "=" * 60 + "\n" + "\n".join(text) + "\n" + "=" * 60)
    with (OUT / "report.txt").open("a") as f:
        f.write(f"[{datetime.now():%Y-%m-%d %H:%M:%S}, commit {commit}]\n" + "\n".join(text) + "\n\n")
    print(f"Saved to {OUT / 'report.txt'}")
    return code


# ---- The four tests --------------------------------------------------------
def test1(args):
    """One press sends one batch."""
    port = find_port(args.port)
    ensure_firmware(port, "practice")
    cap, path = record_batch(port, "test1")
    light = ask("Which light was blinking before the press? Type its label, e.g. D26 or D27:")
    return finish(1, "PASS" if one_batch(cap) else "FAIL",
                  describe(cap) + [f"blinking light: {light or 'not recorded'}"], path, cap)


def test2(args):
    """The saved copy survives power loss and is not written again."""
    port = find_port(args.port)
    ensure_firmware(port, "practice")
    OUT.mkdir(exist_ok=True)
    before = OUT / f"{datetime.now():%Y%m%d-%H%M%S}-nvs-before.bin"
    print("Reading the saved recording from flash...")
    for _ in range(3):
        ok, text = esptool(port, "read_flash", NVS_ADDR, NVS_SIZE, before)
        if ok and same_in_flash(port, NVS_ADDR, before):
            break
    else:
        raise Stop("Could not read the storage area reliably:\n" + text[-600:])
    dump = before.read_bytes()
    stored = all(RECORDING[i:i + 32] in dump for i in range(0, len(RECORDING), 32))
    if not stored:
        return finish(2, "FAIL", ["the recording is not in flash before the power cut"])

    say("UNPLUG the USB cable now. Wait until every light on the board is off.")
    while os.path.exists(port):
        time.sleep(0.2)
    for left in range(args.off_seconds, 0, -1):
        print(f"\rKeep it unplugged: {left:2d} s ", end="", flush=True)
        time.sleep(1)
    say("PLUG IT BACK IN and pass the CP2102 to the VM (VirtualBox: Devices > USB).")
    while not (glob.glob("/dev/ttyUSB*") if not args.port else os.path.exists(args.port)):
        time.sleep(0.2)
    time.sleep(2)
    port = find_port(args.port)
    cap, path = record_batch(port, "test2")
    print("Checking that the storage area did not change...")
    unchanged = same_in_flash(port, NVS_ADDR, before)
    lines = describe(cap) + [f"storage unchanged since before the power cut: {'yes' if unchanged else 'NO'}"]
    return finish(2, "PASS" if one_batch(cap) and unchanged else "FAIL", lines, path, cap)


def test3(args):
    """A second press during replay is ignored."""
    port = find_port(args.port)
    ensure_firmware(port, "practice")
    cap, path = record_batch(port, "test3", press_again=True)
    pressed = ask("Did you press BOOT the second time right after the prompt? (y/n)").startswith("y")
    verdict = "FAIL" if not one_batch(cap) else "PASS" if pressed else "NOT TESTED, run it again"
    return finish(3, verdict, describe(cap) + [f"second press confirmed: {'yes' if pressed else 'no'}"], path, cap)


def test4(args):
    """The field build stays idle."""
    port = find_port(args.port)
    ensure_firmware(port, "field")
    cap = Capture(port)
    try:
        print("Waiting for the board to settle...")
        cap.read_for(4)
        for text in ("PRESS BOOT briefly.", "PRESS BOOT briefly again.",
                     "HOLD BOOT for 2 seconds, then release.",
                     "HOLD BOOT for 5 seconds, then release."):
            say(text)
            cap.read_for(args.step_seconds)
    finally:
        cap.close()
        path = cap.save("test4")
    done = ask("Did you do all four presses? (y/n)").startswith("y")
    dark = ask("Did lights D26 and D27 both stay off? (y/n)").startswith("y")
    silent = b"$" not in cap.raw
    verdict = "FAIL" if not silent or not dark else "PASS" if done else "NOT TESTED, run it again"
    return finish(4, verdict, describe(cap) + [f"all presses done: {'yes' if done else 'no'}",
                                               f"both lights off: {'yes' if dark else 'no'}"], path, cap)


def main():
    p = argparse.ArgumentParser(description="Stage 2 Member 2 board retest")
    p.add_argument("test", type=int, choices=(1, 2, 3, 4))
    p.add_argument("--port", help="only if there is more than one /dev/ttyUSB*")
    p.add_argument("--off-seconds", type=int, default=30, help=argparse.SUPPRESS)
    p.add_argument("--step-seconds", type=float, default=8, help=argparse.SUPPRESS)
    args = p.parse_args()
    if os.geteuid() == 0 and "CARTAP_ALLOW_ROOT" not in os.environ:
        sys.exit("Run this without sudo. It asks for your password when needed.")
    try:
        return {1: test1, 2: test2, 3: test3, 4: test4}[args.test](args)
    except Stop as e:
        print(f"\nSTOPPED, no result: {e}")
        return 2
    except subprocess.CalledProcessError as e:
        print(f"\nSTOPPED, no result: {e}")
        return 2
    except KeyboardInterrupt:
        print("\nCancelled.")
        return 130


if __name__ == "__main__":
    sys.exit(main())
