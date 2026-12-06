#include "RtcStatistics.h"
#include <algorithm>
#include <cmath>

RtcStatistics::Rates RtcStatistics::sample(const QString& track, const QString& stream,
                                          const Counters& current, bool receiving) {
    Rates rates;
    if (track.isEmpty() || stream.isEmpty() || !std::isfinite(current.timestampMs) || current.timestampMs <= 0)
        return rates;
    m_seen[track].insert(stream);
    auto& streams = m_previous[track];
    const auto it = streams.constFind(stream);
    if (it != streams.cend() && current.timestampMs > it->timestampMs &&
        current.bytes >= it->bytes && current.packets >= it->packets) {
        rates.bitrateBps = double(current.bytes - it->bytes) * 8000.0 / (current.timestampMs - it->timestampMs);
        // Receive packet loss is an interval rate. Sender reports do not expose
        // remote packetsLost in the normalized SDK snapshot.
        if (receiving && current.lost >= it->lost) {
            const auto lost = double(current.lost) - double(it->lost);
            const auto total = double(current.packets - it->packets) + lost;
            if (total > 0) rates.lossPercent = std::clamp(lost * 100.0 / total, 0.0, 100.0);
        }
    }
    // A repeated report must not replace a valid baseline with a new counter.
    if (it == streams.cend() || current.timestampMs != it->timestampMs) streams.insert(stream, current);
    return rates;
}

void RtcStatistics::endSample() {
    for (auto track = m_previous.begin(); track != m_previous.end();) {
        const auto seen = m_seen.value(track.key());
        for (auto stream = track->begin(); stream != track->end();) {
            if (!seen.contains(stream.key())) stream = track->erase(stream);
            else ++stream;
        }
        if (track->isEmpty()) track = m_previous.erase(track);
        else ++track;
    }
}
