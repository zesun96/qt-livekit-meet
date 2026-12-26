# Changelog

## 0.3.0

- Switch between a paged 9 by 9 desktop grid and an active speaker view.
- Select camera resolution and frame rate on Windows and Linux. Refresh device lists
  when hardware changes and stop capture when a selected input disappears.
- Select a desktop or window using the system picker on Wayland.
- Show a meeting notification on Android and support background meeting audio.
- Add experimental native macOS and iOS clients, with background audio and a local
  meeting reminder on iOS.
- Build release packages with LiveKit Client C++ 0.9.0 and include the Windows
  offscreen platform plugin for automated tests.

## 0.2.2

- Add a phone layout with Android camera preview, microphone and camera controls,
  camera switching, speaker and grid views, chat and live track statistics.
- Build Android Release APKs with LiveKit Client C++ 0.8.1 and check the packaged
  native libraries for 16 KiB page alignment. The release APK uses a separate
  application ID from Meet Dev.
- Support offline mobile previews on desktop and provide an iOS preview preset.
- Explain when a room token permits reading chat only. Refresh mobile track
  diagnostics while the panel is open.

## 0.2.1

- Windows x64 and Ubuntu 26.10 x86-64 packages include LiveKit Client C++ 0.8.0.
  The SDK resolves the current track ID when a participant republishes a track
  and isolates WebSocket logging across rooms.
- The Linux package uses media-capture revision `a7f173b` to select a raw V4L2
  camera format, avoiding corrupted video on cameras that default to MJPEG
  and also support raw capture.

## 0.2.0

- Room statistics dropdown with connection state, signal quality, upload/download
  media bitrate, participant counts, track counts, and room SID.
- Participant signal indicators and copyable RTC diagnostics for local uploads
  and subscribed remote streams, including codecs, bitrate, RTT, jitter,
  receive packet loss, video dimensions/frame rates, and audio counters.
- Per-stream bitrate and receive loss sampling with history reset on reconnect
  and stream removal; unavailable measurements are shown explicitly.
- Room statistics use the same participant identity rules as the meeting grid.

## 0.0.1

- Join LiveKit meetings using a server URL and participant token.
- Microphone, camera, speaker selection, remote video and audio playback.
- Screen and window sharing with local thumbnail previews.
- Meeting chat, unread indicators, and compact meeting controls.
- Application logo and Windows executable/window icons.
- Help / About and command-line application/dependency version information.

The application version is maintained in `VERSION.txt` using `MAJOR.MINOR.PATCH`.
Update that file and this changelog for the next release; CMake generates the
application version and Windows version resources from the same value.
