# Qt LiveKit Meet

[English](README.md) | 简体中文

基于 Qt Quick、C++20 和 [LiveKit Client C++](https://github.com/zesun96/livekit-client-cpp) 的桌面和移动会议客户端。

## 功能

- 使用服务地址和参与者 Token 加入会议。
- 桌面端自动检测麦克风、摄像头和扬声器插拔，支持手动选择设备。
- 在 Windows 和 Linux 上选择摄像头分辨率和帧率。
- 桌面端支持每页最多 9×9 的宫格布局和自动跟随发言人的布局。
- 房间带宽、连接质量信号格及参与者 RTC 诊断信息。
- 屏幕和窗口共享，支持本地预览或 Wayland 系统选择器。
- 会议聊天与未读消息计数。
- 手机界面，支持 Android 调试包和 Release 安装包。
- [macOS 和 iOS 实验版客户端](docs/zh/BUILDING.md#apple)与[离线预览](docs/zh/MOBILE.md#apple-离线预览)。

## 界面展示

| 加入会议 | 会议中 |
| --- | --- |
| <a href="docs/images/join-meeting.png"><img src="docs/images/join-meeting.png" alt="加入会议" width="420"></a> | <a href="docs/images/in-meeting.png"><img src="docs/images/in-meeting.png" alt="会议中" width="420"></a> |

## Windows 构建

需要 Windows x64、Visual Studio 2022、CMake 3.24+、Qt 6.8+ 和 LiveKit Client C++ 0.7+。

将 `LiveKitClient_DIR` 替换为已安装的 SDK 包路径：

```powershell
cmake --preset windows-livekit -DLiveKitClient_DIR="C:/sdk/livekit/lib/cmake/LiveKitClient"
cmake --build --preset windows-livekit-release --parallel
cmake --install out/build/windows-livekit --config Release --prefix "$PWD/out/package-livekit"
```

运行 `out/package-livekit/bin/qt_livekit_meet.exe`，输入服务地址和 Token 即可入会。
Qt 路径、media-capture 配置及其他构建方式见[构建说明](docs/zh/BUILDING.md)。

## 文档

- [手机界面、Android 安装包与 iOS 构建](docs/zh/MOBILE.md)
- [构建与打包](docs/zh/BUILDING.md)
- [使用与命令行选项](docs/zh/USAGE.md)
- [测试](docs/zh/TESTING.md)
- [架构与版本管理](docs/zh/ARCHITECTURE.md)
- [版本记录](CHANGELOG.md)

## 许可证

[Apache License 2.0](LICENSE)。
