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

The mobile smoke tests check invalid input, token clearing, sample participants,
the read-only chat prompt, live statistics refresh, landscape layout and leaving the preview. Use `MEET_MOBILE_SCREENSHOT`
with `--mobile --smoke-test` to save the initial phone layout.

On Android 15 and later, open **Explore offline preview**. Check that the
header and bottom controls clear the system bars and display cutout. Tap
the center of the speaker and grid buttons, open and close **Chat**, then
tap **Leave** and verify the join page reappears.

For [16 KiB page testing](https://developer.android.com/guide/practices/page-sizes),
build the [Release APK](MOBILE.md#arm64-release-apk) for the device ABI.
Verify the signed APK with `tests/check_android_apk.py` and `zipalign`.
On a 16 KiB Android system image, confirm `adb -s "$ANDROID_SERIAL" shell getconf PAGE_SIZE`
returns `16384`. Launch the app, complete the offline flow above and check for
linker errors. Repeat on a 4 KiB phone (`4096`). A different ABI needs its own
build and alignment check.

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
python tests/run_local_integration.py --camera-only
python tests/run_local_integration.py --hardware
```

`--screen` captures its own temporary window. It checks thumbnail pixels and
size, cancellation, unavailable sources, no publication during preview, shared
frames, restart, and source-close cleanup. It does not test full-monitor capture.

`--camera-only` changes the camera resolution and restores it in a loopback room. It checks the preview and remote tracks with audio disabled.

Use `--camera-hotplug` to run the same test with a physical disconnect. Wait for the first prompt to unplug the selected camera, then reconnect it to the same port after the second prompt. The test checks that capture stays off until explicitly restarted.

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
