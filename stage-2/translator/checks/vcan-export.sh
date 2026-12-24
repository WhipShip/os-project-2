set -euo pipefail
# Only inject test messages into the kernel's virtual CAN driver.
if ! ip -o link show type vcan | grep -qE '^[0-9]+: vcan0: <[^>]*UP'; then
    echo "Start virtual vcan0 first (see README.md)." >&2
    exit 1
fi

tmp=$(mktemp -d)
output="$tmp/export.bin"
log="$tmp/save.log"

cleanup() {
    if [[ -n "${pid:-}" ]]; then
        kill "$pid" 2>/dev/null || true
        wait "$pid" 2>/dev/null || true
    fi
    rm -rf "$tmp"
}
trap cleanup EXIT

timeout 35 ./translate vcan0 --save 128 "$output" 2>"$log" &
pid=$!

for i in {1..100}; do
    if grep -q "READY:" "$log"; then
        break
    fi
    sleep 0.05
done

grep -q "READY:" "$log"

for i in {1..128}; do
    cansend vcan0 247#0C17320000
done

wait "$pid"
pid=

python3 -c '
from pathlib import Path
data = Path("'"$output"'").read_bytes()
expected = bytes.fromhex("46 00 00 02 47 05 0C 17 32 00 00 00 00 00")
assert len(data) == 1792, f"Wrong size: {len(data)}"
assert all(data[i:i+14] == expected for i in range(0, 1792, 14))
print("PASS: 128 real SocketCAN frames exported and verified")
'

