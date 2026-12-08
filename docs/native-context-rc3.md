# RC3 native context experimental candidate

Baseline: core-native-slim RC2 c8af87b. Target client SHA-256 4d01ed9fb856d57ce549b8587c386f361083ee581b001295fac0eff4c835d52d. Historical semantic research consulted a potentially unauthorized L4D2 source mirror; the direct reference is withheld to avoid further distribution. No proprietary game DLLs included.

- SetupCurrentView RVA 1ccf70; CurrentViewID global 6df6cc, access flag 7a5298, eye/angles/forward/right/up starting 7a52a0, getter and writer fingerprints verified on disk. Runtime confirms relocated code. Read only within original View_Render scope; qualify against matrix pose on 24 distinct frames, periodically compare, revoke until epoch changes on mismatch. Existing geometry filters and matrix fallback retained.
- GetPlayerRenderMode RVA 640a0: first=1, third=2. Observe local non-observer subset using existing validated input/player results; no new native virtual calls.
- FPB gate: keep live original byte verification and restoration; cache module-pair PE/SHA check. Source visibility is not equivalent to the tested binary branch, so replacement is deferred.
- Tank IsRendered RVA 252750: frame marker entity+1bac per slot; ordinary and batched paths write same field. Compare at post-render, keep both anchor observers until interpolation/render-origin equivalence and coverage demonstrated.
- Entity listener OnAddEntity bb8f0, OnRemoveEntity bba10, AddListenerEntity bafc0; safe native unregistration not yet verified. No listener registration. Identity-keyed cached class discovery (entity, serial, networkable, schema generation, <1s); live values and bounded discovery unchanged.
- Reuse camera pose from immutable validated published snapshot; no changes to external camera ABI. FreeCamera movementSpeed persistence; Visual-specific navigation removes obsolete routes without changing shared Dango menu policy. Preserve D3D state transaction.
- No added permanent hook, no global render setting changes. Existing fallback and shutdown paths retained.

Real game tests: confirm RC3 version and Native context profiles log; enable FPB, run/jump/crouch/look up/down, third-person switch, mod models, map change; enable Tank/rock prediction and test ordinary/fast path, shadows, water and mirrors where available; FreeCamera movement/menu/external ABI; compare RC2 frame timing with same workload. Send debug log and note any visible regressions. Native profile or comparison failure means fallback, not successful native migration. CI does not establish runtime correctness.
