# Runtime / FPB performance follow-up

Base: `48444e7`, branch `refactor/runtime-fpb-input-compat`.

- FPB: live player flags/origin are sampled on the first eligible Studio draw per real render frame (per render thread, epoch, handle and generation); velocity and diagnostic model-eye calculations are Debug-only. Current-pass camera and current pose remain draw-local. Schema offsets are invalidated when the entity class cache is reset.
- FPB: discover only requested bone branches, reuse head/neck discovery for the dynamic rig, cache canonical model identity and skip no-effect paths. Returning-head-only work does not need dynamic rig/arm branches.
- Deformation: use the shared renderable-to-base lookup and immutable target map before entering the large pose-buffer helper. Final serial, model, epoch and pose checks remain in the modifier.
- Tank: retain original inventory data source and LOS cadence. Rebuild the small target set only on inventory replacement and skip camera/trace work with no target. Reuse empty output; preserve fail-closed visibility.
- Module host: optional prepare/frame/tick/overlay demand gates; Tank and aim normal-work gates; FreeCamera retains map and input lifecycle, but repeated idle polls avoid the motion lock. Disabled overlays still track Escape edges.
- No new settings, threads, polling loops, hook installation, or sampling-rate reductions. No forced suppression of unverified render passes.

The preview is not a release. Automated build/tests and normal in-game use are separate checks; actual FPS gain remains unmeasured.
