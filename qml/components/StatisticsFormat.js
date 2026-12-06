.pragma library

function number(value, suffix, digits) {
    return typeof value === "number" && isFinite(value)
        ? value.toFixed(digits === undefined ? 0 : digits) + (suffix || "") : "—"
}

function bitrate(value) {
    if (typeof value !== "number" || !isFinite(value)) return "—"
    return value >= 1000000 ? number(value / 1000000, " Mbps", 2) : number(value / 1000, " kbps", 1)
}

function report(tracks) {
    if (!tracks || tracks.length === 0) return qsTr("No published media tracks.")
    return tracks.map(function(track) {
        let lines = [track.source + " · " + track.kind + " · "
                     + (track.direction === "send" ? qsTr("Upload") : qsTr("Download")) + " · " + track.status,
                     "Track SID: " + track.sid]
        if (!track.streams || track.streams.length === 0) lines.push(qsTr("RTC statistics unavailable."))
        else track.streams.forEach(function(stream) {
            lines.push("", "RTP: " + stream.id + (stream.rid ? " / RID: " + stream.rid : ""),
                       qsTr("Codec: ") + (stream.codec || "—"),
                       qsTr("Bitrate: ") + bitrate(stream.bitrateBps),
                       qsTr("RTT: ") + number(stream.rttMs, " ms", 1)
                       + "    " + qsTr("Jitter: ") + number(stream.jitterMs, " ms", 1),
                       qsTr("Packets: ") + number(stream.packets) + "    " + qsTr("Bytes: ") + number(stream.bytes))
            if (track.direction === "receive")
                lines.push(qsTr("Packets lost: ") + number(stream.packetsLost)
                           + "    " + qsTr("Interval loss: ") + number(stream.lossPercent, "%", 2))
            if (track.kind === "video")
                lines.push(qsTr("Resolution: ") + (stream.resolution || "—") + "    FPS: " + number(stream.fps, "", 1),
                           qsTr("Frames: ") + number(stream.frames) + "    " + qsTr("Dropped: ") + number(stream.framesDropped),
                           "NACK: " + number(stream.nack) + "    PLI: " + number(stream.pli) + "    FIR: " + number(stream.fir),
                           qsTr("Quality limitation: ") + (stream.limitation || "—"))
            else lines.push(qsTr("Audio level: ") + number(stream.audioLevel, "", 3),
                            qsTr("Concealed samples: ") + number(stream.concealedSamples))
            lines.push(qsTr("Implementation: ") + (stream.implementation || "—"))
        })
        return lines.join("\n")
    }).join("\n\n────────────────────────\n\n")
}
