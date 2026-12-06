# Usage

[Project](../README.md) | [简体中文](zh/USAGE.md)

## Joining a meeting

Enter a LiveKit server URL and a participant token. The room, identity, display
name, and permissions come from the token/server. Base HTTP(S) and WS(S) URLs
are normalized to the SDK's HTTP(S) `/rtc` endpoint. Tokens are not saved, and
the input is cleared when joining.

The microphone and camera start off. Remote meeting audio is enabled by default.

## Meeting controls

| Control | Action |
| --- | --- |
| Microphone | Toggle the microphone. Its arrow selects input/output devices and toggles meeting audio. |
| Camera | Toggle video. Its arrow selects a camera. |
| Share screen | Choose a source, or stop the current share. |
| Chat | Open or close chat; the badge shows unread messages. |
| Leave | Leave the meeting, or exit offline preview. |

Buttons use icons and state colors; hover for their labels. Publishing controls
follow the participant's token permissions.

## Screen sharing

The picker separates screens and windows. Visible entries load local snapshot
thumbnails; **Refresh** updates the source list and previews. Minimized or
inaccessible windows may not provide a preview. Closing the picker cancels
pending captures and clears its images.

Select a source and click **Share** to publish it. Previews alone do not create
LiveKit tracks. Shared content occupies the main stage, with camera tiles below.
When several participants share, use the presenter selector to choose a stream.

Sharing currently includes video only, requests 10 fps at 2.5 Mbps, and supports
dimensions up to 4096 pixels per side. Stop sharing before switching sources.
Closing the source window or leaving the meeting stops publication.

## Chat

Enter sends a message; Shift+Enter inserts a newline. Failed sends retain the
draft. Sending requires `canPublishData`; read-only participants can receive.
Messages are limited to 8 KiB and the latest 500 are retained in memory until
leaving or a room failure.

Outgoing messages use `lk.chat` text streams. Incoming text streams and legacy
`ChatMessage` packets are supported, including legacy edits and deletions.
The UI does not provide message editing, attachments, or persistent history.

## Help and versions

Open **Help > About Qt LiveKit Meet**, or press **F1**, for application and
primary dependency versions. Windows file properties contain the same application
version; Windows uses the four-part file form, such as `0.0.1.0`.

| Option | Purpose |
| --- | --- |
| `--help`, `-h` | Show options and dependency versions. |
| `--version`, `-v` | Print the application version. |
| `--dependency-versions` | Print application and dependency versions. |
| `--preview` | Open the offline meeting layout without a server or device capture. |
| `--smoke-test` | Run UI checks and exit; intended for development. |
