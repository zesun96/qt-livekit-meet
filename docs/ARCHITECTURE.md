# Architecture and versioning

[Project](../README.md) | [简体中文](zh/ARCHITECTURE.md)

## Components

| Component | Responsibility |
| --- | --- |
| QML pages and components | Join form, meeting layout, media controls, and dialogs. |
| `qml/mobile`, `MobileActions` | Phone layouts, offline fixtures, permission prompts and camera preview. |
| `MeetingController` | Expose meeting state and operations to QML. |
| `LiveKitSession` | Own the SDK room, publications, subscriptions, and devices. |
| `ParticipantModel`, `ChatModel` | Present participant snapshots and message history. |
| `VideoFrames`, `VideoView` | Store immutable latest frames and render them in Qt Quick. |
| `ScreenPreviews` | Capture bounded local snapshots for visible picker entries. |
| `ApplicationInfo` | Report the application and selected dependency versions. |

## Threads and media

SDK room and device operations run on a worker thread. Queued updates carry a
generation number so leaving invalidates old results. An active
SDK connection call finishes before teardown; shutdown waits for cleanup.

Camera capture feeds one SDK video source and the local preview. Active screen
sharing uses the same arrangement. Remote streams have capacity one, and
`VideoFrames` retains only the latest frame per track. Qt polls every 33 ms and
renders RGBA frames through `QQuickPaintedItem`.

Picker thumbnails use a separate worker and sequential one-frame captures from
`media-capture`. They are resized to at most 320×180, never published, and bounded
to the visible request set. Cancellation invalidates late callbacks; closing the
picker clears its frames. No thumbnail cache is written to disk.

On Windows, a build-time GDI adapter removes ScreenCaptureLite's persistent
animation-setting write. Native Unicode captions supply window titles. During
sharing, source availability is checked every 500 ms.

## Statistics

The room worker samples RTP counters once per second. `RtcStatistics` keeps
history by track SID and RTP ID, computes bitrate and receive loss, and drops
missing streams. Reconnection and cleanup reset history. Local track snapshots
and remote subscription snapshots become value-only QVariant maps; SDK objects
remain on the worker. Participant quality comes from the server rating.

## Versioning

`VERSION.txt` contains the application's `MAJOR.MINOR.PATCH`. CMake generates
`BuildVersions.h` and Windows `VERSIONINFO`; startup sets Qt's application version
from that generated value. About, the window title, CLI output, and executable
properties therefore use the same version.

For a release, update `VERSION.txt` and [CHANGELOG.md](../CHANGELOG.md), rebuild,
and run the relevant tests. Application versioning is independent of dependency
versions and the QML module's import version.

Qt and LiveKit provide runtime versions. CMake reads media-capture and CameraCapture
versions from the selected targets, ScreenCaptureLite from its source metadata,
and WebRTC from the selected SDK's version manifest. Missing metadata is displayed
as **Version not reported**; SDK-disabled builds show **Not enabled**. The report
covers these primary dependencies, not a complete manifest of the SDK's bundled libraries.
