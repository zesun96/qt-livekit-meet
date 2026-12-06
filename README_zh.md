# Qt LiveKit Meet

[English](README.md) | 简体中文

基于 Qt 和 [livekit-client-cpp](https://github.com/zesun96/livekit-client-cpp) 开发的桌面视频会议客户端，目标是提供入会预览、多人音视频、屏幕共享和会议聊天等功能。

> 已添加初始代码框架：入会表单、离线会议布局预览、本地成员模型、控制器和 SDK 接入边界。真实房间连接、媒体采集与播放、聊天和屏幕共享尚未实现。预览不会连接服务器或打开物理媒体设备。

## 项目目标

- 通过 LiveKit 服务加入会议，展示连接状态和参会成员。
- 入会前预览摄像头，选择麦克风、扬声器和摄像头。
- 在会议中控制麦克风、摄像头，播放远端音频并显示远端视频。
- 支持屏幕共享、文字聊天和断线恢复状态提示。
- 先完成 Windows x64 桌面端闭环，其他平台在验证 SDK、采集和渲染兼容性后推进。

## 技术方案

| 部分 | 计划方案 |
| --- | --- |
| 界面 | Qt 6、Qt Quick / QML、Qt Quick Controls |
| 业务逻辑 | C++20，使用 QObject、属性、信号和槽连接 QML |
| 实时通信 | 本地 `livekit-client-cpp`，负责房间、参与者、轨道和数据通信 |
| 媒体设备 | 优先复用 SDK 及其 `media-capture` 依赖提供的能力 |
| 视频显示 | 将 SDK 视频帧接入 Qt 渲染层，先完成正确显示，再优化纹理上传 |
| 构建 | CMake、Visual Studio 2022、MSVC x64 |
| 服务 | 本地 LiveKit Server 或部署的 LiveKit 服务 |

Qt 负责界面与交互，LiveKit SDK 负责实时媒体链路。采集、音频处理和播放优先沿用 SDK 的实现，避免两套媒体管线同时占用同一设备。

## 功能规划

- [x] 应用骨架：入会表单、离线会议布局、本地成员模型和预览／退出流程。
- [ ] 入会页：服务地址、房间信息、显示名称和参与者 Token。
- [ ] 入会预览：本地画面、设备选择、麦克风和摄像头初始状态。
- [ ] 会议页：成员列表、多人视频布局、发言状态和操作栏。
- [ ] 音视频：发布本地轨道、订阅远端轨道、播放远端音频。
- [ ] 会中控制：静音、关闭摄像头、切换设备和退出会议。
- [ ] 屏幕共享：选择共享源、开始和停止共享、展示共享画面。
- [ ] 文字聊天：发送和接收房间消息。
- [ ] 状态反馈：连接中、已连接、重连中、已断开和错误提示。
- [ ] 部署与验证：运行依赖打包、双端互通、重复入退会和资源释放检查。

## 建议目录

框架采用以下目录划分；媒体适配、资源和额外 CMake 辅助目录将在需要时创建：

```text
qt-livekit-meet/
├── CMakeLists.txt
├── CMakePresets.json
├── README.md                # 英文说明
├── README_zh.md             # 中文说明
├── src/
│   ├── main.cpp
│   ├── app/                 # 应用入口与配置
│   ├── meeting/             # 房间会话、SDK 事件桥接与会议控制
│   ├── models/              # 参与者、轨道、设备和聊天数据模型
│   └── media/               # 视频帧桥接与渲染适配
├── qml/
│   ├── Main.qml
│   ├── pages/               # 入会、预览与会议页面
│   └── components/          # 视频卡片、操作栏等组件
├── resources/               # 图标等界面资源
├── tests/                   # 业务与集成验证
└── cmake/                   # 依赖与部署辅助配置
```

### 模块约定

- `MeetingController`：向 QML 暴露入会、退会、设备控制和会议状态。
- `LiveKitSession`：持有 SDK 房间及相关资源，管理连接、回调和轨道生命周期。
- 数据模型：使用 `QAbstractListModel` 等 Qt 模型承载参与者、设备和消息。
- 视频适配层：以有界缓冲接收视频帧，供 Qt 渲染使用，避免积压造成延迟。

SDK 回调不应假定运行于 Qt 主线程。界面与模型更新通过队列信号或 `QMetaObject::invokeMethod` 切回对象所属线程；异步处理帧数据时必须确保数据在消费前仍然有效。退出会议时解除回调、停止媒体消费并释放资源，防止界面销毁后继续收到事件。

## 开发环境与 SDK 接入

初始构建使用 Windows x64、Visual Studio 2022、Qt 6.8.3 MSVC x64 和 CMake 3.24 或更高版本。

本工作区布局：

```text
E:/workspace/cpp/lk-sdk/
├── qt-livekit-meet/
├── livekit-client-cpp/
├── media-capture/
└── others/
    ├── lk_2.18.2_windows_amd64/lk.exe
    └── livekit-server/bin/livekit-server.exe
```

SDK 支持两种 CMake 接入方式：

1. 源码联编：通过 `add_subdirectory` 引入 `../livekit-client-cpp`，链接 `livekitclient`。
2. 安装包接入：通过 `find_package(LiveKitClient CONFIG REQUIRED)` 查找 SDK，链接 `LiveKitClient::livekitclient`。

初期可采用源码联编，便于联合调试。SDK 的示例和测试开关应按客户端工程需要设置，避免默认构建无关目标。Qt、应用、SDK 及相关依赖的架构、工具集、配置和 MSVC 运行库必须匹配；SDK 提供 `LKC_MSVC_RUNTIME` 选项，默认使用动态运行库。

依赖准备及构建参数以现有文档为准：

- [SDK 构建说明](https://github.com/zesun96/livekit-client-cpp/blob/HEAD/docs/BUILDING.md)
- [Windows SDK 打包与部署](https://github.com/zesun96/livekit-client-cpp/blob/HEAD/docs/WINDOWS_SDK_PACKAGING.md)
- [独立消费者 CMake 示例](https://github.com/zesun96/livekit-client-cpp/blob/HEAD/test/consumer/CMakeLists.txt)
- [音视频与房间示例](https://github.com/zesun96/livekit-client-cpp/blob/HEAD/examples/README.md)
- [媒体设备、播放和音频处理设计](https://github.com/zesun96/livekit-client-cpp/blob/HEAD/docs/design/media-device-design.md)

### 构建应用

Windows 预设使用 `E:/Qt/6.8.3/msvc2022_64` 下的 Qt 6.8.3 和 Visual Studio 2022 x64。在工程目录执行：

```powershell
cmake --preset windows-msvc
cmake --build --preset windows-release --parallel

$env:Path = "E:\Qt\6.8.3\msvc2022_64\bin;$env:Path"
& .\out\build\windows-msvc\Release\qt_livekit_meet.exe
```

如 Qt 安装在其他位置，可覆盖路径：

```powershell
cmake --preset windows-msvc -DCMAKE_PREFIX_PATH=E:/your/Qt/msvc2022_64
```

填写姓名后点击 **Preview** 查看会议布局，点击 **Exit preview** 返回。媒体按钮暂时禁用；**Join** 会校验地址和 Token，随后明确提示房间连接尚未实现。Token 不保存、不记录日志，尝试入会后会清空输入框。

界面需要 Qt Quick 和 Quick Controls，仅有 Qt Core 的目录不足以构建应用。完整 Release 应用已在本机使用 Qt 6.8.3 和 MSVC 2022 编译通过。执行以下命令运行控制层与离屏界面测试：

```powershell
ctest --test-dir out/build/windows-msvc -C Release --output-on-failure
```

两个测试均已通过。界面测试验证入会页加载、进入会议预览和返回入会页，且无 QML 警告；该测试覆盖页面加载与导航，不代表已验证视觉效果或真实媒体。

### 不依赖 Qt Quick 的控制层测试

仅安装 Qt Core 时也可编译并测试控制器和成员模型：

```powershell
cmake -S . -B out/build/core-tests -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_PREFIX_PATH=E:/Qt/6.8.3/msvc2022_64 -DMEET_BUILD_UI=OFF
cmake --build out/build/core-tests --config Release --parallel
ctest --test-dir out/build/core-tests -C Release --output-on-failure
```

该 Release 构建和生命周期／输入校验测试已在本机通过。测试覆盖空姓名、模型角色、重复预览与退出、无效地址、缺少 Token，以及未实现连接时的显式错误，不使用服务器或物理设备。

### 可选 SDK 链接

`MEET_WITH_LIVEKIT` 默认 `OFF`，方便独立开发界面。设置为 `ON` 后，可通过 `LiveKitClient_DIR` 指定已安装的 SDK，或通过 `MEET_LIVEKIT_SOURCE_DIR` 指定 SDK 源码。源码联编还需按 SDK 构建说明提供工具链和依赖参数。当前链接 SDK 仅向控制器提供版本信息，不会启用真实房间连接；此应用中的 SDK 链接选项尚未完成编译验证。

### 部署

完整应用 Release 构建成功后，可生成包含 Qt 运行依赖的部署目录：

```powershell
cmake --install out/build/windows-msvc --config Release --prefix out/package
```

安装脚本使用 Qt 的 QML 部署支持。发布前需要在干净机器上验证；启用 SDK 时还需部署 SDK 和第三方运行依赖。打包流程尚未验证。

## 本地联调

优先复用工作区已有 LiveKit Server 和 CLI。可在 PowerShell 中启动本地开发服务：

```powershell
& "E:/workspace/cpp/lk-sdk/others/livekit-server/bin/livekit-server.exe" --dev --bind 127.0.0.1
```

该命令用于同机开发联调。跨机器测试需要另行配置服务监听地址、媒体网络和防火墙。

当前 C++ SDK 示例使用包含 `/rtc` 的 RTC 地址，例如 `http://127.0.0.1:7880/rtc`，具体约定见 [SDK 示例说明](https://github.com/zesun96/livekit-client-cpp/blob/HEAD/examples/README.md)。客户端接入时应遵循本地 SDK 的地址格式。

入会需要服务签发的参与者 Token，其中包含身份、房间授权和权限。同一会议的测试端使用相同房间名、不同参与者身份。初期可手动填入短期 Token；后续由业务后端签发，客户端仅接收 Token。房间输入框本身不能替代 Token 中的房间授权。

不要在桌面客户端中内置 API Secret，也不要提交真实凭据、Token 或包含凭据的日志。

## 开发顺序与验收

1. **工程骨架**：建立 Qt Quick 应用，完成 SDK 链接并显示基础窗口。
2. **房间连接**：实现凭据输入、入退会、成员模型和连接状态；两个客户端能相互看到成员信息。
3. **音视频闭环**：实现设备选择、本地预览、发布订阅和远端播放；双端音视频可用，静音及关闭摄像头状态一致。
4. **会议体验**：实现视频布局、屏幕共享和聊天，检查成员离开及轨道取消订阅后的界面清理。
5. **稳定性与交付**：验证重复入退会、正常断线恢复、设备错误提示和 Windows 部署包。

优先与本工作区 SDK 示例或 JavaScript 客户端做互通验证。涉及物理麦克风、扬声器的测试需在沙箱外运行；扬声器到麦克风的声学测试应使用 USB 扬声器与独立 USB 麦克风，具体遵循工作区 `AGENTS.md`。网络故障注入仅在明确授权后执行。

每完成一个阶段，同步更新 README.md 和 README_zh.md 中的功能状态、实际构建步骤和验证结果。
