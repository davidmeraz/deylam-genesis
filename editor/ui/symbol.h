#pragma once
#include "ui/theme.h"
#include <QIconEngine>
#include <QPainter>
#include <QSvgRenderer>

namespace deylam {
// Keep the paths vectorial up to the final size, including fractional display scales.
class Symbol final : public QIconEngine {
    QSharedPointer<QSvgRenderer> night, dawn;

  public:
    Symbol(const QString &path, const QString &darkInk, const QString &lightInk, int box) {
        auto renderer = [&](const QString &ink) {
            const auto svg = QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 %1 %1'>"
                                     "<path fill='none' stroke='%2' stroke-width='%3' stroke-linecap='round' "
                                     "stroke-linejoin='round' d='%4'/></svg>")
                                 .arg(box).arg(ink).arg(box == 32 ? 2.0 : 1.8).arg(path);
            return QSharedPointer<QSvgRenderer>::create(svg.toUtf8());
        };
        night = renderer(darkInk);
        dawn = darkInk == lightInk ? night : renderer(lightInk);
    }
    Symbol *clone() const override { return new Symbol(*this); }
    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override {
        QPixmap result(size);
        result.fill(Qt::transparent);
        QPainter painter(&result);
        paint(&painter, result.rect(), mode, state);
        painter.end();
        return result;
    }
    void paint(QPainter *p, const QRect &rect, QIcon::Mode mode, QIcon::State) override {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        if (mode == QIcon::Disabled)
            p->setOpacity(p->opacity() * .45);
        (lightTheme ? dawn : night)->render(p, rect);
        p->restore();
    }
};

inline QIcon toolIcon(const QString &path, const QString &night = themeAccent,
                      const QString &dawn = "#176ac6", int box = 24) {
    return QIcon(new Symbol(path, night, dawn, box));
}
} // namespace deylam
