#pragma once

#include <QVariantList>

struct DeviceRoute {
    QString target;
    bool lostSelection = false;
};

// The system-default entry has no physical ID. Never open a different input
// automatically after the user has explicitly pinned a device.
inline DeviceRoute deviceRoute(const QVariantList& devices, const QString& selected) {
    QString fallback;
    for (const auto& entry : devices) {
        const auto device = entry.toMap();
        const auto id = device.value("id").toString();
        if (id.isEmpty()) continue;
        if (id == selected) return {id, false};
        if (fallback.isEmpty() || device.value("default").toBool()) fallback = id;
    }
    return {fallback, !selected.isEmpty()};
}
