# Building

[Project](../README.md) | [简体中文](zh/BUILDING.md)

See [Mobile builds](MOBILE.md) for Android and iOS.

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
