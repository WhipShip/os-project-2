set -euo pipefail
# Only inject test messages into the kernel's virtual CAN driver.
if ! ip -o link show type vcan | grep -qE '^[0-9]+: vcan0: <[^>]*UP'; then
    echo "Optional virtual test requires vcan0. Use make test for the offline team checks." >&2
    exit 1
fi
tmp=$(mktemp -d)
reader= dump= raw=
cleanup() {
    for pid in "$reader" "$dump" "$raw"; do
        if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; fi
    done
    rm -f "$tmp"/{dump,raw,decoded}
    rmdir "$tmp"
}
trap cleanup EXIT
timeout 6 candump -L -n 4 vcan0 > "$tmp/dump" &
dump=$!
./translate vcan0 --toyota-example > "$tmp/decoded" &
reader=$!
./translate vcan0 > "$tmp/raw" &
raw=$!
sleep 0.3
for frame in 247#0C17320000 1C4#0676000000000049 0B4#00000000A90BC030; do
    cansend vcan0 "$frame"
done
for i in {1..50}; do
    if [[ $(wc -l < "$tmp/decoded") -ge 3 && $(wc -l < "$tmp/raw") -ge 3 ]]; then break; fi
    sleep 0.04
done
head -3 checks/expected.txt | diff -u - "$tmp/decoded"
sed -n '1,3{s/ |.*//;p;}' checks/expected.txt | diff -u - "$tmp/raw"
cat "$tmp/decoded"
kill "$reader" "$raw"
wait "$reader" || true
wait "$raw" || true
reader= raw=
cansend vcan0 123#ABCD
wait "$dump"
dump=
cat "$tmp/dump"
awk '{print $3}' "$tmp/dump" | diff -u - <(printf '%s\n' 247#0C17320000 1C4#0676000000000049 0B4#00000000A90BC030 123#ABCD)
echo "PASS: raw and decoded readers agree, candump received a fourth frame after both stopped"
