# Mobile UI and builds

[Project](../README.md) | [简体中文](zh/MOBILE.md)

The phone UI starts at `qml/mobile/MobileMain.qml`. It shares the controller,
session, participant and chat models, and video renderer with the desktop app.

## Explore the UI

On desktop, start `qt_livekit_meet --mobile` for the phone join page or
`qt_livekit_meet --mobile --preview` for a four-person sample meeting.
On a phone, tap **Explore offline preview**. The preview needs no token,
does not connect to a server, and does not start media capture. Tap a tile
to focus it or switch between grid and speaker views. Open the participant
list, tap a signal indicator for track details, or open **Chat** to read a
sample message. **Leave** returns to the join page.

On Android with the SDK, microphone and camera start off. The camera button
requests permission and opens a local preview. The microphone button
requests permission and selects whether to publish audio after joining.
Hold the eye icon to reveal a token. The app clears the token field on
submission or on opening the offline preview.

The chat editor requires `canPublishData`. Without that permission the
panel explains that chat is read-only. Offline preview also disables input.
On Android, tap **Message** to open the keyboard when chat is enabled.

In a connected room, **Flip** cycles through available cameras. **Audio**
toggles remote audio playback. The system controls output routing.
A remote screen share takes the main view. Starting a phone screen share
is unavailable. After returning from the background you may need to turn
the camera on again.

## Background audio

A connected meeting keeps audio active during reconnection and when you switch apps.
The camera turns off in the background. Turn it back on manually when you return.
On Android, allow notifications for a persistent meeting notification. Tap it to reopen
the meeting. The foreground service adds microphone access only while publishing audio.
On iOS, allow local notifications to see a reminder when the app enters the background.
The reminder is removed when you return or disconnect. Audio background execution depends
on an active audio session and system policy. Closing the app does not preserve the call.
Offline previews do not start a service or request notification permission.

## Android

Use matching Qt 6.10.3 host and Android kits, CMake 3.24+, Ninja, JDK 17,
Android SDK Platform 36, Build Tools 35.0.0, platform-tools and NDK r29.
The Android target API is 35. The Release checks require Python 3.8+.
When changing Qt kits, start with a fresh build directory for each ABI.
Extract the native LiveKit Client C++ 0.9.0 Android ZIP. The app links
the SDK shared library directly. The Java AAR is for other consumers.

Set `ANDROID_SERIAL` to an explicitly authorized device or emulator. Run
from the project root with paths adjusted to your installation.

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

For an x86_64 emulator use the `android_x86_64` kit, the `x86_64` SDK
directory and presets `android-x64` and `android-x64-apk`. The output is
`out/build/android-x64/android-build/qt_livekit_meet.apk`. Both packages are
debug builds named **Meet Dev** with the identifier `io.livekitcpp.meet.dev`
and minimum API level 26.

### ARM64 Release APK

Use the ARM64 environment above and a separate build directory. The Release
app is **Qt LiveKit Meet** (`io.livekitcpp.meet`). It can coexist with **Meet Dev**
and has its own permissions and app data. The preset builds an unsigned APK.
The version name comes from `VERSION.txt`. Increase `MEET_ANDROID_VERSION_CODE`
for subsequent releases, for example with `-DMEET_ANDROID_VERSION_CODE=304`
at configure time. The default is 303.

```sh
cmake --preset android-arm64-release
cmake --build --preset android-arm64-release-apk --parallel
dir=out/build/android-arm64-release/android-build
tools="$ANDROID_SDK_ROOT/build-tools/35.0.0"
"$tools/zipalign" -c -P 16 4 "$dir/qt_livekit_meet.apk"
```

To create an installable copy, set `MEET_KEYSTORE` to a keystore outside the
repository and `MEET_KEY_ALIAS` to its signing alias. Enter passwords at the
prompt. Keep the original unsigned APK and use a separate key for internal
tests. Switching from a test key to an unrelated distribution key requires
uninstalling the test copy first, which clears its local data.

```sh
"$tools/apksigner" sign --ks "$MEET_KEYSTORE" --ks-key-alias "$MEET_KEY_ALIAS" \
  --out "$dir/meet-signed.apk" "$dir/qt_livekit_meet.apk"
"$tools/apksigner" verify --verbose --print-certs "$dir/meet-signed.apk"
"$tools/zipalign" -c -P 16 4 "$dir/meet-signed.apk"
python3 tests/check_android_apk.py "$dir/meet-signed.apk"
adb -s "$ANDROID_SERIAL" install "$dir/meet-signed.apk"
```

Both Release presets check ELF load segments in every native library and the
ZIP placement of uncompressed libraries. A failure lists the affected libraries.
Use a [Qt Android kit with 16 KiB support](https://www.qt.io/blog/android-15-and-16-support)
and rebuild any incompatible native dependencies. For the emulator, select the
x86_64 paths and use `android-x64-release` and `android-x64-release-apk`.
Pass `--abi x86_64` to the checker for this APK.

For a single GitHub Release download for ARM64 phones, attach the verified
signed ARM64 APK. Keep its signing key backed up outside the repository so
later builds can update existing installs. Only publish the APK and its
checksum, never the signing files.

## Apple offline previews

On macOS install Xcode and matching Qt for macOS and iOS kits. Set
`TEAM_ID` to the signing team for a physical device. Select a bundle
identifier available to that team in Xcode. The preset targets iOS 16+
on iPhone and iPad.

```sh
export QT_HOST_PATH="$HOME/Qt/6.8.3/macos"
export QT_IOS_ROOT="$HOME/Qt/6.8.3/ios"

# macOS with Ninja
cmake --preset macos-preview
cmake --build --preset macos-preview
ctest --test-dir out/build/macos-preview --output-on-failure

# Qt 6.8 x86_64 simulator (Rosetta on Apple Silicon)
cmake --preset ios-simulator-preview
cmake --build --preset ios-simulator-preview

# Signed device build
cmake --preset ios-preview -DCMAKE_XCODE_ATTRIBUTE_DEVELOPMENT_TEAM="$TEAM_ID"
cmake --build --preset ios-preview
open out/build/ios-preview/QtLiveKitMeet.xcodeproj
```

The Apple offline previews workflow packages the macOS app, the simulator app
and an unsigned arm64 device IPA. The IPA requires signing for installation on an
iPhone. The simulator uses its own build. All three previews use
`MEET_WITH_LIVEKIT=OFF`. For live meetings follow the
[Apple client build instructions](BUILDING.md#apple). Allow local network
access for a LAN server. Use the server's LAN address on the phone.
