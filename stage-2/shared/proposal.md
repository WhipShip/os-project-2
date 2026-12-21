# Stage 2 · Decisions from Member 1’s proposal

[Original proposal at c3a7802](https://github.com/WhipShip/os-project-2/blob/c3a7802cf321d8915bdcaa95913b08287e91ce96/stage-2/shared/proposal.md) · [Current contract](contract.md) · [Verification record](verification.md)

This is the revised project plan. Member 2’s firmware is present. Capture, export, hardware gating and end-to-end verification remain open. The [Stage 1 evidence](../../stage-1/firmware/verification.md) covers USB replay only.

| Proposal | Decision | Owner and evidence |
|---|---|---|
| P1 · Runtime mode | One field build. Use a verified supply input if available. Otherwise explicitly select a verified separate mode switch or manual BOOT gestures. Invalid inputs stay idle. Keep separate desk practice. | 1 documents electrical evidence. 2 implements input and button handling. |
| P2 · Replacement | Store two batches and a one-byte selector. Verify the inactive batch before changing the selector. Handle uncertain commit results explicitly. | 2 implements. 4 tests with two distinguishable batches. |
| P3 · Controller | Keep `collect(Batch&)` and `driver/twai.h` for this deadline. Use only `TWAI_MODE_LISTEN_ONLY`. The legacy API is deprecated on the reported toolchain. Do not mix driver families. | 1 builds on the same toolchain and checks timeout and cleanup. |
| P4 · Physical lock | Require the actual SN65HVD230 driver disabled independently of software, including startup and reset. Mode detection cannot establish electrical safety. | 1 records physical evidence against the [checklist](checklist.md). No vehicle use while unverified. |

## How to check the 17 requirements

| Requirements | Acceptance evidence |
|---|---|
| 1–4 | Parked, authorized vehicle only after the physical and firmware checks. |
| 5–7 | One request yields exactly 128 valid records or fails by the 30-second collection deadline. |
| 8–12 | Power-cycle recovery, second recording, failed capture, failed save and interrupted selector checks. |
| 13–15 | Two separate presses each replay exactly 128 lines once, with the controller off. |
| 16–17 | Verified selection or explicit manual policy. Unknown or conflicting state has no side effects. |

The original guarantee about every failure leaving the old slot selected needs one qualification. A power loss after the selector write starts can leave the new **verified** slot selected even if readback never ran. Preserve both slots and resolve the stored selector on restart. Do not claim a successful save on an uncertain return.
