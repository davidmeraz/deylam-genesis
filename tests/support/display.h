#pragma once
#include <QByteArray>

namespace deylam {
inline void configureTestDisplay() {
    // Hyprland can suspend a covered Wayland surface while the test opens dialogs.
    // Prefer XWayland for graphical tests, respecting an explicitly selected backend.
    const auto platforms = qgetenv("QT_QPA_PLATFORM");
    if (!qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE") &&
        !qEnvironmentVariableIsEmpty("DISPLAY") && (platforms.isEmpty() || platforms == "wayland;xcb"))
        qputenv("QT_QPA_PLATFORM", "xcb;wayland");
}
} // namespace deylam
