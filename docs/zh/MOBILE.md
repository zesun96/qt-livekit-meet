# 移动端界面与构建

[项目首页](../../README_zh.md) | [English](../MOBILE.md)

手机界面入口位于 `qml/mobile/MobileMain.qml`，与桌面端共用会议控制器、会话、
成员模型、聊天模型和视频渲染器。

## 使用界面

在桌面运行 `qt_livekit_meet --mobile` 可打开手机入会页，
`qt_livekit_meet --mobile --preview` 可直接进入四人模拟会议。
手机上点 **Explore offline preview** 即可预览，无需 Token，不连接服务器或启动采集。
点成员卡片可放大画面，也可在宫格和主讲人视图间切换。右上角可打开成员列表，
卡片上的信号格可查看轨道详情。点 **Chat** 查看示例消息，点 **Leave** 返回入会页。

Android 的麦克风、摄像头初始关闭。入会页的摄像头按钮会申请权限并打开本地预览，
麦克风按钮会申请权限并决定入会后是否发送语音。按住眼睛图标可查看 Token。
点击加入或打开离线预览时，应用会清空 Token 输入框。

聊天输入需要 `canPublishData` 权限。缺少权限时，聊天面板会提示当前只能阅读消息。
离线预览也会禁用输入。Android 端有发送权限时，点 **Message** 就能调出软键盘。

入会后，**Flip** 在可用摄像头间切换，**Audio** 控制远端声音播放，输出设备由系统选择。
远端共享屏幕显示在主画面，手机端暂不提供发起共享的入口。从后台返回时可能需要重新打开摄像头。

## 后台音频

会议连接后，切换到其他应用或重连时会保留音频，摄像头在后台关闭，返回后可手动开启。
Android 使用前台服务，在发布麦克风时启用麦克风服务类型。允许通知后可点击持续显示的会议通知返回会议。
iOS 使用后台音频模式，允许通知后，进入后台时会收到本地提醒，返回应用或断开连接时清除。
后台运行取决于音频会话和系统调度，强制关闭应用后不会保持通话。离线预览不会启动服务或请求通知权限。

## Android

准备配套的 Qt 6.10.3 主机和 Android 工具包、CMake 3.24 及以上版本、Ninja、JDK 17、
Android SDK Platform 36、Build Tools 35.0.0、platform-tools 和 NDK r29。
目标 API 为 35，Release 构建检查需要 Python 3.8 及以上版本。
切换 Qt 版本时，为每个架构使用新的构建目录。
解压 LiveKit Client C++ 0.9.0 的 Android 原生 ZIP 包。应用直接链接 SDK 动态库，
无需额外引入 Java AAR。

将 `ANDROID_SERIAL` 设为获准操作的设备或模拟器序列号。
按实际安装目录调整路径，在项目根目录运行以下命令。

```sh
export QT_HOST_PATH=/opt/Qt/6.10.3/gcc_64
export QT_ANDROID_ROOT=/opt/Qt/6.10.3/android_arm64_v8a
export ANDROID_SDK_ROOT=/opt/android-sdk
export ANDROID_HOME="$ANDROID_SDK_ROOT"
export ANDROID_NDK_ROOT="$ANDROID_HOME/ndk/29.0.14206865"
export JAVA_HOME=/opt/jdk-17
export PATH="$JAVA_HOME/bin:$ANDROID_HOME/platform-tools:$PATH"
export MEET_ANDROID_SDK=/opt/livekit-android/arm64-v8a
cmake --preset android-arm64
cmake --build --preset android-arm64-apk --parallel
adb -s "$ANDROID_SERIAL" install -t out/build/android-arm64/android-build/qt_livekit_meet.apk
```

x86_64 模拟器使用 `android_x86_64` 工具包和 SDK 的 `x86_64` 目录。
预设依次为 `android-x64` 和 `android-x64-apk`，
输出文件为 `out/build/android-x64/android-build/qt_livekit_meet.apk`。
两个调试包都显示为 **Meet Dev**，使用包名 `io.livekitcpp.meet.dev`，最低支持 API 26。

