# Member 2 board retest

**USB only, car disconnected.** Run everything in the Ubuntu VM terminal. No code to copy.

Use a short USB data cable plugged straight into the laptop, with the laptop on its charger.

**Get the tests, once:**

```bash
cd ~/os-project-2 && git fetch origin && git switch Member_2_board_retest && git pull
```

**Run each test and follow the prompts:**

| Test | Command | What it checks |
|---|---|---|
| 1 | `python3 stage-2/2-storage/retest.py 1` | One press sends one batch |
| 2 | `python3 stage-2/2-storage/retest.py 2` | The saved copy survives unplugging |
| 3 | `python3 stage-2/2-storage/retest.py 3` | A second press during replay is ignored |
| 4 | `python3 stage-2/2-storage/retest.py 4` | The field build stays idle |

Each test flashes the right firmware if needed, tells you when to press BOOT, and ends with `PASS` or `FAIL`. `STOPPED` means the test could not run. Fix what it says and run the same line again.

`BROWNOUT SEEN` next to a result means the board's supply voltage dipped during that test. The result still counts, but try another USB cable or port and run it again.

**Send back** `~/cartap-retest/report.txt`. If a test fails, also send the `.raw` and `.times` files it names.
