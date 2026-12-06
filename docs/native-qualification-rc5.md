# RC5 — targeted native qualification

Baseline: RC4 e5d2b9d. Verified against client SHA-256 4d01ed9fb856d57ce549b8587c386f361083ee581b001295fac0eff4c835d52d. No game binaries included.

## Verified correction
- C_TerrorPlayer primary/renderable tables 5b649c/5b63e4, COL 69fb98/69fc18. C_Tank 60cd9c/60cce4, COL 6a9984/6a9a08. Shared DrawModel 258630, GetRenderOrigin 258c50, base getter 194c0 and team getter 25cc30. Check paired object layout and live method slots; accept both in observer index and read-only native frame sampling.
- GetRenderOrigin 258c50 may forward through survivor rescue; 223760 may forward via handle at renderable+18b8. Require team 3 and invalid handle before reading cache at entity+1844. Verify native branch bytes. Cache freshness still depends on original same-frame anchor comparisons; keep Engine/Studio and network fallback. Keep 24-frame per-handle qualification unchanged.
- Accumulate independent mode rejection reasons and existing Input probe reason; joint input/player result histogram; special action skips. Tank stage rejection counters and native type counts. All fixed labels; no log per frame. Existing report at shutdown and Debug status.
- Do not introduce direct GetPlayerRenderMode invocation: its verified entry dispatches Input and player virtuals, and runtime evidence has not established safe authority for all targets. Do not promote untrusted raw zeros to first person. Existing Native fallback remains unchanged. No new permanent hooks, no additional gameplay data access beyond validating existing paths, no global render settings, no new features. No VAC safety guarantee; test offline/non-VAC only.
- RC4 target inventory, FPB byte gate, FreeCamera and ABI unchanged.

## Acceptance
Local game with Native mode: exercise ordinary and third-person views and action transitions; check modeReject, inputReason, evidence. Tank: observe actual Tank with HUD enabled and moving, compare anchor counters, verify Engine demand behavior and no conflicts. Test rock, menu and map exit. A zero native count is not success; use recorded rejection stage. No performance or gameplay equivalence claims before real testing.