### ARM64 Release 安装包

沿用上面的 ARM64 环境。Release 预设使用独立构建目录，生成未签名 APK。
应用名为 **Qt LiveKit Meet**，包名为 `io.livekitcpp.meet`，可以与 **Meet Dev**
共存，权限和应用数据相互独立。版本名来自 `VERSION.txt`，默认版本号为 303。
后续发布时可在配置命令中加入 `-DMEET_ANDROID_VERSION_CODE=304` 递增版本号。

```sh
cmake --preset android-arm64-release
cmake --build --preset android-arm64-release-apk --parallel
dir=out/build/android-arm64-release/android-build
tools="$ANDROID_SDK_ROOT/build-tools/35.0.0"
"$tools/zipalign" -c -P 16 4 "$dir/qt_livekit_meet.apk"
```

将 `MEET_KEYSTORE` 设为仓库外的密钥库路径，`MEET_KEY_ALIAS` 设为签名别名。
按提示输入密码，保留原始未签名 APK。内部测试使用单独的密钥。
如果以后切换到无关联的正式签名，需要先卸载测试签名版，卸载会清除该应用的本地数据。

```sh
"$tools/apksigner" sign --ks "$MEET_KEYSTORE" --ks-key-alias "$MEET_KEY_ALIAS" \
  --out "$dir/meet-signed.apk" "$dir/qt_livekit_meet.apk"
"$tools/apksigner" verify --verbose --print-certs "$dir/meet-signed.apk"
"$tools/zipalign" -c -P 16 4 "$dir/meet-signed.apk"
python3 tests/check_android_apk.py "$dir/meet-signed.apk"
adb -s "$ANDROID_SERIAL" install "$dir/meet-signed.apk"
```

两个 Release 预设都会检查每个原生库的 ELF 加载段，以及未压缩库在 ZIP 中的偏移量。
检查失败时会列出不兼容的库。使用[支持 16 KiB 的 Qt Android 工具包](https://www.qt.io/blog/android-15-and-16-support)，
重新编译其余不兼容的依赖。模拟器版本使用 x86_64 路径和
`android-x64-release`、`android-x64-release-apk` 预设，手动检查时加上 `--abi x86_64`。

通过 GitHub Release 为 ARM64 手机分发时，上传已验证的签名 APK 即可。
可附上校验值。签名密钥和密码应在仓库外妥善备份，后续更新要沿用同一密钥。

## Apple 离线预览

在 macOS 上安装 Xcode 和配套的 Qt macOS、iOS 工具包。真机构建时将 `TEAM_ID`
设为签名团队的标识，在 Xcode 里选择目标设备及该团队可用的应用标识。
预设面向 iOS 16 及以上的 iPhone 和 iPad。

```sh
export QT_HOST_PATH="$HOME/Qt/6.8.3/macos"
export QT_IOS_ROOT="$HOME/Qt/6.8.3/ios"

# macOS（使用 Ninja）
cmake --preset macos-preview
cmake --build --preset macos-preview
ctest --test-dir out/build/macos-preview --output-on-failure

# Qt 6.8 的 x86_64 模拟器（Apple Silicon 需要 Rosetta）
cmake --preset ios-simulator-preview
cmake --build --preset ios-simulator-preview

# 真机签名构建
cmake --preset ios-preview -DCMAKE_XCODE_ATTRIBUTE_DEVELOPMENT_TEAM="$TEAM_ID"
cmake --build --preset ios-preview
open out/build/ios-preview/QtLiveKitMeet.xcodeproj
```

Apple offline previews 工作流分别打包 macOS 应用、模拟器应用和未签名的 arm64 真机 IPA。
在 iPhone 上安装前需要签名。模拟器使用独立构建。三个预览均使用
`MEET_WITH_LIVEKIT=OFF`，无需麦克风或摄像头权限。真实入会请按
[Apple 客户端构建说明](BUILDING.md#apple)操作。访问局域网会议时，请在手机上使用服务器的局域网地址并允许本地网络访问。
