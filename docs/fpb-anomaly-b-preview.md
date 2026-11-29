# Anomaly B native-view preview

Independent v1.1.2 preview. No writes to camera state. Uses SHA-verified CInput CAM_IsThirdPerson(-1), verifies object table, slot and entry bytes; legacy shoulder fallback if unavailable. Raw shoulder, native third and effective third are distinct in view and distance logs. All legacy probeShoulder consumers receive effective third; geometry and latch unchanged. Native method is a game-thread call (not a direct field read). Test in offline/local game: firstperson then c_thirdpersonshoulder 1, compare Off/Strict/Loose; thirdperson, shoulder 0, wall collision, interactions, landing, FreeCamera, map transitions, shutdown. Restore console CVar. Do not install together with anomaly A preview; backup hud.json. Static/unit/compile verification is not in-game validation.

## B2 correction
The live CCSInput singleton is initialized at client+0x50d5f0 with final vtable RVA 0x5a3b7c at +0x50d5ff; slot 30 is unchanged. B1 incorrectly validated the CInput base construction table 0x575764, so the log showed nativeThird=-1 throughout. B2 keeps all view policy unchanged and logs FPB_NATIVE_VIEW on validation/result transitions, even at Info. Static verification only; test the actual native query before interpreting the fix as successful.

## Closed without fix — 2026-11-28 (PST)
Decision: maintainer explicitly abandoned anomaly B repair. Keep this branch as historical evidence only; do not merge or release B1/B2, and do not pursue B3. Main retains existing Off/Strict/Loose compatibility behavior. Anomaly A is independent and not closed by this decision.

- Reproduction: first-person camera with `c_thirdpersonshoulder 1`; Strict hides the body; Loose leaves a misplaced native body. Both B1 and B2 made no visible improvement according to the maintainer.
- B1 commit `2eb7c1f97eca84d6d8ef17864fb3f83f95dd5088`: native query unavailable; `nativeThird=-1`, falls back to shoulder. Base CInput table guard was wrong.
- B2 commit `505bf2a20a13ac5f6e66d07829038af3a43a30f8`: corrected CCSInput table guard. In-game log `L4D2Visual(20261129-053453).log`, startup 2026-11-28 21:32:02 PID 14752, line 7034. At 21:33:22, line 7095: `FPB_NATIVE_VIEW status=query-target result=-1 input=0x513323d0 tableRva=0x005a3b7c queryRva=0x07031030`. Line 7096: `third-person (sample=third-person shoulder=1 nativeThird=-1 effectiveThird=1 xy=2030 eyeZ=13)`.
- Derived client base 0x50b80000 (input minus singleton RVA 0x7b23d0); expected slot target 0x50cae0c0; observed target 0x57bb1030. Runtime target is outside the verified client image (size 0x963000). This is consistent with an external hook/replacement; ownership and behavior are not verified. Do not attribute it definitively to left4neko or any other module.
- Native query was never successfully executed in either preview; its adequacy as a fix remains untested. Neither the root cause of anomaly B nor a successful fix has been established.

No further investigation authorized. Preserve conservative guard checks and avoid bypassing third-party hooks or writing camera state.
