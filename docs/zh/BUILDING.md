# 构建

[项目首页](../../README_zh.md) | [English](../BUILDING.md)

Android 和 iOS 构建步骤见[移动端说明](MOBILE.md)。

SDK 和应用应使用同一份 `media-capture` 源码。Windows 请使用 93c34d0 或以上版本，
以便 Media Foundation 正确选择分辨率，并在读帧失败时安全退出。
Linux 摄像头设置需要 1bb6318 或以上版本和 `libjpeg-dev`。
默认选择最接近 1280×720、30 FPS 的可用模式，会议中修改设置会重新发布摄像头轨道。

Wayland 共享需要 `media-capture` e169796 或以上版本、libportal 0.7+、GStreamer app/video 开发包、
`gstreamer1.0-pipewire` 和桌面门户服务。只构建 X11 可用 `-DMEDIA_CAPTURE_WAYLAND=OFF`。
点击共享后，在系统选择器内选择屏幕或窗口。

## Apple

实验版支持 arm64 Mac（macOS 13+）和 iPhone、iPad（iOS 16+）。
在 Mac 上安装 Xcode、CMake、Ninja 和 Qt 6.8.3。将 `livekit-client-cpp` 和
`media-capture` 放到本仓库的同级目录，版本见[构建工作流](../../.github/workflows/apple-live.yml)。
在本仓库根目录使用 Bash 执行以下命令。构建 iOS 时将 `sdk` 改为 `iphoneos`，
设置 `TEAM_ID` 并在 Xcode 中选用团队可用的应用标识符。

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

工作流生成 macOS 应用压缩包和未签名的 iOS 真机 IPA。安装到 iPhone 前需要签名。
Mac 支持显示器共享，暂不支持单窗口共享。iOS 暂不支持发布屏幕。
可在 Mac 上启用 `MEET_BUILD_INTEGRATION_TESTS=ON` 并构建所有目标，
然后在 `livekit-server` 位于 PATH 且端口 7880 空闲时运行
`python3 tests/apple/local_room.py "$out/build"` 测试入会、聊天和合成媒体。

iOS 集成测试构建可选读取应用包内的 `MeetObserver.json`，其中包含 `url` 和
`token` 字段。仅限本地测试，在签名前添加。令牌须限定至 `test` 房间，
允许订阅，明确禁止发布媒体和数据，剩余有效期不超过五分钟。应用静音观察约
25 秒后退房并显示结果。构建工作流不写入令牌。

测试发布时仅放入 `MeetCaptureTest.json`，字段和有效期限制相同。
令牌须限定至 `test` 房间，允许发布且来源仅限 `camera` 和 `microphone`，
禁止订阅和发布数据。入会后点 Camera 和 Mic 开始采集。应用约一分钟后退房。
请在另一客户端检查实际收到的音视频帧。

## Windows 环境要求

- Windows x64，Visual Studio 2022 C++ 工具链。
- CMake 3.24 或更高版本。
- Qt 6.8 或更高版本，包含 Core、Quick 和 Quick Controls 2。
- LiveKit Client C++ 0.7 或更高版本，使用 MSVC x64 和动态运行库（`/MD`）。
- 启用了摄像头和屏幕支持的 media-capture 源码。

预设中的 Qt 路径为 `E:/Qt/6.8.3/msvc2022_64`，可通过 `CMAKE_PREFIX_PATH`
覆盖。以下命令均在项目根目录执行。

## 使用 SDK 安装包

```powershell
cmake --preset windows-livekit `
  -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64" `
  -DLiveKitClient_DIR="C:/sdk/livekit/lib/cmake/LiveKitClient" `
  -DMEET_MEDIA_CAPTURE_SOURCE_DIR="../media-capture"
cmake --build --preset windows-livekit-release --parallel
```

media-capture 默认位于 `../media-capture`。如果 `../others/` 中存在
CameraCapture、miniaudio 和 ScreenCaptureLite，构建会复用这些源码。
也可通过 `MEDIA_CAPTURE_*_ROOT` 缓存选项指定其他位置。

Windows 构建会生成 ScreenCaptureLite GDI 后端的适配副本，移除修改持久化桌面
动画设置的操作。因此需要源码形式的 media-capture，不接受 Windows 预编译采集库。

构建会将 SDK DLL 复制到程序旁。直接运行构建目录中的程序时，先将 Qt 的 `bin`
目录加入当前进程的 `PATH`：

```powershell
$env:Path = "C:\Qt\6.8.3\msvc2022_64\bin;$env:Path"
& .\out\build\windows-livekit\Release\qt_livekit_meet.exe
```

## 其他构建方式

不启用 SDK，仅开发界面：

```powershell
cmake --preset windows-msvc -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
cmake --build --preset windows-release --parallel
& .\out\build\windows-msvc\Release\qt_livekit_meet.exe --preview
```

设置 `-DMEET_BUILD_UI=OFF` 可只构建控制层及其测试，无需 Qt Quick。
LiveKit 默认关闭。

通过 `MEET_LIVEKIT_SOURCE_DIR` 可联编 SDK 源码。需要提供 SDK 的依赖和工具链配置，
并确保 media-capture 的摄像头与屏幕目标均已启用，详见
[SDK 构建文档](https://github.com/zesun96/livekit-client-cpp/blob/HEAD/docs/BUILDING.md)。

## 打包

```powershell
cmake --install out/build/windows-livekit --config Release --prefix "$PWD/out/package-livekit"
& .\out\package-livekit\bin\qt_livekit_meet.exe
```

安装前缀需使用绝对路径。安装过程会部署 Qt 模块、QML、插件和 SDK DLL。
目标机器还需要兼容的 MSVC 运行库。输出为可直接运行的应用目录，不包含安装程序。

## MSBuild 环境问题

如果 MSBuild 在编译前报告 `PATH`／`Path` 重复键，在当前 PowerShell 进程中
规范化环境变量后重试：

```powershell
$normalizedPath = $env:Path
Remove-Item Env:PATH -ErrorAction SilentlyContinue
$env:Path = $normalizedPath
cmake --build --preset windows-livekit-release --parallel
```

此操作不会修改用户或系统环境变量。
