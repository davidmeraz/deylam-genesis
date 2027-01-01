#pragma once
#include <QFont>
#include <QStringList>

namespace deylam {
inline QFont interfaceFont() {
    QFont font;
    font.setFamilies({"Noto Sans"});
    font.setPixelSize(14);
    font.setItalic(false);
    font.setWeight(QFont::Normal);
    return font;
}
} // namespace deylam
