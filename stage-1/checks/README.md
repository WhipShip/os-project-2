# Stage 1 · Offline checks

From the repository root on Ubuntu, install `build-essential linux-libc-dev` and run `make -C stage-1 test`. Replace `test` with one target to isolate a failure.

| Target | Expected result |
|---|---|
| `format-test` | [49 recorded frames](../firmware/clip.bin) yield [1666 serial bytes](expected.txt) with LF endings. |
| `parser-test` | [The module parser](../module/wire.c) passes boundary and recovery cases, then matches all 49 records and 389 data bytes. |
| `translator-test` | 11 decoder cases and 4 argument checks pass. [Decoder output](../translator/checks/decoder-expected.txt) is a separate fixture. |

[Prius recording](https://github.com/Tombasium/OBD2-Prius3-Python/blob/master/candump-2019-10-04_125707%20-%20Copy.log) · [Recording format](../../docs/build-guide.md#recording-format) · [Hardware test](../module/verification.md)
