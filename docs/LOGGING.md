# Logging levels (v1.1.3)

The normal log is `bin/neko/plugins/L4D2Visual/L4D2Visual.log`.
The production build rotates at a 4 MiB threshold, retaining
`L4D2Visual.previous.log`. Lines include timestamps, process ID, tick and
`[INFO]` or `[DEBUG]`. Rotation is checked periodically rather than a hard
file-size cap.

## Info (default)

Startup, module initialization, configuration and feature changes, failures,
recovery and shutdown remain available. Detailed periodic status and
per-target snapshots are not formatted at Info level.

## Debug (opt-in)

Use **菜单 → 日志级别**, then **保存设置** to persist the selection.
Debug adds bounded FPB mode and gate transitions, compact model and pose
summaries (`FPB_MODEL`), camera-gap and shadow-pass observations, and
periodic diagnostics at approximately two seconds. Native-specific query and
RawInput status are included only for Native mode. Model summaries are
rate-limited to 200 ms for changed observations and two seconds otherwise.
The `parts` bitmask uses 1=head, 2=left arm, 4=right arm.

The official DLL does not enable experimental action-camera frame dumps,
shadow-policy telemetry, or the performance timing build. Some component
events remain Info-level in either mode. Render observations are not proof
of the final GPU image.

```json
{
  "logging": {
    "level": "info"
  }
}
```

Missing or unrecognized values default to Info. Switch to Debug only when
additional support evidence is needed; provide the current and previous logs
if the fault recurs.
