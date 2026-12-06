# Qt LiveKit Meet

English | [简体中文](README_zh.md)

A desktop video meeting client built with Qt and [livekit-client-cpp](https://github.com/zesun96/livekit-client-cpp), planned to support pre-join preview, multiparty audio and video, screen sharing, and meeting chat.

> The initial application skeleton is available: a join form, an offline meeting layout preview, a local participant model, a controller, and an SDK boundary. Real room connections, media capture, playback, chat, and screen sharing are not implemented. Preview does not connect to a server or open physical media devices.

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
- [ ] Join page: server URL, room information, display name, and participant token.
- [ ] Pre-join preview: local video, device selection, and initial microphone and camera states.
- [ ] Meeting page: participant list, multiparty video layout, speaking indicators, and controls.
- [ ] Audio and video: local track publication, remote subscriptions, and remote audio playback.
- [ ] Meeting controls: mute, camera toggle, device switching, and leave.
- [ ] Screen sharing: source selection, start and stop controls, and shared content display.
- [ ] Text chat: send and receive room messages.
- [ ] Status feedback: connecting, connected, reconnecting, disconnected, and errors.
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

Enter a name and select **Preview** to explore the meeting layout, then **Exit preview** to return. Media buttons are disabled. **Join** validates the endpoint and token, then reports that room integration is not implemented. Tokens are not saved or logged and the token field is cleared after a join attempt.

The UI requires Qt Quick and Quick Controls; a directory containing only Qt Core is insufficient. The full Release build passed locally with Qt 6.8.3 and MSVC 2022. Run both controller and offscreen UI tests with:

```powershell
ctest --test-dir out/build/windows-msvc -C Release --output-on-failure
```

Both tests passed. The UI smoke test loads the join page, enters the meeting preview, and returns to the join page without QML warnings. This validates page loading and navigation, not visual appearance or real media.

### Test the controller without Qt Quick

The controller and participant model can be built and tested using Qt Core alone:

```powershell
cmake -S . -B out/build/core-tests -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_PREFIX_PATH=E:/Qt/6.8.3/msvc2022_64 -DMEET_BUILD_UI=OFF
cmake --build out/build/core-tests --config Release --parallel
ctest --test-dir out/build/core-tests -C Release --output-on-failure
```

This Release build and its lifecycle/validation test passed locally. The tests cover blank names, model roles, repeated preview/leave cycles, invalid endpoints, missing tokens, and explicit errors for unimplemented connections. No server or physical devices are used.

### Optional SDK linkage

`MEET_WITH_LIVEKIT` defaults to `OFF` so the UI skeleton can be developed independently. Set it to `ON` and provide `LiveKitClient_DIR` for an installed SDK, or `MEET_LIVEKIT_SOURCE_DIR` for a source checkout. Source builds also require the toolchain and dependency parameters described in the SDK build instructions. SDK linkage currently exposes the SDK version to the controller; it does not enable room connections. This option has not yet been build-tested in this application.

### Deployment

After a successful Release application build, generate a Qt deployment directory:

```powershell
cmake --install out/build/windows-msvc --config Release --prefix out/package
```

The install script uses Qt's QML deployment support. Validate the result on a clean machine before distribution; optional SDK and third-party runtime dependencies must also be deployed. Packaging has not yet been validated.

## Local integration

Reuse the existing LiveKit Server and CLI in the development workspace. Start the local development server in PowerShell:

```powershell
& "E:/workspace/cpp/lk-sdk/others/livekit-server/bin/livekit-server.exe" --dev --bind 127.0.0.1
```

This command is intended for same-machine development. Testing across machines requires separate server binding, media networking, and firewall configuration.

The current C++ SDK examples use an RTC endpoint containing `/rtc`, such as `http://127.0.0.1:7880/rtc`. Follow the SDK endpoint convention described in its [examples](https://github.com/zesun96/livekit-client-cpp/blob/HEAD/examples/README.md).

Joining requires a server-issued participant token containing identity, room grants, and permissions. Test clients in the same meeting must use the same room name and different participant identities. Initially, short-lived tokens can be entered manually; a backend should issue tokens for later application integration. A room input field does not override the room authorization encoded in the token.

Do not embed API secrets in the desktop client or commit real credentials, tokens, or logs containing credentials.

## Milestones and acceptance

1. **Application skeleton:** create a Qt Quick application, link the SDK, and display a basic window.
2. **Room connection:** implement credential entry, join/leave, participant models, and connection status; two clients can see each other in the participant list.
3. **Audio and video:** implement device selection, local preview, publication, subscription, and remote playback; verify two-way media and consistent mute/camera states.
4. **Meeting experience:** add video layouts, screen sharing, and chat; verify UI cleanup when participants leave or tracks are unsubscribed.
5. **Stability and delivery:** validate repeated join/leave cycles, reconnection, device error reporting, and the Windows deployment package.

Prioritize interoperability with the workspace SDK examples or JavaScript client. Tests accessing physical microphones or speakers must run outside the sandbox. Speaker-to-microphone acoustic tests should use the USB speaker and independent USB microphone specified in the workspace `AGENTS.md`. Network fault injection requires explicit authorization.

Update feature status, verified build instructions, and validation results in both README.md and README_zh.md after each milestone.
