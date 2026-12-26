#pragma once

#include <QList>
#include <QString>
#include <QVariantList>
#include <algorithm>

struct CameraSetting {
    int width = 1280;
    int height = 720;
    int fps = 30;
    bool operator==(const CameraSetting&) const = default;
    QString resolution() const { return QString::number(width) + "x" + QString::number(height); }
};

struct CameraModes {
    QList<CameraSetting> modes;
    bool operator==(const CameraModes&) const = default;

    void add(CameraSetting mode) {
        if (mode.width > 0 && mode.width <= 4096 && mode.height > 0 && mode.height <= 4096 &&
            mode.fps > 0 && mode.fps <= 240 && !modes.contains(mode)) modes.append(mode);
    }

    CameraSetting preferred(CameraSetting target = {}) const {
        if (modes.isEmpty()) return {};
        const auto score = [target](CameraSetting mode) {
            return 1000 * (std::abs(mode.width - target.width) + std::abs(mode.height - target.height))
                + std::abs(mode.fps - target.fps);
        };
        return *std::min_element(modes.begin(), modes.end(), [&](auto a, auto b) { return score(a) < score(b); });
    }

    QVariantList choices(const QString& resolution = {}) const {
        QVariantList result;
        for (const auto& mode : modes) {
            if (!resolution.isEmpty() && resolution != mode.resolution()) continue;
            const auto id = resolution.isEmpty() ? mode.resolution() : QString::number(mode.fps);
            QVariantMap choice{{"id", id}, {"label", resolution.isEmpty()
                ? QString(id).replace("x", " × ") : id + " FPS"}};
            if (!result.contains(choice)) result.append(choice);
        }
        return result;
    }
};
