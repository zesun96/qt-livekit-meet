#pragma once

#include "VideoFrames.h"
#include <QThread>
#include <QStringList>
#include <QVariantMap>
#include <atomic>

// Local snapshots only. No room, publication, or SDK video source is involved.
class ScreenPreviews final : public QObject {
    Q_OBJECT
public:
    explicit ScreenPreviews(QObject* parent = nullptr);
    ~ScreenPreviews() override;
    VideoFrames* frames() { return &m_frames; }
    QVariantMap states() const { return m_states; }
    void request(const QStringList& sources);
    void clear();
    static constexpr int MaxSources = 12;
signals:
    void changed();
private:
    struct Worker;
    VideoFrames m_frames;
    QVariantMap m_states;
    QStringList m_requested;
    std::atomic<quint64> m_generation{0};
    Worker* m_worker;
    QThread m_thread;
};
