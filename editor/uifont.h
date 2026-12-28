#pragma once
#include <QFont>
#include <QStringList>

namespace deylam {
inline QFont interfaceFont() {
    QFont font;
    font.setFamilies({"Rubik", "Noto Sans"});
    font.setPixelSize(12);
    font.setItalic(true);
    font.setWeight(QFont::DemiBold);
    return font;
}
} // namespace deylam
