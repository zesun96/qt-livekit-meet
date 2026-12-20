# 架构与版本管理

[项目首页](../../README_zh.md) | [English](../ARCHITECTURE.md)

## 模块

| 模块 | 职责 |
| --- | --- |
| QML 页面与组件 | 入会表单、会议布局、媒体操作与弹窗。 |
| `qml/mobile`、`MobileActions` | 手机布局、离线示例、权限申请与摄像头预览。 |
| `MeetingController` | 向 QML 提供会议状态和操作。 |
| `LiveKitSession` | 管理 SDK 房间、轨道发布／订阅和设备。 |
| `ParticipantModel`、`ChatModel` | 提供成员快照和消息历史。 |
| `VideoFrames`、`VideoView` | 保存不可变的最新帧，并在 Qt Quick 中渲染。 |
| `ScreenPreviews` | 为共享选择器的可见来源获取本地缩略图。 |
| `ApplicationInfo` | 提供应用及所选依赖的版本。 |

## 线程与媒体

SDK 房间和设备操作运行在工作线程，队列更新携带代次编号，退出后旧结果失效。
正在执行的 SDK 连接调用完成后再清理，应用关闭会等待资源释放。

摄像头的同一条采集管线向 SDK 视频源和本地预览提供画面，正在共享的屏幕也采用
相同方式。远端视频流队列容量为 1，`VideoFrames` 每条轨道只保留最新帧。
Qt 每 33 ms 轮询，通过 `QQuickPaintedItem` 渲染 RGBA 图像。

共享选择器使用独立线程，依次通过 `media-capture` 获取单帧，按比例缩至最大 320×180。
缩略图只保留当前可见请求范围，不发布轨道。取消操作使迟到回调失效，关闭弹窗后清空
图像，不向磁盘写入缩略图缓存。

Windows 构建中的 GDI 适配移除了 ScreenCaptureLite 修改持久化动画设置的操作，
窗口标题使用原生 Unicode 读取。共享过程中每 500 ms 检查来源是否仍可用。

## 统计

房间工作线程每秒采样 RTP 计数。`RtcStatistics` 按轨道 SID 和 RTP ID 保存历史，
计算码率和接收丢包率，移除已消失的流。重连和清理会重置历史。
本地轨道与远端订阅快照转换为只包含值的 QVariant 映射，SDK 对象保留在工作线程。
参与者连接质量采用服务端评分。

## 版本管理

`VERSION.txt` 保存应用的 `MAJOR.MINOR.PATCH` 版本号。CMake 生成
`BuildVersions.h` 和 Windows `VERSIONINFO`，启动时由生成值设置 Qt 应用版本。
About、窗口标题、命令行和可执行文件属性使用同一个版本。

发布前修改 `VERSION.txt` 和 [CHANGELOG.md](../../CHANGELOG.md)，重新构建并执行相关测试。
应用版本独立于依赖版本和 QML 模块的导入版本。

Qt、LiveKit 提供运行库版本；CMake 从选中的目标读取 media-capture、CameraCapture
版本，从源码元数据读取 ScreenCaptureLite 版本，从 SDK 附带的清单读取 WebRTC 版本。
缺失元数据显示 **Version not reported**，未启用 SDK 时显示 **Not enabled**。
此列表包含主要依赖，不是 SDK 内部所有第三方库的完整清单。
