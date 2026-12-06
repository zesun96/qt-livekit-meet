# Qt LiveKit Meet

English | [简体中文](README_zh.md)

A desktop video meeting client built with Qt and [livekit-client-cpp](https://github.com/zesun96/livekit-client-cpp), with audio/video, screen sharing, and meeting chat.

> SDK-enabled builds support room connections, device selection, audio/video controls, window/display sharing, shared-content presentation, and text chat. Capture starts only when explicitly enabled after joining. Offline layout testing remains available through `--preview`.

## Goals

- Join LiveKit meetings and display connection status and participants.
- Preview local video and select a microphone, speaker, and camera during the meeting.
- Control local audio and video, play remote audio, and display remote video.
- Support screen sharing, text chat, and reconnection status updates.
- Complete the Windows x64 client first; expand to other platforms after validating SDK, capture, and rendering compatibility.

## Technical approach

| Area | Planned approach |
| --- | --- |
| UI | Qt 6, Qt Quick / QML, and Qt Quick Controls |
| Application logic | C++20 with QObject properties, signals, and slots exposed to QML |
| Real-time communication | `livekit-client-cpp` for rooms, participants, tracks, and data |
| Media devices | Reuse SDK capabilities and its `media-capture` dependency where possible |
| Video display | Bridge SDK frames into Qt rendering; establish correct display before optimizing texture uploads |
| Build | CMake, Visual Studio 2022, and MSVC x64 |
| Server | A local or deployed LiveKit Server |

Qt handles presentation and interaction, while the LiveKit SDK handles real-time media. Capture, audio processing, and playback should reuse the SDK implementation to avoid competing media pipelines opening the same device.

## Planned features

- [x] Application skeleton: join form, offline meeting layout, local participant model, and preview/exit flow.
- [x] Join page: server URL and participant token; room, identity, and display name come from the server/token.
- [x] Room lifecycle: asynchronous join/leave, local/remote participants, cancellation, and failed-join retry.
- [x] Device setup: in-meeting device selection and camera preview; microphone and camera initially off.
- [x] Meeting page: participant list, multiparty video layout, speaking indicators, and controls.
- [x] Audio and video: local track publication, remote camera subscriptions, and remote audio playback.
- [x] Meeting controls: mute, camera toggle, device switching, speaker toggle, and leave.
- [x] Screen sharing: source selection, start/stop, shared content display, and source-close cleanup.
- [x] Text chat: send/receive, unread counts, permission checks, and bounded in-memory history.
- [x] Status feedback: connecting, connected, reconnecting, leaving, disconnected, and errors. Network recovery has not been fault-injection tested.
- [ ] Deployment and validation: runtime packaging, interoperability, repeated join/leave cycles, and resource cleanup.

## Proposed structure

The skeleton follows this structure. Media adapters, resources, and extra CMake helpers will be added as needed:

```text
qt-livekit-meet/
├── CMakeLists.txt
├── CMakePresets.json
├── README.md                # English documentation
├── README_zh.md             # Chinese documentation
├── src/
│   ├── main.cpp
│   ├── app/                 # Application startup and configuration
│   ├── meeting/             # Room sessions, SDK event bridge, and meeting controls
│   ├── models/              # Participants, tracks, devices, and chat models
│   └── media/               # Video frame bridge and rendering adapters
├── qml/
│   ├── Main.qml
│   ├── pages/               # Join, preview, and meeting pages
│   └── components/          # Video tiles, controls, and reusable components
├── resources/               # Icons and other UI assets
├── tests/                   # Business logic and integration checks
└── cmake/                   # Dependency and deployment configuration
```

### Module responsibilities

- `MeetingController`: expose join, leave, device controls, and meeting state to QML.
- `LiveKitSession`: own the SDK room and related resources, connections, callbacks, and track lifecycles.
- Data models: represent participants, devices, and messages with Qt models such as `QAbstractListModel`.
- Video adapter: receive frames through bounded buffers for Qt rendering, preventing latency from an accumulating backlog.

SDK callbacks must not be assumed to run on the Qt main thread. Dispatch UI and model updates to the owning thread using queued signals or `QMetaObject::invokeMethod`. Asynchronous frame consumers must keep frame data valid until consumption completes. Leaving a meeting must detach callbacks, stop media consumers, and release resources so destroyed UI objects cannot receive later events.

## Development environment and SDK integration

The initial build targets Windows x64 with Visual Studio 2022, Qt 6.8.3 MSVC x64, and CMake 3.24 or newer.

SDK repository: [zesun96/livekit-client-cpp](https://github.com/zesun96/livekit-client-cpp).

The current development workspace uses this layout:

```text
E:/workspace/cpp/lk-sdk/
├── qt-livekit-meet/
├── livekit-client-cpp/
├── media-capture/
└── others/
    ├── lk_2.18.2_windows_amd64/lk.exe
    └── livekit-server/bin/livekit-server.exe
```

The SDK supports two CMake integration methods:

1. Source integration: add `../livekit-client-cpp` with `add_subdirectory` and link `livekitclient`.
2. Installed package: use `find_package(LiveKitClient CONFIG REQUIRED)` and link `LiveKitClient::livekitclient`.

Source integration can simplify initial joint debugging. Configure SDK example and test options to avoid building unrelated targets by default. Qt, the application, the SDK, and its dependencies must use compatible architectures, toolsets, configurations, and MSVC runtimes. The SDK exposes `LKC_MSVC_RUNTIME` and defaults to the dynamic runtime.

Refer to the SDK documentation for dependencies and build parameters:

- [SDK build instructions](https://github.com/zesun96/livekit-client-cpp/blob/HEAD/docs/BUILDING.md)
- [Windows SDK packaging and deployment](https://github.com/zesun96/livekit-client-cpp/blob/HEAD/docs/WINDOWS_SDK_PACKAGING.md)
- [Standalone consumer CMake example](https://github.com/zesun96/livekit-client-cpp/blob/HEAD/test/consumer/CMakeLists.txt)
- [Audio, video, and room examples](https://github.com/zesun96/livekit-client-cpp/blob/HEAD/examples/README.md)
- [Media devices, playback, and audio processing design](https://github.com/zesun96/livekit-client-cpp/blob/HEAD/docs/design/media-device-design.md)

### Build the application

The Windows preset targets Qt 6.8.3 at `E:/Qt/6.8.3/msvc2022_64` and Visual Studio 2022 x64. From the project directory:

```powershell
cmake --preset windows-msvc
cmake --build --preset windows-release --parallel

$env:Path = "E:\Qt\6.8.3\msvc2022_64\bin;$env:Path"
& .\out\build\windows-msvc\Release\qt_livekit_meet.exe
```

Override the Qt location when needed:

```powershell
cmake --preset windows-msvc -DCMAKE_PREFIX_PATH=E:/your/Qt/msvc2022_64
```

The join page has only **Server URL** and **Participant token**. The server/token supplies the room, identity, and display name; the client does not override the name. An empty display name falls back to the participant identity. HTTP(S) and WS(S) base URLs are normalized to the SDK's HTTP(S) `/rtc` endpoint. Tokens are not saved or logged and the token field is cleared before joining.

Microphone and camera start **off**. The bottom toolbar provides microphone, camera, screen sharing, chat, and leave controls. Use the arrow beside the microphone to choose input/output devices or toggle meeting audio, and the arrow beside the camera to choose a camera. Click the main microphone or camera button to toggle capture. Turning a capture device off stops it and unpublishes the track. The speaker toggle controls remote audio subscription/playback. Token publication permissions determine which capture controls are available. Device and publication errors appear on the meeting page.

**Share screen** opens a picker with separate **Screens** and **Windows** tabs and local snapshot thumbnails. Only visible sources are sampled, sequentially, into aspect-fit images up to 320×180; scrolling cancels obsolete requests. **Refresh** reloads sources and thumbnails. Unavailable or minimized windows show a fallback. Closing the picker cancels capture and clears its pixels. Previews use `media-capture` locally and never publish a LiveKit track; continuous capture and publication start after selecting a source and choosing **Share**. **Stop sharing**, leaving, or closing the source ends sharing and unpublishes it. Shared content occupies the main stage while camera tiles remain below. A presenter selector appears when multiple people share. Sharing currently sends video without system audio, requests 10 fps at 2.5 Mbps, and supports source dimensions up to 4096 pixels per side. Stop sharing before selecting a different source.

**Chat** opens the message panel; its button shows unread messages while closed. Enter sends and Shift+Enter inserts a newline. A failed send keeps the draft. Chat requires `canPublishData`; read-only participants can still receive messages. The client retains the latest 500 messages in memory, limits each message to 8 KiB of UTF-8 text, and clears history when leaving or the room fails. It has no history service or delivery/read receipts. Messages and names render as plain text.

Outgoing chat uses standard `lk.chat` text streams, compatible with JavaScript SDK text-stream handlers. Incoming `lk.chat` text streams and legacy structured `ChatMessage` packets are supported; legacy edits/deletions update existing rows. Message IDs are scoped to the sender identity. Editing, attachments, and file sending are not exposed in this UI.

To test the offline meeting layout, launch the application separately with:

```powershell
& .\out\build\windows-msvc\Release\qt_livekit_meet.exe --preview
```

`--preview` uses a built-in sample room and local participant without connecting to a server or opening media devices. **Exit preview** returns to the join page. There is no preview entry on the normal join page.

The UI requires Qt Quick and Quick Controls; a directory containing only Qt Core is insufficient. The full Release build passed locally with Qt 6.8.3 and MSVC 2022. Run the controller and offscreen UI tests with:

```powershell
ctest --test-dir out/build/windows-msvc -C Release --output-on-failure
```

All three tests passed in Release with SDK support off and on: controller/models and frame conversion, the two-field join form, and `--preview` startup/exit. The preview smoke test supplies camera/shared-screen frames and chat fixtures, verifies both video items, and checks for QML warnings. These tests do not open physical devices or capture the desktop.

### Test the controller without Qt Quick

The controller and participant model can be built and tested using Qt Core alone:

```powershell
cmake -S . -B out/build/core-tests -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_PREFIX_PATH=E:/Qt/6.8.3/msvc2022_64 -DMEET_BUILD_UI=OFF
cmake --build out/build/core-tests --config Release --parallel
ctest --test-dir out/build/core-tests -C Release --output-on-failure
```

The controller test covers blank names, model roles, repeated preview/leave cycles, invalid endpoints, missing tokens, SDK-disabled errors, participant arrival/departure, duplicate identities, name updates, and speaking state. No server or physical devices are used by this test.

### Optional SDK linkage

`MEET_WITH_LIVEKIT` defaults to `OFF` for independent UI development. Use an installed SDK 0.7 or newer with the matching MSVC dynamic runtime:

```powershell
cmake --preset windows-livekit -DLiveKitClient_DIR=E:/path/to/sdk/lib/cmake/LiveKitClient
cmake --build --preset windows-livekit-release --parallel
$env:Path = "E:\Qt\6.8.3\msvc2022_64\bin;$env:Path"
& .\out\build\windows-livekit\Release\qt_livekit_meet.exe
```

The local 0.7.0 shared SDK at `../livekit-client-cpp/out/releases/0.7.0-b89ae1c/_staging/livekit-client-cpp-0.7.0-windows-x64-v143-md-dll` was used successfully. The build copies SDK runtime DLLs beside the application. Qt DLLs remain in the Qt installation during development so Qt can locate its plugins. Alternatively, set `MEET_LIVEKIT_SOURCE_DIR` for source integration and supply the SDK's toolchain/dependency options; source integration has not been validated here.

Camera and screen preview/publication each use a single `media-capture` pipeline feeding an SDK video source and Qt. The default `MEET_MEDIA_CAPTURE_SOURCE_DIR=../media-capture` reuses workspace CameraCapture, miniaudio, and ScreenCaptureLite sources with the application's dynamic MSVC runtime. Source SDK builds must enable both `media_capture::camera` and `media_capture::screen`.

On Windows, source `media-capture` is required: `cmake/ScreenCaptureDesktopSettings.cmake` compiles a build-directory copy of the GDI backend with its legacy persistent window-animation setting write removed. The dependency checkout is unchanged. Native Unicode captions replace the backend's lowercased ANSI/empty own-process titles in the picker. Available sources are checked every 500 ms so closing a window ends sharing instead of waiting indefinitely for it to return. Prebuilt Windows capture packages are rejected because this adapter cannot inspect them. On other platforms an installed package may be selected by clearing `MEET_MEDIA_CAPTURE_SOURCE_DIR` and setting `media-capture_DIR`.

Room and device operations run on a worker thread. Participant snapshots update Qt models every 100 ms. Remote video uses pull streams with capacity one; the frame store retains only the latest frame per active track, and Qt polls it every 33 ms. I420/BGRA conversion validates dimensions and plane bounds. Initial camera capture requests 640×360 at 15 fps; drivers may negotiate another size. Rendering currently uses CPU conversion and `QQuickPaintedItem`.

Leaving invalidates queued work, stops capture and frame consumers, disconnects the room, then releases tracks and sources before destroying it. Cancellation skips work that has not started; an in-progress SDK `Connect` finishes before teardown. Closing the application waits for that call and cleanup.

### Local room integration test

Build the opt-in test, then reuse the workspace server and CLI:

```powershell
cmake --preset windows-livekit -DMEET_BUILD_INTEGRATION_TESTS=ON
cmake --build --preset windows-livekit-release --parallel
python tests/run_local_integration.py
```

The runner starts an isolated loopback server on temporary ports, generates short-lived tokens with a random test-only secret, and always stops its server. Default tests do not change host networking, open physical devices, or capture the desktop. Room tests cover connection lifecycle and cleanup. Media tests verify synthetic camera/screen frames, simultaneous tracks, and unpublish/republish cleanup. Chat tests cover bidirectional UTF-8, unread counts, a read-only token, SDK text-stream interoperability, legacy edits/deletions, topic filtering, and history cleanup. All passed locally.

Without `MEET_TEST_URL`, `MEET_TEST_TOKEN_A`, and `MEET_TEST_TOKEN_B`, integration cases explicitly skip. Manually supplied tokens must use distinct identities in the same room and display names `Token A` and `Token B`, matching the runner's fixtures. Metadata-update permission is not required.

The runner also creates `MEET_TEST_TOKEN_C` with publishing/data publishing disabled for the read-only chat assertions. Manual runs may omit it, skipping that portion.

### Controlled window-sharing test

After notifying the user that a dedicated test window will appear, run:

```powershell
python tests/run_local_integration.py --screen
```

This opt-in test captures only its own generated window and publishes to the temporary loopback room. It verifies local thumbnail pixels and size, cancellation and unavailable-source handling, absence of publication during preview, source selection, local/remote shared pixels, stop/restart, and cleanup when the source closes. The standalone CTest case requires `MEET_TEST_SCREEN_CAPTURE=1` plus the connection variables. The Windows test passed outside the sandbox; a read-only check confirmed window-animation settings were unchanged by the adapted backend. Whole-monitor sharing is implemented but has not been exercised by this test.

### Physical media test

Run this opt-in test **outside the sandbox**, after notifying the user that capture devices will open:

```powershell
python tests/run_local_integration.py --hardware
```

It selects the independent USB microphone and USB speaker specified in the workspace instructions; optional `--input-device`, `--output-device`, and `--camera-device` arguments override IDs. It verifies microphone enable/disable and switching, camera local/remote frames and stop, leaving during capture, and playback of synthetic digital silence through the real output. No audible noise or acoustic quality measurement is performed. Camera checks skip when no camera is connected. The standalone CTest case also requires `MEET_TEST_HARDWARE=1` and the connection variables above.

This machine passed all physical checks, including camera, in about 3 seconds. AEC/NS/AGC quality, acoustic echo, long meetings, and network fault recovery remain unverified.

### Deployment

After a successful Release application build, generate a Qt deployment directory:

```powershell
cmake --install out/build/windows-livekit --config Release --prefix "$PWD/out/package-livekit"
```

Use an absolute installation prefix; Qt 6.8's deployment script rejects relative prefixes. Installation includes SDK DLLs and Qt's QML deployment support. The generated package passed its join/preview/exit smoke test using the Windows platform and software renderer, with Qt/SDK removed from `PATH` and QML/plugin environment overrides cleared. Clean-machine validation, MSVC runtime availability, and hardware rendering remain unverified.

## Local integration

Reuse the existing LiveKit Server and CLI in the development workspace. Start the local development server in PowerShell:

```powershell
& "E:/workspace/cpp/lk-sdk/others/livekit-server/bin/livekit-server.exe" --dev --bind 127.0.0.1
```

This command is intended for same-machine development. Testing across machines requires separate server binding, media networking, and firewall configuration.

The current C++ SDK examples use an RTC endpoint containing `/rtc`, such as `http://127.0.0.1:7880/rtc`. Follow the SDK endpoint convention described in its [examples](https://github.com/zesun96/livekit-client-cpp/blob/HEAD/examples/README.md).

Joining requires a server-issued participant token containing identity, room grants, and permissions, with an optional display name. Test clients in the same meeting must have tokens for the same room and different participant identities. Initially, short-lived tokens can be entered manually; a backend should issue tokens for later application integration.

Do not embed API secrets in the desktop client or commit real credentials, tokens, or logs containing credentials.

## Milestones and acceptance

1. **Application skeleton:** create a Qt Quick application, link the SDK, and display a basic window.
2. **Room connection:** implement credential entry, join/leave, participant models, and connection status; two clients can see each other in the participant list.
3. **Audio and video:** implement device selection, local preview, publication, subscription, and remote playback; verify two-way media and consistent mute/camera states.
4. **Meeting experience:** add video layouts, screen sharing, and chat; verify UI cleanup when participants leave or tracks are unsubscribed.
5. **Stability and delivery:** validate repeated join/leave cycles, reconnection, device error reporting, and the Windows deployment package.

Prioritize interoperability with the workspace SDK examples or JavaScript client. Tests accessing physical microphones or speakers must run outside the sandbox. Speaker-to-microphone acoustic tests should use the USB speaker and independent USB microphone specified in the workspace `AGENTS.md`. Network fault injection requires explicit authorization.

Update feature status, verified build instructions, and validation results in both README.md and README_zh.md after each milestone.
