#pragma once
#include "VideoFrames.h"
#include <QPointer>
#include <QQuickPaintedItem>
#include <QTimer>

class VideoView : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(VideoFrames* frames READ frames WRITE setFrames NOTIFY sourceChanged)
    Q_PROPERTY(QString track READ track WRITE setTrack NOTIFY sourceChanged)
    Q_PROPERTY(bool mirrored READ mirrored WRITE setMirrored NOTIFY sourceChanged)
    Q_PROPERTY(bool hasFrame READ hasFrame NOTIFY hasFrameChanged)
public:
    explicit VideoView(QQuickItem* parent = nullptr);
    VideoFrames* frames() const { return m_frames; }
    QString track() const { return m_track; }
    bool mirrored() const { return m_mirrored; }
    bool hasFrame() const { return bool(m_pixels); }
    void setFrames(VideoFrames* frames);
    void setTrack(const QString& track);
    void setMirrored(bool mirrored);
    void paint(QPainter* painter) override;
signals:
    void sourceChanged();
    void hasFrameChanged();
private:
    void refresh();
    QPointer<VideoFrames> m_frames;
    QString m_track;
    bool m_mirrored = false;
    std::shared_ptr<const VideoPixels> m_pixels;
    QTimer m_timer;
};
