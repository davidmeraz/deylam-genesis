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
        // Deylam Engine Hub surfaces. Keep the editor palette independent.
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
        {"@hubBlue@", "#338ced", "#176ac6"},
        {"@hubAction@", "#0b0b0b", "#ffffff"},
        {"@text@", "#e0e1e4", "#292b30"},
        {"@muted@", "#b0b3ba", "#50545d"},
        {"@disabled@", "#90939a", "#676b73"},
        {"@window@", "#101113", "#e7e8ea"},
        {"@base@", "#0b0c0e", "#f1f2f3"},
        {"@edge@", "#060709", "#bbc0c6"},
        {"@panel@", "#1b1c20", "#dedfe2"},
        {"@button@", "#27292e", "#d4d7db"},
        {"@inactive@", "#18191c", "#e1e3e5"},
        {"@hover@", "#35383f", "#c8cdd3"},
        {"@line@", "#3b3e45", "#b8bdc4"},
        {"@outline@", "#737781", "#747982"},
        {"@barStart@", "#202024", "#e0e1e4"},
        {"@barMid@", "#151619", "#ebedee"},
        {"@barEnd@", "#151b1e", "#dce1e4"},
        {"@menu@", "#191a1e", "#edeeef"},
        {"@gold@", "#f2d597", "#714b1f"},
        {"@goldText@", "#ffebba", "#5c3b14"},
        {"@goldFill@", "#403624", "#efdfbf"},
        {"@goldLine@", "#c6a464", "#a27737"},
        {"@track@", "#dfb96f", "#966223"},
        {"@knob@", "#ffe7b4", "#694221"},
        {"@ice@", "#a1def8", "#255777"},
        {"@iceFill@", "#193d56", "#d3e9f1"},
        {"@iceLine@", "#589ecc", "#4381a1"},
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
        if (token == "@goldFill@") palette.setColor(QPalette::Highlight, color);
        if (token == "@goldText@") palette.setColor(QPalette::HighlightedText, color);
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
