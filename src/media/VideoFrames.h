#pragma once

#include <QByteArray>
#include <QHash>
#include <QMutex>
#include <QObject>
#include <QString>
#include <array>
#include <memory>
#include <span>

struct VideoPixels {
    int width = 0;
    int height = 0;
    int rotation = 0;
    QByteArray rgba;
};
struct VideoPlane { size_t offset = 0; size_t stride = 0; };

// All returned pixels own their storage. Invalid layouts produce an empty frame.
VideoPixels convertBgra(std::span<const unsigned char> data, int width, int height,
                        size_t stride, int rotation = 0);
// Resample directly from a full-size capture into a bounded, aspect-fit snapshot.
VideoPixels thumbnailBgra(std::span<const unsigned char> data, int width, int height, size_t stride);
VideoPixels convertI420(std::span<const unsigned char> data, int width, int height,
                        const std::array<VideoPlane, 3>& planes, int rotation = 0);

// One latest frame per live track; GUI polling never queues frame notifications.
class VideoFrames final : public QObject {
    Q_OBJECT
public:
    explicit VideoFrames(QObject* parent = nullptr) : QObject(parent) {}
    void put(const QString& track, VideoPixels pixels);
    std::shared_ptr<const VideoPixels> get(const QString& track) const;
    void remove(const QString& track);
    void clear();
private:
    mutable QMutex m_mutex;
    QHash<QString, std::shared_ptr<const VideoPixels>> m_frames;
};
