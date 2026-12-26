# Building

[Project](../README.md) | [简体中文](zh/BUILDING.md)

See [Mobile builds](MOBILE.md) for Android and iOS.

Build the SDK and app with the same `media-capture` checkout. Use 93c34d0 or later on
Windows for Media Foundation resolution selection and clean shutdown after a read failure.
Linux camera settings require 1bb6318 or later and `libjpeg-dev`.
The camera defaults to the supported mode closest to 1280×720 at 30 FPS.
Changing a setting while publishing restarts the camera track.

Wayland requires `media-capture` e169796 or later, libportal 0.7+, GStreamer app/video headers,
`gstreamer1.0-pipewire` and a working desktop portal. Use `-DMEDIA_CAPTURE_WAYLAND=OFF`
for an X11-only build. The system picker opens only when you start sharing.

## Apple

Experimental arm64 builds target macOS 13+ and iOS 16+ devices. Install Xcode,
CMake, Ninja and Qt 6.8.3 on a Mac. Check out `livekit-client-cpp` and
`media-capture` as siblings at the revisions in the
[build workflow](../.github/workflows/apple-live.yml). Run Bash from this repository.
For iOS set `sdk=iphoneos`, export `TEAM_ID` and select a bundle identifier
available to that team in Xcode.

```bash
export QT_HOST_PATH="$HOME/Qt/6.8.3/macos"
export QT_IOS_ROOT="$HOME/Qt/6.8.3/ios"
sdk=macosx
out="$PWD/out/live-$sdk"
bash ../livekit-client-cpp/pkg/apple/prepare.sh "$sdk" "$out/deps"
args=(-DMEET_WITH_LIVEKIT=ON -DMEET_LIVEKIT_SOURCE_DIR="$PWD/../livekit-client-cpp"
      -DLKC_APPLE_PREFIX="$out/deps" -DMEDIA_CAPTURE_ROOT="$PWD/../media-capture"
      -DCMAKE_OSX_ARCHITECTURES=arm64 -DLIBWEBRTC_USE_H264=OFF)
if [[ "$sdk" == iphoneos ]]; then
  cmake --preset ios-preview -B "$out/build" -DCMAKE_OSX_SYSROOT=iphoneos \
    -DCMAKE_XCODE_ATTRIBUTE_DEVELOPMENT_TEAM="$TEAM_ID" "${args[@]}"
  cmake --build "$out/build" --config Release --target qt_livekit_meet -- -sdk iphoneos
else
  cmake --preset macos-preview -B "$out/build" -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 "${args[@]}"
  cmake --build "$out/build" --target qt_livekit_meet
  cmake --install "$out/build" --prefix "$out/dist"
fi
```

The workflow packages a macOS app and an unsigned iOS device IPA. Sign the IPA
before installing on an iPhone. Mac sharing supports displays only. iOS screen
publishing is unavailable. For room, chat and synthetic media tests on macOS,
enable `MEET_BUILD_INTEGRATION_TESTS=ON`, build all targets and run
`python3 tests/apple/local_room.py "$out/build"` with `livekit-server` on PATH
and port 7880 free.

An iOS integration build optionally reads `url` and `token` from
`MeetObserver.json` in the app bundle. Add this file locally before signing
only for a device test. Use a token restricted to room `test` with subscription
enabled, media and data publishing explicitly disabled and at most five minutes
remaining. The app observes silently for about 25 seconds, leaves and displays
the result. CI packages contain no token.

To test publishing, use only `MeetCaptureTest.json` with the same fields and
expiry limit. Enable publishing for exactly `camera` and `microphone`, disable
subscription and data publishing, and join room `test`. Tap the normal Camera
and Mic controls to start capture. The app leaves after about a minute.
Check actual frame delivery on another client.

## Windows requirements

- Windows x64 and Visual Studio 2022 with the C++ toolchain.
- CMake 3.24 or later.
- Qt 6.8 or later, including Core, Quick, and Quick Controls 2.
- LiveKit Client C++ 0.7 or later, built for MSVC x64 with the dynamic runtime (`/MD`).
- media-capture sources with camera and screen support.

The presets use Qt 6.8.3 at `E:/Qt/6.8.3/msvc2022_64`. Override
`CMAKE_PREFIX_PATH` for another installation. Run commands from the project root.

## SDK package build

```powershell
cmake --preset windows-livekit `
  -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64" `
  -DLiveKitClient_DIR="C:/sdk/livekit/lib/cmake/LiveKitClient" `
  -DMEET_MEDIA_CAPTURE_SOURCE_DIR="../media-capture"
cmake --build --preset windows-livekit-release --parallel
```

The default media-capture location is `../media-capture`. When present, the
build reuses CameraCapture, miniaudio, and ScreenCaptureLite from `../others/`.
The corresponding `MEDIA_CAPTURE_*_ROOT` cache options can select other source
locations.

Windows builds compile an adapted copy of ScreenCaptureLite's GDI backend to
prevent it from modifying persistent desktop animation settings. This requires
source media-capture; imported Windows capture binaries are rejected.

SDK DLLs are copied beside the executable. During development, add Qt's `bin`
directory to `PATH` before launching the build output:

```powershell
$env:Path = "C:\Qt\6.8.3\msvc2022_64\bin;$env:Path"
& .\out\build\windows-livekit\Release\qt_livekit_meet.exe
```

## Other configurations

For UI work without the SDK:

```powershell
cmake --preset windows-msvc -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
cmake --build --preset windows-release --parallel
& .\out\build\windows-msvc\Release\qt_livekit_meet.exe --preview
```

For a Core-only build, configure `-DMEET_BUILD_UI=OFF`. This builds the controller
tests without Qt Quick. LiveKit is off by default.

Source SDK integration is available through `MEET_LIVEKIT_SOURCE_DIR`. Supply
the SDK's dependency/toolchain configuration and enable both camera and screen
targets in media-capture. See the [SDK build guide](https://github.com/zesun96/livekit-client-cpp/blob/HEAD/docs/BUILDING.md).

## Packaging

```powershell
cmake --install out/build/windows-livekit --config Release --prefix "$PWD/out/package-livekit"
& .\out\package-livekit\bin\qt_livekit_meet.exe
```

Use an absolute installation prefix. The install step deploys Qt modules,
QML imports, plugins, and SDK DLLs. The target machine also needs a compatible
MSVC runtime. The generated directory is a portable application layout, not an installer.

## MSBuild environment

If MSBuild reports duplicate `PATH`/`Path` environment keys before compilation,
normalize them in the current PowerShell process and retry:

```powershell
$normalizedPath = $env:Path
Remove-Item Env:PATH -ErrorAction SilentlyContinue
$env:Path = $normalizedPath
cmake --build --preset windows-livekit-release --parallel
```

This does not modify the user or system environment.
