# 1 · ESP32 replay

[Guide](guide.md) · [Board checks](verification.md) · [Offline ZIP](member-1.zip) · [Team demo](../README.md)

From the repo root run `pio run -d stage-1/firmware`. Keep the full clone. Both stages use [one encoder](../../lib/replay/src/) and this build embeds [clip.bin](clip.bin).

**USB only.** Skip flashing if the verified clip is running. Compare a cycle with [expected.txt](../checks/expected.txt). Run `make -C stage-1 format-test` on Ubuntu to check the encoder offline. Close serial monitors before attaching the driver.
