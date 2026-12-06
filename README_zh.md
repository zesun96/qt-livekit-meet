# Qt LiveKit Meet

[English](README.md) | 简体中文

基于 Qt 和 [livekit-client-cpp](https://github.com/zesun96/livekit-client-cpp) 开发的桌面视频会议客户端，已支持房间连接、摄像头视频、麦克风发布和远端播放，后续继续实现屏幕共享和会议聊天。

> 启用 SDK 后支持房间连接、设备选择、麦克风／摄像头控制、本地摄像头预览、远端摄像头视频和远端音频播放。入会后主动开启才会开始采集。离线布局测试仍通过 `--preview` 启动；聊天和屏幕共享尚未实现。

## 项目目标

- 通过 LiveKit 服务加入会议，展示连接状态和参会成员。
- 在会议中预览本地视频，选择麦克风、扬声器和摄像头。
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
- [x] 入会页：仅服务地址和参与者 Token；房间、身份和显示名称来自服务端／Token。
- [x] 房间生命周期：异步入退会、本地与远端成员、取消连接和失败后重试。
- [x] 设备设置：会中选择设备和预览本地摄像头；麦克风和摄像头初始关闭。
- [x] 会议页：成员列表、多人视频布局、发言状态和操作栏。
- [x] 音视频：发布本地轨道、订阅远端摄像头、播放远端音频。
- [x] 会中控制：静音、关闭摄像头、切换设备、开关扬声器和退出会议。
- [ ] 屏幕共享：选择共享源、开始和停止共享、展示共享画面。
- [ ] 文字聊天：发送和接收房间消息。
- [x] 状态反馈：连接中、已连接、重连中、退出中、已断开和错误提示。网络恢复尚未进行故障注入验证。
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

入会页仅有 **Server URL** 和 **Participant token** 两个输入框。房间、身份和显示名称由服务端／Token 提供，客户端不会覆盖姓名；显示名称为空时回退显示参与者身份。HTTP(S)、WS(S) 基础地址会转换为 SDK 使用的 HTTP(S) `/rtc` 地址。Token 不保存、不记录日志，连接前清空输入框。

麦克风和摄像头默认**关闭**。入会后通过 **Devices** 选择麦克风、扬声器或摄像头，再点击操作栏按钮开启采集。关闭采集设备会停止采集并取消发布；扬声器按钮控制远端音频订阅和播放。Token 的发布权限决定哪些采集按钮可用。设备或发布失败的提示显示在会议页。屏幕共享仍暂时禁用。

离线会议布局测试通过命令行单独启动：

```powershell
& .\out\build\windows-msvc\Release\qt_livekit_meet.exe --preview
```

`--preview` 使用内置示例房间和本地成员，不连接服务器、不打开媒体设备。点击 **Exit preview** 返回入会页；正常入会页没有预览入口。

界面需要 Qt Quick 和 Quick Controls，仅有 Qt Core 的目录不足以构建应用。完整 Release 应用已在本机使用 Qt 6.8.3 和 MSVC 2022 编译通过。执行以下命令运行控制层与离屏界面测试：

```powershell
ctest --test-dir out/build/windows-msvc -C Release --output-on-failure
```

SDK 开关两种 Release 构建的三个测试均已通过：控制层／成员模型与帧转换、双输入框入会页及无效输入时清空 Token、`--preview` 启动与退出。预览冒烟测试注入合成帧，确认帧进入 Qt 视频组件且无 QML 警告。这些测试不打开物理设备。

### 不依赖 Qt Quick 的控制层测试

仅安装 Qt Core 时也可编译并测试控制器和成员模型：

```powershell
cmake -S . -B out/build/core-tests -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_PREFIX_PATH=E:/Qt/6.8.3/msvc2022_64 -DMEET_BUILD_UI=OFF
cmake --build out/build/core-tests --config Release --parallel
ctest --test-dir out/build/core-tests -C Release --output-on-failure
```

控制层测试覆盖空姓名、模型角色、重复预览与退出、无效地址、缺少 Token、未启用 SDK 的错误提示，以及成员增删、身份去重、姓名更新和发言状态。该测试不使用服务器或物理设备。

### 可选 SDK 链接

`MEET_WITH_LIVEKIT` 默认 `OFF`，方便独立开发界面。启用真实房间连接时，使用 0.7 或更新版本、匹配 MSVC 动态运行库的 SDK 安装包：

```powershell
cmake --preset windows-livekit -DLiveKitClient_DIR=E:/path/to/sdk/lib/cmake/LiveKitClient
cmake --build --preset windows-livekit-release --parallel
$env:Path = "E:\Qt\6.8.3\msvc2022_64\bin;$env:Path"
& .\out\build\windows-livekit\Release\qt_livekit_meet.exe
```

已使用本地 `../livekit-client-cpp/out/releases/0.7.0-b89ae1c/_staging/livekit-client-cpp-0.7.0-windows-x64-v143-md-dll` 的 0.7.0 共享库完成构建与验证。构建会复制 SDK 运行 DLL 到应用目录；开发时 Qt DLL 继续使用 Qt 安装目录中的版本，以便正确查找插件。也可通过 `MEET_LIVEKIT_SOURCE_DIR` 指定源码并提供 SDK 的工具链、依赖参数；源码联编本次未验证。

摄像头预览与发布使用同一条 `media-capture` 采集链，同时供给 SDK 视频源和 Qt 渲染。默认 `MEET_MEDIA_CAPTURE_SOURCE_DIR=../media-capture` 复用工作区 CameraCapture／miniaudio 源码，使用与应用一致的 MSVC 动态运行库构建。如果使用已安装的 `media-capture` 包，需清空该选项并指定 `media-capture_DIR`；摄像头库及依赖必须使用相同运行库。源码联编 SDK 时会复用已有的 `media_capture::camera` 目标。

房间和设备操作在工作线程执行，成员快照每 100 ms 同步。远端视频使用容量为 1 的拉取队列；帧缓冲仅保留每条活动轨道的最新帧，Qt 每 33 ms 读取。I420／BGRA 转换校验尺寸和各平面边界。摄像头初始请求为 640×360、15 fps，驱动可能协商其他尺寸。当前通过 CPU 转换和 `QQuickPaintedItem` 显示。

退出时使旧任务失效，停止采集和帧消费，断开房间，释放轨道与媒体源后再销毁房间。取消连接会跳过尚未开始的任务；已开始的 SDK `Connect` 完成后才会清理。关闭应用会等待该调用和资源清理完成。

### 本地房间集成测试

构建可选测试，复用工作区已有服务端和 CLI：

```powershell
cmake --preset windows-livekit -DMEET_BUILD_INTEGRATION_TESTS=ON
cmake --build --preset windows-livekit-release --parallel
python tests/run_local_integration.py
```

脚本使用临时端口启动独立的回环服务，生成随机测试密钥和短期 Token，并在结束时停止自己启动的服务。默认测试不修改主机网络、不打开物理设备。房间测试覆盖 URL／Token 入会、Token 姓名、重复入退会、取消连接、无效凭据、重试、清理和重复身份断开。媒体测试发布合成视频，校验 Qt 帧缓冲中的解码颜色，以及取消发布／重新发布后的画面清理。两类测试均已在本机通过。

未设置 `MEET_TEST_URL`、`MEET_TEST_TOKEN_A`、`MEET_TEST_TOKEN_B` 时，集成用例会明确跳过。手动提供的两个 Token 必须属于同一房间的不同身份，显示名称分别为 `Token A` 和 `Token B`，与脚本测试数据一致；无需更新元数据权限。

### 真实媒体设备测试

该测试需主动启用，并按工作区要求在**沙箱外**执行；运行前通知用户将打开采集设备：

```powershell
python tests/run_local_integration.py --hardware
```

默认选择工作区约定的独立 USB 麦克风和 USB 扬声器；可通过 `--input-device`、`--output-device`、`--camera-device` 覆盖设备 ID。测试覆盖麦克风启停与切换、摄像头本地及远端帧、停止摄像头、采集中退出，以及通过真实输出播放合成数字静音。不播放测试噪声、不进行声学质量测量；没有摄像头时仅跳过摄像头部分。单独运行 CTest 硬件用例还需设置 `MEET_TEST_HARDWARE=1` 及前述连接变量。

本机已通过全部真实设备检查，包含摄像头，总耗时约 3 秒。AEC／NS／AGC 质量、声学回声、长时间会议和网络故障恢复仍待验证。

### 部署

完整应用 Release 构建成功后，可生成包含 Qt 运行依赖的部署目录：

```powershell
cmake --install out/build/windows-livekit --config Release --prefix "$PWD/out/package-livekit"
```

安装前缀必须使用绝对路径，Qt 6.8 的部署脚本会拒绝相对路径。安装包含 SDK DLL，并使用 Qt 的 QML 部署支持。生成的部署包已在 Windows 平台、软件渲染下通过入会页／预览／退出冒烟测试，测试时从 `PATH` 移除了 Qt 和 SDK，并清除了 QML、插件环境覆盖。干净机器部署、MSVC 运行库可用性和硬件渲染尚未验证。

## 本地联调

优先复用工作区已有 LiveKit Server 和 CLI。可在 PowerShell 中启动本地开发服务：

```powershell
& "E:/workspace/cpp/lk-sdk/others/livekit-server/bin/livekit-server.exe" --dev --bind 127.0.0.1
```

该命令用于同机开发联调。跨机器测试需要另行配置服务监听地址、媒体网络和防火墙。

当前 C++ SDK 示例使用包含 `/rtc` 的 RTC 地址，例如 `http://127.0.0.1:7880/rtc`，具体约定见 [SDK 示例说明](https://github.com/zesun96/livekit-client-cpp/blob/HEAD/examples/README.md)。客户端接入时应遵循本地 SDK 的地址格式。

入会需要服务签发的参与者 Token，其中包含身份、房间授权和权限，并可提供显示名称。同一会议的测试端使用属于相同房间、不同参与者身份的 Token。初期可手动填入短期 Token；后续由业务后端签发，客户端仅接收 Token。

不要在桌面客户端中内置 API Secret，也不要提交真实凭据、Token 或包含凭据的日志。

## 开发顺序与验收

1. **工程骨架**：建立 Qt Quick 应用，完成 SDK 链接并显示基础窗口。
2. **房间连接**：实现凭据输入、入退会、成员模型和连接状态；两个客户端能相互看到成员信息。
3. **音视频闭环**：实现设备选择、本地预览、发布订阅和远端播放；双端音视频可用，静音及关闭摄像头状态一致。
4. **会议体验**：实现视频布局、屏幕共享和聊天，检查成员离开及轨道取消订阅后的界面清理。
5. **稳定性与交付**：验证重复入退会、正常断线恢复、设备错误提示和 Windows 部署包。

优先与本工作区 SDK 示例或 JavaScript 客户端做互通验证。涉及物理麦克风、扬声器的测试需在沙箱外运行；扬声器到麦克风的声学测试应使用 USB 扬声器与独立 USB 麦克风，具体遵循工作区 `AGENTS.md`。网络故障注入仅在明确授权后执行。

每完成一个阶段，同步更新 README.md 和 README_zh.md 中的功能状态、实际构建步骤和验证结果。
