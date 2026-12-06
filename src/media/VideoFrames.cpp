#include "VideoFrames.h"
#include <QMutexLocker>
#include <algorithm>

namespace {
bool validSize(int w, int h, int rotation) {
    return w > 0 && h > 0 && w <= 4096 && h <= 4096 &&
           (rotation == 0 || rotation == 90 || rotation == 180 || rotation == 270);
}
bool validPlane(size_t size, VideoPlane plane, size_t columns, size_t rows) {
    if (!rows || plane.offset > size || plane.stride < columns || !plane.stride) return false;
    const auto remaining = size - plane.offset;
    return columns <= remaining && rows - 1 <= (remaining - columns) / plane.stride;
}
unsigned char clamp(int value) { return static_cast<unsigned char>(std::clamp(value, 0, 255)); }
}
VideoPixels convertBgra(std::span<const unsigned char> data, int w, int h, size_t stride, int rotation) {
    if (!validSize(w, h, rotation) || !validPlane(data.size(), {0, stride}, size_t(w) * 4, h)) return {};
    VideoPixels result{w, h, rotation, QByteArray(qsizetype(w) * h * 4, Qt::Uninitialized)};
    auto* out = reinterpret_cast<unsigned char*>(result.rgba.data());
    for (int y = 0; y < h; ++y) {
        const auto* in = data.data() + size_t(y) * stride;
        for (int x = 0; x < w; ++x) {
            *out++ = in[2]; *out++ = in[1]; *out++ = in[0]; *out++ = 255;
            in += 4;
        }
    }
    return result;
}
VideoPixels convertI420(std::span<const unsigned char> data, int w, int h,
                        const std::array<VideoPlane, 3>& planes, int rotation) {
    if (!validSize(w, h, rotation) || !validPlane(data.size(), planes[0], w, h) ||
        !validPlane(data.size(), planes[1], (w + 1) / 2, (h + 1) / 2) ||
        !validPlane(data.size(), planes[2], (w + 1) / 2, (h + 1) / 2)) return {};
    VideoPixels result{w, h, rotation, QByteArray(qsizetype(w) * h * 4, Qt::Uninitialized)};
    auto* out = reinterpret_cast<unsigned char*>(result.rgba.data());
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const int luma = int(data[planes[0].offset + size_t(y) * planes[0].stride + x]) - 16;
            const int u = int(data[planes[1].offset + size_t(y / 2) * planes[1].stride + x / 2]) - 128;
            const int v = int(data[planes[2].offset + size_t(y / 2) * planes[2].stride + x / 2]) - 128;
            *out++ = clamp((298 * luma + 409 * v + 128) >> 8);
            *out++ = clamp((298 * luma - 100 * u - 208 * v + 128) >> 8);
            *out++ = clamp((298 * luma + 516 * u + 128) >> 8);
            *out++ = 255;
        }
    }
    return result;
}
VideoPixels thumbnailBgra(std::span<const unsigned char> data, int w, int h, size_t stride) {
    if (w <= 0 || h <= 0 || w > 32768 || h > 32768 ||
        !validPlane(data.size(), {0, stride}, size_t(w) * 4, h)) return {};
    const double scale = std::min({1.0, 320.0 / w, 180.0 / h});
    const int width = std::max(1, int(w * scale)), height = std::max(1, int(h * scale));
    VideoPixels result{width, height, 0, QByteArray(width * height * 4, Qt::Uninitialized)};
    auto* out = reinterpret_cast<unsigned char*>(result.rgba.data());
    for (int y = 0; y < height; ++y) {
        const double sy = std::clamp((y + 0.5) * h / height - 0.5, 0.0, double(h - 1));
        const int y0 = int(sy), y1 = std::min(y0 + 1, h - 1);
        const double fy = sy - y0;
        for (int x = 0; x < width; ++x) {
            const double sx = std::clamp((x + 0.5) * w / width - 0.5, 0.0, double(w - 1));
            const int x0 = int(sx), x1 = std::min(x0 + 1, w - 1);
            const double fx = sx - x0;
            for (int channel : {2, 1, 0}) {
                const double top = data[size_t(y0) * stride + x0 * 4 + channel] * (1 - fx) +
                                   data[size_t(y0) * stride + x1 * 4 + channel] * fx;
                const double bottom = data[size_t(y1) * stride + x0 * 4 + channel] * (1 - fx) +
                                      data[size_t(y1) * stride + x1 * 4 + channel] * fx;
                *out++ = static_cast<unsigned char>(top * (1 - fy) + bottom * fy + 0.5);
            }
            *out++ = 255;
        }
    }
    return result;
}
void VideoFrames::put(const QString& track, VideoPixels pixels) {
    if (track.isEmpty() || pixels.rgba.isEmpty()) return;
    auto frame = std::make_shared<const VideoPixels>(std::move(pixels));
    QMutexLocker lock(&m_mutex);
    m_frames.insert(track, std::move(frame));
}
std::shared_ptr<const VideoPixels> VideoFrames::get(const QString& track) const {
    QMutexLocker lock(&m_mutex);
    return m_frames.value(track);
}
void VideoFrames::remove(const QString& track) {
    QMutexLocker lock(&m_mutex);
    m_frames.remove(track);
}
void VideoFrames::clear() {
    QMutexLocker lock(&m_mutex);
    m_frames.clear();
}
