# Qt LiveKit Meet

English | [简体中文](README_zh.md)

A desktop video meeting client built with Qt and [livekit-client-cpp](https://github.com/zesun96/livekit-client-cpp), planned to support pre-join preview, multiparty audio and video, screen sharing, and meeting chat.

> Room connection is implemented: SDK-enabled builds support asynchronous join/leave, live participant lists, display names, speaking indicators, and connection status. Offline layout testing is available through `--preview`. Media capture, playback, chat, and screen sharing are not implemented; automatic media subscription is disabled for this milestone.

## Goals

- Join LiveKit meetings and display connection status and participants.
- Preview the camera and select a microphone, speaker, and camera before joining.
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
- [ ] Pre-join preview: local video, device selection, and initial microphone and camera states.
- [ ] Meeting page: participant list, multiparty video layout, speaking indicators, and controls.
- [ ] Audio and video: local track publication, remote subscriptions, and remote audio playback.
- [ ] Meeting controls: mute, camera toggle, device switching, and leave.
- [ ] Screen sharing: source selection, start and stop controls, and shared content display.
- [ ] Text chat: send and receive room messages.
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

The join page has only **Server URL** and **Participant token**. The server/token supplies the room, identity, and display name; the client does not override the name. An empty display name falls back to the participant identity. HTTP(S) and WS(S) base URLs are normalized to the SDK's HTTP(S) `/rtc` endpoint. Tokens are not saved or logged and the token field is cleared before joining. Media buttons are disabled.

To test the offline meeting layout, launch the application separately with:

```powershell
& .\out\build\windows-msvc\Release\qt_livekit_meet.exe --preview
```

`--preview` uses a built-in sample room and local participant without connecting to a server or opening media devices. **Exit preview** returns to the join page. There is no preview entry on the normal join page.

The UI requires Qt Quick and Quick Controls; a directory containing only Qt Core is insufficient. The full Release build passed locally with Qt 6.8.3 and MSVC 2022. Run the controller and offscreen UI tests with:

```powershell
ctest --test-dir out/build/windows-msvc -C Release --output-on-failure
```

All three tests passed in Release with SDK support off and on: controller/model behavior, the two-field join form with token clearing on invalid input, and `--preview` startup/exit. UI tests check for QML warnings; physical media is not exercised.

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

Room operations run on a worker thread. Owned participant snapshots update Qt models at 100 ms intervals. Leaving invalidates queued notifications, unregisters callbacks, disconnects, and destroys the room on that worker. Cancellation is queued behind an in-progress SDK `Connect`; it does not interrupt the SDK call. Closing the application waits for that call and room cleanup.

### Local room integration test

Build the opt-in test, then reuse the workspace server and CLI:

```powershell
cmake --preset windows-livekit -DMEET_BUILD_INTEGRATION_TESTS=ON
cmake --build --preset windows-livekit-release --parallel
python tests/run_local_integration.py
```

The runner starts an isolated loopback server on temporary ports, generates short-lived tokens with a random test-only secret, and always stops its server. It does not change host networking or open capture/playback devices. The test verifies URL/token-only joining, token-provided display names, three join/leave cycles, remote departure, duplicate-action guards, cancellation, invalid credentials, retry, destruction while connected, and server disconnection caused by duplicate identity. Without `MEET_TEST_URL`, `MEET_TEST_TOKEN_A`, and `MEET_TEST_TOKEN_B`, the CTest integration case explicitly skips. Manually supplied tokens must use distinct identities in the same room and display names `Token A` and `Token B`, matching the runner's fixtures. Metadata-update permission is not required.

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
