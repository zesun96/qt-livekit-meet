#pragma once

#include <QHash>
#include <QSet>
#include <QString>
#include <optional>

// Worker-owned counter history. Stream IDs are scoped by track SID.
class RtcStatistics {
public:
    struct Counters {
        double timestampMs = 0;
        quint64 bytes = 0;
        quint64 packets = 0;
        qint64 lost = 0;
    };
    struct Rates {
        std::optional<double> bitrateBps;
        std::optional<double> lossPercent;
    };
    void beginSample() { m_seen.clear(); }
    Rates sample(const QString& track, const QString& stream, const Counters& counters, bool receiving);
    void endSample();
    void reset() { m_previous.clear(); m_seen.clear(); }
private:
    QHash<QString, QHash<QString, Counters>> m_previous;
    QHash<QString, QSet<QString>> m_seen;
};
