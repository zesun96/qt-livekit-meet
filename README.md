# Qt LiveKit Meet

English | [简体中文](README_zh.md)

A desktop and mobile client for [LiveKit](https://github.com/zesun96/livekit-client-cpp), built with Qt Quick and C++20.

## Features

- Join meetings with a server URL and participant token.
- Microphone, camera, and speaker controls with automatic desktop device discovery.
- Camera resolution and frame rate selection on Windows and Linux.
- Desktop grid with up to 9×9 tiles per page and an active speaker view.
- Room bandwidth, connection quality indicators, and participant RTC diagnostics.
- Screen and window sharing with local previews or the Wayland system picker.
- Meeting chat with unread message counts.
- Mobile meeting notifications and background audio on Android and iOS.
- [Experimental macOS and iOS clients](docs/BUILDING.md#apple) and [offline previews](docs/MOBILE.md#apple-offline-previews).

## Screenshots

| Join a meeting | In a meeting |
| --- | --- |
| <a href="docs/images/join-meeting.png"><img src="docs/images/join-meeting.png" alt="Join a meeting" width="420"></a> | <a href="docs/images/in-meeting.png"><img src="docs/images/in-meeting.png" alt="In a meeting" width="420"></a> |

## Windows build

Requires Windows x64, Visual Studio 2022, CMake 3.24+, Qt 6.8+, and LiveKit Client C++ 0.7+.

Set `LiveKitClient_DIR` to your installed SDK package:

```powershell
cmake --preset windows-livekit -DLiveKitClient_DIR="C:/sdk/livekit/lib/cmake/LiveKitClient"
cmake --build --preset windows-livekit-release --parallel
cmake --install out/build/windows-livekit --config Release --prefix "$PWD/out/package-livekit"
```

Run `out/package-livekit/bin/qt_livekit_meet.exe` and enter the server URL and token.
See [Building](docs/BUILDING.md) for Qt paths, media-capture setup, and other build options.

## Documentation

- [Mobile UI, Android APK and iOS builds](docs/MOBILE.md)
- [Building and packaging](docs/BUILDING.md)
- [Usage and command-line options](docs/USAGE.md)
- [Testing](docs/TESTING.md)
- [Architecture and versioning](docs/ARCHITECTURE.md)
- [Changelog](CHANGELOG.md)

## License

[Apache License 2.0](LICENSE).
