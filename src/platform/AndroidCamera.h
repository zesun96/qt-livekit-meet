#pragma once

#include <media_capture/camera_device.h>
#include <media_capture/camera_frame.h>
#include <atomic>
#include <string>

namespace AndroidCamera {
// Camera2 reports sensor orientation relative to the device's natural display.
// Only the GUI thread queries Android. Both camera callbacks read the same angle.
inline std::atomic<int> displayDegrees{0};

inline int rotation(const media_capture::CameraFrameView& view) {
    const int screen = displayDegrees.load(std::memory_order_relaxed);
    return (360 + view.rotation_degrees + (view.mirrored ? screen : -screen)) % 360;
}

inline std::string preferredDevice() {
    const auto devices = media_capture::EnumerateCameraDevices();
    for (const auto& device : devices) {
        if (device.label.starts_with("Front camera ")) return device.id;
    }
    return devices.empty() ? std::string{} : devices.front().id;
}
}
