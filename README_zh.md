# Qt LiveKit Meet

[English](README.md) | 简体中文

基于 Qt 和 [livekit-client-cpp](https://github.com/zesun96/livekit-client-cpp) 开发的桌面视频会议客户端，已支持音视频、屏幕共享和会议聊天。

> 启用 SDK 后支持房间连接、设备选择、音视频控制、窗口／显示器共享、共享画面展示和文字聊天。入会后主动开启才会开始采集。离线布局测试仍通过 `--preview` 启动。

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
- [x] 屏幕共享：选择共享源、开始／停止、展示画面和共享源关闭后的清理。
- [x] 文字聊天：收发消息、未读计数、权限检查和有界内存历史。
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

麦克风和摄像头默认**关闭**。底栏提供麦克风、摄像头、屏幕共享、聊天和离开会议五组操作。麦克风右侧箭头打开音频弹窗，分别选择麦克风和扬声器，并开关会议声音；摄像头右侧箭头选择摄像头。主按钮负责开关采集。关闭采集设备会停止采集并取消发布。Token 的发布权限决定哪些采集按钮可用。设备或发布失败的提示显示在会议页。

点击 **Share screen** 打开共享弹窗，通过 **Screens** 和 **Windows** 分别选择屏幕和窗口，并显示本地缩略预览。仅为可见来源依次获取单帧，按比例缩至最大 320×180；滚动会取消过时请求，**Refresh** 重新加载来源和预览。无法预览或已最小化的窗口显示缺省提示。关闭弹窗会取消采集并清空预览。预览复用本地 `media-capture`，不会发布 LiveKit 轨道；选择来源并点击 **Share** 后才开始持续采集并发布。点击 **Stop sharing**、退出会议或关闭来源窗口会结束共享并取消发布。共享画面显示在主区域，摄像头卡片保留在下方；多人共享时可选择查看哪个共享画面。当前只共享视频，不包含系统音频；请求 10 fps、2.5 Mbps，每边尺寸上限 4096 像素。更换来源需先停止共享。

点击 **Chat** 打开消息面板，关闭面板时按钮显示未读数。Enter 发送，Shift+Enter 换行；发送失败保留草稿。发送需要 `canPublishData` 权限，只读成员仍可收消息。最近 500 条记录仅保存在内存中，每条正文最多 8 KiB UTF-8 文本，退出或房间失败后清空。不提供历史记录服务或送达／已读回执。正文和姓名均按纯文本显示。

发送使用标准 `lk.chat` 文本流，可与 JavaScript SDK 的文本流处理器互通。接收支持 `lk.chat` 文本流和旧式结构化 `ChatMessage`；旧式编辑／删除消息会更新原记录。消息 ID 按发送者身份隔离。界面暂不提供编辑、附件或文件发送。

离线会议布局测试通过命令行单独启动：

```powershell
& .\out\build\windows-msvc\Release\qt_livekit_meet.exe --preview
```

`--preview` 使用内置示例房间和本地成员，不连接服务器、不打开媒体设备。点击 **Exit preview** 返回入会页；正常入会页没有预览入口。

界面需要 Qt Quick 和 Quick Controls，仅有 Qt Core 的目录不足以构建应用。完整 Release 应用已在本机使用 Qt 6.8.3 和 MSVC 2022 编译通过。执行以下命令运行控制层与离屏界面测试：

```powershell
ctest --test-dir out/build/windows-msvc -C Release --output-on-failure
```

SDK 开关两种 Release 构建的三个测试均已通过：控制层／模型与帧转换、双输入框入会页、`--preview` 启动与退出。预览冒烟测试注入摄像头／共享画面和聊天数据，检查两个视频组件及 QML 警告。这些测试不打开物理设备、不采集桌面。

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

摄像头和屏幕的预览／发布各自使用单条 `media-capture` 采集链，同时供给 SDK 视频源和 Qt。默认 `MEET_MEDIA_CAPTURE_SOURCE_DIR=../media-capture` 复用工作区 CameraCapture、miniaudio 和 ScreenCaptureLite 源码，使用与应用一致的 MSVC 动态运行库。源码联编 SDK 时需同时启用 `media_capture::camera` 和 `media_capture::screen`。

Windows 必须使用源码 `media-capture`：`cmake/ScreenCaptureDesktopSettings.cmake` 在构建目录生成 GDI 后端副本，移除旧式的持久化窗口动画设置写入，不改动依赖源码目录。选择列表使用原生 Unicode 标题，修正底层 ANSI 标题转小写及本进程标题缺失的问题。每 500 ms 检查来源是否仍可用，窗口关闭即结束共享，不会无限等待其恢复。Windows 预编译采集包无法执行此检查和适配，因此构建时会拒绝。其他平台可清空 `MEET_MEDIA_CAPTURE_SOURCE_DIR` 并指定 `media-capture_DIR` 使用安装包。

房间和设备操作在工作线程执行，成员快照每 100 ms 同步。远端视频使用容量为 1 的拉取队列；帧缓冲仅保留每条活动轨道的最新帧，Qt 每 33 ms 读取。I420／BGRA 转换校验尺寸和各平面边界。摄像头初始请求为 640×360、15 fps，驱动可能协商其他尺寸。当前通过 CPU 转换和 `QQuickPaintedItem` 显示。

退出时使旧任务失效，停止采集和帧消费，断开房间，释放轨道与媒体源后再销毁房间。取消连接会跳过尚未开始的任务；已开始的 SDK `Connect` 完成后才会清理。关闭应用会等待该调用和资源清理完成。

### 本地房间集成测试

构建可选测试，复用工作区已有服务端和 CLI：

```powershell
cmake --preset windows-livekit -DMEET_BUILD_INTEGRATION_TESTS=ON
cmake --build --preset windows-livekit-release --parallel
python tests/run_local_integration.py
```

脚本使用临时端口启动独立的回环服务，生成随机测试密钥和短期 Token，并在结束时停止自己启动的服务。默认测试不修改主机网络、不打开物理设备、不采集桌面。房间测试覆盖连接生命周期和清理。媒体测试覆盖合成摄像头／共享画面、双轨道并行和取消发布／重新发布。聊天测试覆盖双向 UTF-8、未读计数、只读 Token、SDK 文本流互通、旧式编辑／删除、话题过滤和退出清理。各类测试均已通过。

未设置 `MEET_TEST_URL`、`MEET_TEST_TOKEN_A`、`MEET_TEST_TOKEN_B` 时，集成用例会明确跳过。手动提供的两个 Token 必须属于同一房间的不同身份，显示名称分别为 `Token A` 和 `Token B`，与脚本测试数据一致；无需更新元数据权限。

脚本还生成禁止发布及数据发布的 `MEET_TEST_TOKEN_C`，用于只读聊天权限断言。手动测试可不提供，省略对应部分。

### 专用窗口共享测试

通知用户将短暂显示专用测试窗口后运行：

```powershell
python tests/run_local_integration.py --screen
```

该可选测试只采集自己创建的窗口，发布到临时回环房间，验证本地缩略图的像素和尺寸、取消清理、不可用来源和预览时未发布轨道，以及选择来源、本地／远端共享像素、停止／重启和关闭窗口后的自动清理。单独运行 CTest 用例需设置 `MEET_TEST_SCREEN_CAPTURE=1` 和连接变量。Windows 测试已在沙箱外通过；只读检查确认适配后的后端不会改变测试前的窗口动画设置。整块显示器共享已实现，但该测试未覆盖。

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
