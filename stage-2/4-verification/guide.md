# Member 4 · Verify the round trip

**Moataz, your translator already handles the display.** Your Stage 2 responsibility is to prove the recording survived power loss and export. You can establish the expected result now. Only the last checks need the shared board. You do not need a car.

## 1 · Rebuild the expected files independently

Use Ubuntu from the repository root. `head -c` counts bytes and `head -n` counts lines. The first 30 records occupy 420 bytes. Two complete 49-record clips plus those 30 records make 128. These commands compare local files only.

```bash
s1=stage-1
s2=stage-2
work=$(mktemp -d)
{ cat "$s1/firmware/clip.bin" "$s1/firmware/clip.bin"; head -c 420 "$s1/firmware/clip.bin"; } > "$work/ref.bin"
{ cat "$s1/checks/expected.txt" "$s1/checks/expected.txt"; head -n 30 "$s1/checks/expected.txt"; } > "$work/ref.txt"
cmp "$work/ref.bin" "$s2/firmware/practice.bin" && echo 'Binary reference OK'
cmp "$work/ref.txt" "$s2/shared/practice.txt" && echo 'Serial reference OK'
wc -c "$work/ref.bin"
wc -lc "$work/ref.txt"
cut -d, -f2 "$work/ref.txt" | sort | uniq -c
```

| Evidence | Expected result on the practice clip |
|---|---|
| Binary file | 128 × 14 = 1792 bytes |
| Serial text | 128 × 34 = 4352 bytes with 128 line feeds |
| Standard IDs | 3 × `247`, 63 × `1C4`, 62 × `0B4` |
| Useful payload | 3 × 5 + 125 × 8 = 1015 bytes |
| Start and end | Begins `247 → 1C4 → 0B4`. Ends `1C4`. |
| Timing | About 12.8 seconds, then silence until another press |

Check the marker positions with `grep -n '00000247' "$work/ref.txt"`. Expect lines 1, 50 and 99. Member 2 should be able to match `practice.txt` on the physical board before the driver is ready.

## 2 · Verify the display independently

From the repo root run `make -C stage-1/translator test`. Expect 11 decoder cases and four command-line checks. The example profile should still show 1292.19 revolutions per minute and 30.08 kilometres per hour for the first pair. These are sample Corolla calculations on a Prius recording. Use raw mode for an unknown car.

Copy the [evidence template](../shared/verification.md) outside the repository. Record which firmware was flashed, whether the clip was practice or real and what the team actually observed. Never publish real vehicle data.

## 3 · Prove one complete desk export

Use USB only. The vehicle connector stays unplugged. Member 2 must have already saved the practice batch, removed power and restarted the board. Member 3 [attaches the Stage 1 driver](../../stage-1/module/README.md), brings up the network interface and builds the new translator with `make -C stage-2/translator test`. Keep the serial port free of monitors.

**Terminal A**, from the repo root, starts the reader. The command should wait quietly. Substitute the actual interface in both terminals.

```bash
./stage-1/translator/translate can0 --toyota-example
```

**Terminal B**, also from the repo root, starts the exporter. Use the same shell for both saves so the directory variable stays available.

```bash
umask 077
out=$(mktemp -d "$HOME/cartap-exports.XXXXXX")
echo "$out"
./stage-2/translator/translate can0 --save 128 "$out/a.bin"
```

Wait for READY. Press and release BOOT **once**. The translator should show 128 frames and then wait. The exporter should finish. Verify `wc -c "$out/a.bin"` is 1792 and `cmp "$out/a.bin" stage-2/firmware/practice.bin` exits successfully. Silence from `cmp` means equality only when its exit status is zero.

## 4 · Repeat after power loss

Stop the reader and let Member 3 bring the interface down and detach before disconnecting USB. Remove and reconnect USB. Do not reflash. Check the current port, attach again and restart Terminal A. In Terminal B run the second export, wait for READY and press BOOT once.

```bash
./stage-2/translator/translate can0 --save 128 "$out/b.bin"
cmp "$out/a.bin" "$out/b.bin" && echo 'Exports identical'
cmp "$out/b.bin" stage-2/firmware/practice.bin && echo 'Practice passed'
```

