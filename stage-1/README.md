# Stage 1 · Team demo

**USB only. Keep the car disconnected.** [Hardware checklist](3-driver/verification.md#hardware-sign-off)

**Status:** Member 1's board is flashed and [verified over USB](1-firmware/verification.md). The full pipeline below has not yet been run on hardware.

1. **Member 1** passes the already flashed CP2102 to Ubuntu and closes all serial monitors. Replay starts automatically.
2. **Member 3** [attaches the driver](3-driver/README.md) and brings up `can0`.
3. **Member 2** runs `candump can0`.
4. **Moataz** opens a second terminal at the repo root.

```bash
cd stage-1/4-translator
make test
./translate can0 --toyota-example
```

Watch for `247 → 1C4 → 0B4`. Stop the translator. `candump` should keep running.

[Member guides](../README.md) · [Shared files](shared/)
