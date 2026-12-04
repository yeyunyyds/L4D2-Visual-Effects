# FPB action-camera diagnostic
Based on 09adc8c. Diagnostic only: no change to actual FPB decisions, no new hooks.
Replace only the DLL; preserve hud.json. Enable FPB, use Strict or Loose. Normal running/looking down/jumping, self-heal cancel, complete heal, heal teammate, normal third-person toggle. Return L4D2Visual log.
- FPB_ACTION_SCHEMA: offset/type, -1 unavailable. Existing embedded baseclass walker only.
- FPB_ACTION_CODE: verified module code windows for offline analysis, not executed.
- FPB_ACTION: pre (previous matrix, live fields), studio-submit (live matrix, final FPB bone pointer difference), post (current snapshot after existing FPB frame decisions). Same renderBegins and monotonic millisecond tick.
- valid bit mask matches field order in schema. Raw integer words are not assumed to have verified storage widths. forceView/simTime are raw game timestamps, not wall-clock ticks.
- candA: action word==1 hypothesis; candB: provisional force-view timestamp > simulation time comparison, -1 if either clock is unavailable; not an authoritative camera predicate. Nested field metadata hints are logged without dereferencing proxy-backed tables; candC: only resolved when verified checked-argument getter and byteGetter predicate prove local gate condition. Even candC describes the observed branch, not all native rendering. -1 unknown. No candidate changes runtime.
- Up to 8 local studio submits per render frame per thread. Queue bounded 4096; overflow explicitly logged; existing worker drains once per second. No per-draw disk writes.
- Native action camera internals are not yet verified. Diagnostic records raw force-view/observer state and camera matrices and code bytes for further reverse engineering. Does not claim to prove 95% reliability.
