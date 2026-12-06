# Testing

[Project](../README.md) | [简体中文](zh/TESTING.md)

## Core, UI, and command-line tests

```powershell
ctest --test-dir out/build/windows-livekit -C Release -LE integration --output-on-failure
```

For SDK-disabled builds, use `out/build/windows-msvc` instead. These tests cover
models, RTP counter deltas and frame conversion, join/preview flows, device,
sharing and statistics dialogs,
About, command-line versions, and QML warnings. They do not open hardware or
capture the desktop.

For visual checks, `MEET_TEST_SCREENSHOT` saves the preview layout and picker
states during `--preview --smoke-test`, including room and participant statistics.
`MEET_TEST_ABOUT_SCREENSHOT` saves About.
Use the Windows platform with `QT_QUICK_BACKEND=software` for screenshots;
offscreen runs may have different font availability. For README screenshots,
set `MEET_TEST_DOCUMENTATION=1` for sample meeting names/messages and
`MEET_TEST_JOIN_SCREENSHOT` for the empty join form. Capture before entering credentials.

## Local server integration

```powershell
cmake --preset windows-livekit -DMEET_BUILD_INTEGRATION_TESTS=ON
cmake --build --preset windows-livekit-release --parallel
python tests/run_local_integration.py
```

The runner starts a loopback server on temporary ports, creates short-lived
tokens with a random test secret, and stops its server on exit. By default it
uses the workspace binaries under `../others/`; `--server` and `--cli` override
their paths.

Default cases cover room lifecycle, synthetic video publication/subscription,
track cleanup, received RTC codec/resolution/bitrate and room bandwidth,
chat interoperability, and read-only permissions. They do not
open physical devices or capture the desktop.

For manual CTest execution, set `MEET_TEST_URL`, `MEET_TEST_TOKEN_A`, and
`MEET_TEST_TOKEN_B`. Tokens must use distinct identities in the same room, with
display names `Token A` and `Token B`. The optional `MEET_TEST_TOKEN_C` disables
publication and data publication for read-only chat assertions. Integration
tests skip when required variables are absent.

## Desktop and hardware tests

These are opt-in. Notify anyone using the machine before opening devices or a
test window. When running through Codex on Windows, physical microphone/speaker
tests must run outside the sandbox, which may enumerate devices but fail to open them.

```powershell
python tests/run_local_integration.py --screen
python tests/run_local_integration.py --hardware
```

`--screen` captures its own temporary window. It checks thumbnail pixels and
size, cancellation, unavailable sources, no publication during preview, shared
frames, restart, and source-close cleanup. It does not test full-monitor capture.

`--hardware` checks microphone toggling/switching, camera local/remote frames,
capture cleanup, and playback of digital silence. Camera checks skip if no
camera is present. `--input-device`, `--output-device`, and `--camera-device`
select devices. This is not an acoustic quality test.

Standalone cases also require `MEET_TEST_SCREEN_CAPTURE=1` or
`MEET_TEST_HARDWARE=1`, respectively, plus the connection variables above.

## Validation limits

The automated suites do not establish acoustic AEC/NS/AGC quality, long-session
stability, network fault recovery, hardware-renderer compatibility, or clean-machine
deployment. Network fault injection is not part of the runner.
