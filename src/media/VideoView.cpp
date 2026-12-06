#include "VideoView.h"
#include <QImage>
#include <QPainter>
#include <QPainterPath>

VideoView::VideoView(QQuickItem* parent) : QQuickPaintedItem(parent) {
    m_timer.setInterval(33);
    connect(&m_timer, &QTimer::timeout, this, &VideoView::refresh);
    m_timer.start();
}
void VideoView::setFrames(VideoFrames* frames) {
    if (m_frames == frames) return;
    m_frames = frames;
    refresh();
    emit sourceChanged();
}
void VideoView::setTrack(const QString& track) {
    if (m_track == track) return;
    m_track = track;
    refresh();
    emit sourceChanged();
}
void VideoView::setMirrored(bool mirrored) {
    if (m_mirrored == mirrored) return;
    m_mirrored = mirrored;
    update();
    emit sourceChanged();
}
void VideoView::refresh() {
    auto pixels = m_frames ? m_frames->get(m_track) : nullptr;
    if (pixels == m_pixels) return;
    const bool hadFrame = hasFrame();
    m_pixels = std::move(pixels);
    if (hadFrame != hasFrame()) emit hasFrameChanged();
    update();
}
void VideoView::paint(QPainter* painter) {
    if (!m_pixels) return;
    const auto& p = *m_pixels;
    QImage image(reinterpret_cast<const uchar*>(p.rgba.constData()), p.width, p.height,
                 p.width * 4, QImage::Format_RGBA8888);
    const bool rotated = p.rotation == 90 || p.rotation == 270;
    const qreal scale = std::min(width() / (rotated ? p.height : p.width),
                                 height() / (rotated ? p.width : p.height));
    QPainterPath clip;
    clip.addRoundedRect(boundingRect(), 16, 16);
    painter->setClipPath(clip);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->translate(width() / 2, height() / 2);
    painter->scale(m_mirrored ? -scale : scale, scale);
    painter->rotate(p.rotation);
    painter->drawImage(QPointF(-p.width / 2.0, -p.height / 2.0), image);
}
