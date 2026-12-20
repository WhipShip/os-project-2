# 4 · Terminal translator · Moataz

From the repo root on Ubuntu, build and test without hardware.

```bash
cd stage-1/4-translator
make test
```

With `can0` up, run `./translate can0` for raw frames or `./translate can0 --toyota-example` for example RPM and speed.

[Setup and tests](integration.md) · [Team demo](../README.md) · [Learning guide](guide.md) · [Offline guide](member-4.zip)
