# 测试

[项目首页](../../README_zh.md) | [English](../TESTING.md)

## 控制层、界面和命令行

```powershell
ctest --test-dir out/build/windows-livekit -C Release -LE integration --output-on-failure
```

未启用 SDK 时，将构建目录改为 `out/build/windows-msvc`。
这些用例检查模型、RTP 计数增量、帧转换、入会与预览流程、设备／共享／统计弹窗、About、命令行版本及
QML 警告，不打开硬件或采集桌面。

移动界面测试覆盖无效输入、Token 清空、模拟参会者、只读聊天提示、实时统计刷新、横屏布局和退出预览。
运行 `--mobile --smoke-test` 时可通过 `MEET_MOBILE_SCREENSHOT` 指定截图路径。

在 Android 15 及以上系统点 **Explore offline preview**，确认页头和底部按钮避开
系统栏与屏幕开孔。点击主讲人和宫格切换按钮的中心，打开并关闭 **Chat**，
再点 **Leave**，确认返回入会页。

测试 [16 KiB 内存页兼容性](https://developer.android.com/guide/practices/page-sizes)时，
按设备架构构建 [Release APK](MOBILE.md#arm64-release-安装包)。
使用 `tests/check_android_apk.py` 和 `zipalign` 检查签名包。
在 16 KiB 系统镜像上运行 `adb -s "$ANDROID_SERIAL" shell getconf PAGE_SIZE`，
确认返回 `16384`。启动应用，完成上述离线流程，检查动态链接器有无报错。
在 4 KiB 手机（返回 `4096`）上重复测试。不同架构需分别构建并验证对齐。

执行 `--preview --smoke-test` 时，`MEET_TEST_SCREENSHOT` 可保存预览页、共享及房间／参与者统计弹窗状态，
`MEET_TEST_ABOUT_SCREENSHOT` 可保存 About 窗口。截图使用 Windows 平台并设置
`QT_QUICK_BACKEND=software`；离屏平台的字体可用性可能不同。
生成 README 截图时，设置 `MEET_TEST_DOCUMENTATION=1` 使用演示名称和消息，
设置 `MEET_TEST_JOIN_SCREENSHOT` 保存空白入会表单，在输入凭据之前截图。

## 本地服务集成测试

```powershell
cmake --preset windows-livekit -DMEET_BUILD_INTEGRATION_TESTS=ON
cmake --build --preset windows-livekit-release --parallel
python tests/run_local_integration.py
```

脚本使用临时端口启动回环服务器，以随机测试密钥签发短期 Token，并在结束时停止自己
启动的服务。默认复用 `../others/` 下的工作区工具，可通过 `--server`、`--cli` 指定路径。

默认用例覆盖房间生命周期、合成视频发布与订阅、轨道清理、接收 RTC 编码／分辨率／码率、房间带宽、聊天互通和只读权限，
不打开物理设备或采集桌面。

手动运行 CTest 需设置 `MEET_TEST_URL`、`MEET_TEST_TOKEN_A` 和 `MEET_TEST_TOKEN_B`。
两个 Token 应属于同一房间的不同身份，显示名称分别为 `Token A`、`Token B`。
可选的 `MEET_TEST_TOKEN_C` 禁止发布和数据发布，用于只读聊天断言。
缺少必要环境变量时，集成用例会跳过。

## 桌面与硬件测试

以下测试需主动启用。运行前告知正在使用机器的用户会打开设备或测试窗口。
通过 Codex 在 Windows 上运行时，物理麦克风、扬声器测试需在沙箱外执行；
沙箱内可能可以枚举设备但无法打开。

```powershell
python tests/run_local_integration.py --screen
python tests/run_local_integration.py --camera-only
python tests/run_local_integration.py --hardware
```

`--screen` 仅采集自己创建的临时窗口，检查缩略图像素和尺寸、取消清理、不可用来源、
预览不发布轨道、共享画面、重启和来源关闭后的清理，不覆盖整块显示器采集。

`--camera-only` 在本地房间切换摄像头分辨率并恢复原模式，检查本地画面和远端新轨道，不开启音频。

使用 `--camera-hotplug` 增加热插拔验证。看到第一次提示后拔出摄像头，第二次提示后插回原 USB 口。测试检查重新连接后摄像头仍然关闭，然后主动恢复发布并验证远端画面。

`--hardware` 检查麦克风启停与切换、摄像头本地／远端画面、采集清理，以及数字静音
播放。没有摄像头时跳过相应检查。通过 `--input-device`、`--output-device`、
`--camera-device` 选择设备。该用例不测量声学质量。

单独运行对应 CTest 用例还需设置 `MEET_TEST_SCREEN_CAPTURE=1` 或
`MEET_TEST_HARDWARE=1`，以及前述连接变量。

## 验证范围

自动化测试不覆盖 AEC／NS／AGC 声学质量、长时间会议稳定性、网络故障恢复、硬件渲染
兼容性或干净机器部署。测试脚本不包含网络故障注入。
