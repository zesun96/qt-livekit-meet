# 构建

[项目首页](../../README_zh.md) | [English](../BUILDING.md)

Android 和 iOS 构建步骤见[移动端说明](MOBILE.md)。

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
