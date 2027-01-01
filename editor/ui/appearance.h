#pragma once
#include "ui/theme.h"
#include <QApplication>
#include <QFile>
#include <QPalette>

namespace deylam {
// Resolve both variants from the same stylesheet so spacing stays identical.
inline bool applyTheme(bool light) {
    QFile file(":/assets/theme.qss");
    if (!file.open(QFile::ReadOnly))
        return false;
    QString css = QString::fromUtf8(file.readAll());
    struct Tone { const char *name, *night, *dawn; };
    static constexpr Tone tones[] = {
        // Shared Deylam surfaces and interaction colours.
        {"@hubWindow@", "#111113", "#ecedef"},
        {"@hubSurface@", "#191919", "#f7f7f8"},
        {"@hubEdge@", "#2a2a2d", "#d4d5d8"},
        {"@hubCard@", "#202022", "#ffffff"},
        {"@hubButton@", "#242427", "#f0f0f2"},
        {"@hubBorder@", "#3a3a3e", "#c6c7cd"},
        {"@hubHover@", "#323237", "#e2e5ea"},
        {"@hubOutline@", "#5a5a62", "#8c9099"},
        {"@hubText@", "#e6e6e6", "#202022"},
        {"@hubTitle@", "#f0f0f0", "#111113"},
        {"@hubMuted@", "#9a9a9a", "#595961"},
        {"@primary@", "#338ced", "#176ac6"},
        {"@onPrimary@", "#0b0b0b", "#ffffff"},
        {"@text@", "#e6e6e6", "#292b30"},
        {"@muted@", "#b6b6bb", "#50545d"},
        {"@disabled@", "#90939a", "#676b73"},
        {"@window@", "#111113", "#e7e8ea"},
        {"@base@", "#191919", "#f1f2f3"},
        {"@edge@", "#060709", "#bbc0c6"},
        {"@panel@", "#202022", "#dedfe2"},
        {"@button@", "#242427", "#d4d7db"},
        {"@inactive@", "#202022", "#e1e3e5"},
        {"@hover@", "#323237", "#c8cdd3"},
        {"@line@", "#3a3a3e", "#b8bdc4"},
        {"@outline@", "#737781", "#747982"},
        {"@barStart@", "#191919", "#e6e6e6"},
        {"@barMid@", "#191919", "#ebedee"},
        {"@barEnd@", "#191919", "#dce1e4"},
        {"@menu@", "#202022", "#edeeef"},
        {"@accent@", "#89bfff", "#175ba8"},
        {"@accentText@", "#e6f2ff", "#134b92"},
        {"@accentFill@", "#1b3858", "#dcecff"},
        {"@accentLine@", "#338ced", "#176ac6"},
        {"@track@", "#338ced", "#176ac6"},
        {"@knob@", "#91c5ff", "#155eaf"},
        {"@ice@", "#89bfff", "#255777"},
        {"@iceFill@", "#1b3858", "#d3e9f1"},
        {"@iceLine@", "#338ced", "#4381a1"},
        {"@jade@", "#a5eddb", "#16584c"},
        {"@jadeFill@", "#1c413e", "#d0e8df"},
        {"@jadeLine@", "#4bab98", "#3e8c7d"},
        {"@warning@", "#ffb890", "#913923"},
        {"@bright@", "#f2f3f5", "#1d2026"},
    };
    QPalette palette;
    for (auto tone : tones) {
        const auto token = QLatin1String(tone.name);
        const auto value = QLatin1String(light ? tone.dawn : tone.night);
        css.replace(token, value);
        const QColor color(value);
        if (token == "@window@") palette.setColor(QPalette::Window, color);
        if (token == "@base@") palette.setColor(QPalette::Base, color);
        if (token == "@panel@") palette.setColor(QPalette::AlternateBase, color);
        if (token == "@button@") palette.setColor(QPalette::Button, color);
        if (token == "@accentFill@") palette.setColor(QPalette::Highlight, color);
        if (token == "@accentText@") palette.setColor(QPalette::HighlightedText, color);
        if (token == "@ice@") palette.setColor(QPalette::Link, color);
        if (token == "@text@")
            for (auto role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText})
                palette.setColor(role, color);
    }
    lightTheme = light;
    qApp->setPalette(palette);
    qApp->setStyleSheet(css);
    return true;
}
} // namespace deylam
