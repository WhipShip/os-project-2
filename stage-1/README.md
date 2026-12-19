# Stage 1 · Team demo

**USB only. Keep the car disconnected.**

1. **Member 1** flashes the recording and passes the CP2102 to Ubuntu.
2. **Member 3** [attaches the driver](3-driver/guide.md#run-and-stop-in-this-order) and brings up `can0`.
3. **Members 2 and 4** run these in separate terminals.

```bash
candump can0
./translate can0 --toyota-example
```

Watch for `247 → 1C4 → 0B4`. Stop the translator. `candump` should keep running.

[Member guides](../README.md) · [Shared files](shared/)
