#pragma once
#include <QString>
// Colours of theme.qss for what is painted by code. Gold marks what is active
// and silver what waits. Teal, coral and the axis colours keep their own meaning.
namespace deylam {
inline const QString themeGold = "#edc978", themeSilver = "#9fadde";
}

namespace deylam {
inline bool lightTheme = false;
inline const char *tone(const char *night, const char *dawn) {
    return lightTheme ? dawn : night;
}
} // namespace deylam
