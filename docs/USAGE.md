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
| Camera | Toggle video. Its arrow selects the device, resolution and frame rate where supported. |
| Share screen | Choose a source, or stop the current share. |
| Chat | Open or close chat; the badge shows unread messages. |
| Leave | Leave the meeting, or exit offline preview. |

Buttons use icons and state colors; hover for their labels. Publishing controls
follow the participant's token permissions.

## Desktop layout and devices

**Grid** fits up to 81 participants per page. Use the arrows to change pages.
**Speaker** follows the active speaker and keeps the last speaker in view during pauses.
A shared screen takes priority until sharing ends.

During a meeting, the app checks connected devices every two seconds. When a selected
camera or explicitly selected microphone disappears, publishing stops. Select the device
and turn it on again after reconnecting. System-default audio follows routing changes.
The frame rate menu shows the rates for the selected resolution. Changing modes restarts
the video track and attempts to restore the prior settings if the new mode fails.

## Screen sharing

On Wayland, **Share screen** opens the system picker. Confirm a screen or window to start
sharing. Cancel in the picker or click the stop button to dismiss the request.

On Windows and X11, the picker separates screens and windows. Visible entries load local snapshot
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

## Connection and RTC statistics

Click the connection button at the top right for room state, connection quality,
upload/download media bitrate, participant and track counts, and room SID. Signal
bars show the server's participant quality rating: four for excellent, three for
good, one for poor, none for lost; gray bars mean unknown. Room quality is the
local participant's rating.

On larger tiles, the signal button opens RTC diagnostics. The panel
shows identity and SID, track publication/subscription state, codec, bitrate,
RTT, jitter, packet/byte counters, and receive packet loss. Video includes
resolution, frame rate, frame/drop counters, NACK/PLI/FIR, codec implementation,
and quality limitation; audio includes level and concealed samples. **Copy**
copies the participant report as plain text.

Statistics update once per second. Local tracks describe uploads to the server;
remote tracks describe downloads from the server to this client, not the remote
device's complete connection. Bitrate is the sum of sampled media RTP byte
deltas, including simulcast streams; it excludes signaling, data, transport
overhead, and available-link capacity. Receive loss uses packet deltas for the
sample interval. Other counters are cumulative for each RTP stream. Sender loss
is unavailable because the SDK snapshot does not expose remote loss counts.

An em dash indicates missing statistics or a rate awaiting a second sample.
Unsubscribed tracks have no received RTC statistics. No active tracks means zero
media bitrate. Leaving, reconnecting, and stream removal clear rate history;
offline preview does not generate network measurements.

[Room panel](images/room-statistics.png) · [Participant diagnostics](images/participant-statistics.png)
(offline UI fixtures).

## Help and versions

Open **Help > About Qt LiveKit Meet**, or press **F1**, for application and
primary dependency versions. Windows file properties contain the same application
version; Windows uses the four-part file form, such as `0.0.1.0`.

| Option | Purpose |
| --- | --- |
| `--help`, `-h` | Show options and dependency versions. |
| `--version`, `-v` | Print the application version. |
| `--dependency-versions` | Print application and dependency versions. |
| `--mobile` | Open the [phone layout](MOBILE.md) on desktop. Combine with `--preview` for the offline room. |
| `--preview` | Open the offline meeting layout without a server or device capture. |
| `--smoke-test` | Run UI checks and exit; intended for development. |
