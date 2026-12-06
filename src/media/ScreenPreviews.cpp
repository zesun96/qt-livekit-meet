#include "ScreenPreviews.h"
#include <chrono>
#include <condition_variable>
#include <mutex>
#ifdef MEET_WITH_LIVEKIT
#include <media_capture/screen_capture.h>
#ifdef Q_OS_WIN
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#endif

struct ScreenPreviews::Worker final : QObject {
    explicit Worker(ScreenPreviews* value) : owner(value) {}

    VideoPixels snapshot(const QString& id, quint64 generation) {
#ifdef MEET_WITH_LIVEKIT
#ifdef Q_OS_WIN
        if (id.startsWith("window:")) {
            bool valid = false;
            const auto handle = id.mid(7).toULongLong(&valid);
            const auto window = reinterpret_cast<HWND>(static_cast<uintptr_t>(handle));
            if (!valid || !IsWindow(window) || IsIconic(window) || IsHungAppWindow(window)) return {};
        }
#endif
        struct Result {
            std::atomic_bool received{false};
            std::mutex mutex;
            std::condition_variable condition;
            VideoPixels pixels;
        };
        auto result = std::make_shared<Result>();
        media_capture::ScreenCaptureConfig config;
        config.source_id = id.toStdString();
        config.frames_per_second = 5;
        config.include_cursor = false;
        auto capture = media_capture::CreateScreenCapture(config,
            [this, generation, result](const media_capture::ScreenFrameView& view) {
                if (!view.data || owner->m_generation != generation || result->received.exchange(true)) return;
                auto pixels = thumbnailBgra({view.data, size_t(view.row_stride_bytes) * view.height},
                                             view.width, view.height, view.row_stride_bytes);
                {
                    std::lock_guard lock(result->mutex);
                    result->pixels = std::move(pixels);
                }
                result->condition.notify_one();
            });
        if (!capture || !capture->Start()) return {};
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(1800);
        VideoPixels pixels;
        {
            std::unique_lock lock(result->mutex);
            while (result->pixels.rgba.isEmpty() && owner->m_generation == generation &&
                   std::chrono::steady_clock::now() < deadline) {
                // A cancellation never waits for a source that has stopped producing frames.
                result->condition.wait_for(lock, std::chrono::milliseconds(40));
            }
            pixels = std::move(result->pixels);
        }
        // Stop joins backend callbacks, so it must run here, outside the callback.
        capture->Stop();
        return pixels;
#else
        Q_UNUSED(id); Q_UNUSED(generation);
        return {};
#endif
    }
    void load(const QStringList& ids, quint64 generation) {
        for (const auto& id : ids) {
            if (owner->m_generation != generation) return;
            VideoPixels pixels;
            try { pixels = snapshot(id, generation); } catch (...) { /* Keep other sources usable. */ }
            QMetaObject::invokeMethod(owner, [session = owner, generation, id, pixels = std::move(pixels)]() mutable {
                if (session->m_generation != generation) return;
                const bool ready = !pixels.rgba.isEmpty();
                if (ready) session->m_frames.put(id, std::move(pixels));
                session->m_states.insert(id, ready ? "ready" : "unavailable");
                emit session->changed();
            }, Qt::QueuedConnection);
        }
    }
    ScreenPreviews* owner;
};

ScreenPreviews::ScreenPreviews(QObject* parent) : QObject(parent), m_worker(new Worker(this)) {
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    m_thread.start();
}
ScreenPreviews::~ScreenPreviews() {
    ++m_generation;
    QMetaObject::invokeMethod(m_worker, [] {}, Qt::BlockingQueuedConnection);
    m_thread.quit();
    m_thread.wait();
}
void ScreenPreviews::request(const QStringList& sources) {
    QStringList ids;
    for (const auto& source : sources) {
        if (!source.isEmpty() && !ids.contains(source)) ids.append(source);
        if (ids.size() == MaxSources) break;
    }
    if (ids == m_requested) return;
    const auto generation = ++m_generation;
    QVariantMap states;
    QStringList pending;
    for (const auto& id : ids) {
        const auto state = m_states.value(id).toString();
        states.insert(id, state == "ready" || state == "unavailable" ? state : "loading");
        if (states.value(id) == "loading") pending.append(id);
    }
    for (const auto& id : m_requested) {
        if (!ids.contains(id)) m_frames.remove(id);
    }
    m_requested = ids;
    m_states = states;
    emit changed();
    QMetaObject::invokeMethod(m_worker, [this, pending, generation] { m_worker->load(pending, generation); }, Qt::QueuedConnection);
}
void ScreenPreviews::clear() {
    ++m_generation;
    m_requested.clear();
    m_states.clear();
    m_frames.clear();
    emit changed();
}