For the strongest persistence proof, have Member 2 disable practice seeding in a desk-only check or confirm the existing-key path by a separate indicator. Otherwise a boot could reconstruct the same bytes from firmware. Do not do this with unexported car data.

| Failure | First action |
|---|---|
| No data at all | Check selected build, BOOT release, attachment and interface name. |
| Export short or timed out | Wait for silence. Start a new file and press once after READY. |
| Full size, different bytes | Run `cmp -l "$out/a.bin" stage-2/firmware/practice.bin` and inspect the first mismatch. Check byte order, flags and padding. |
| Reset starts continuous output | Check that Stage 1 looping firmware was replaced with the one-shot build. |

## 5 · Check replacement and idle behavior

Member 2 owns the firmware. You own the evidence. Use a desk-only harness with the same storage functions, an isolated `ct_test` namespace and the controller disabled. Never corrupt real keys or disturb power on the vehicle. Use function returns or a controlled desk restart between operations. No virtual bus or laptop serial playback is needed.

In the same terminal as section 1, use the supplied recording as X. To make Y, move the first complete record to the end. These are different valid batches, so a stale replay cannot accidentally pass.

```bash
{ tail -c +15 "$s2/firmware/practice.bin"; head -c 14 "$s2/firmware/practice.bin"; } > "$work/y.bin"
wc -c "$work/y.bin"
wc -c "$s2/firmware/practice.bin"
head -c 14 "$work/y.bin" | od -An -tx1
```

Expect 1792 bytes for each file. Y starts with ID 1C4 instead of 247. Load X and Y as byte arrays in the private desk test. With X selected in A, independently reset to this starting state before each failure case. Compare the full 1792 bytes after restarting. Do not rely on a success light alone.

| Case | Expected after restart |
|---|---|
| First save X, replace with Y, then X again | Selector 1 → 2 → 1. Each selected batch matches its input. |
| Fewer than 128 frames at the deadline or failed collection | No storage write. X remains selected. |
| Short write to B, corrupted candidate or failed comparison | No selector change. Replay X. |
| Stop after verified B but before selector write | Replay X. Do not pick B merely because it looks valid. |
| Selector operation interrupted or confirmation fails | No success claim. Preserve A and B. Reload and validate. A selects X, B selects Y, unreadable state stays idle. |
| Missing selector with occupied slots, invalid selector or corrupt selected record | No replay, erase or capture. |
| Stable selector 0 after interrupted first save | Empty. No replay until a successful save. |
| Ambiguous sense input, changed selection while pressed, held BOOT at startup or unverified physical gate | No capture or new storage write. Invalid mode also suppresses replay. |
| Manual policy, already debounced | 999 ms replays, 1000 and 2999 ms do nothing, 3000 ms requests record subject to the gate. No operation before release. |
| Two replay presses separated by completion | Two separate 128-line batches. A press during playback must not queue a third. |

Record a timeout on the actual disconnected board only with the physical lock confirmed. Mark any checks that used injected return values as desk logic checks. They do not prove a physical power interruption or passive reception.

## 6 · If Member 1 returns with real data

Follow the [vehicle checklist](../shared/checklist.md). Keep the saved board untouched until two successful exports are backed up. Use new names and raw display. Compare the two files to each other, never to practice data. An unfamiliar ID or no RPM reading does not invalidate a recording. A successful export proves recovery of the stored sequence, not lossless reception of all bus activity.

## Done when

- [ ] Independent reconstruction matches both practice files.
- [ ] The powered-down board recovers the saved batch. Both clients receive the same opening frames.
- [ ] Two exports match byte for byte, including after restart.
- [ ] Two different batches, failed replacement, selector uncertainty and ambiguous input are covered in the notes.
- [ ] The notes distinguish desk practice, vehicle capture and verified signal interpretation.

**Discussion** — “We checked more than the number of frames. We compared every byte before and after a power cycle, using two independent readers of the same kernel interface.”
