#pragma once
#include "ui/symbol.h"
#include <QApplication>
#include <QLibraryInfo>
#include <QProxyStyle>
#include <QTranslator>

namespace deylam {
inline const QString savePath = "M5 3H16L21 8V19Q21 21 19 21H5Q3 21 3 19V5Q3 3 5 3ZM8 3V9H15V3M7 21V14H17V21";
inline const QString folderPath = "M3 18V6Q3 4 5 4H10L12 7H19Q21 7 21 9V11M3 18L5 11H22L20 19Q20 20 18 20H5Q3 20 3 18Z";
inline const QString helpPath = "M22 12A10 10 0 1 1 2 12A10 10 0 1 1 22 12M9 9A3 3 0 1 1 13 12L12 13V14M12 17V17.3";

// Qt also requests standard pixmaps directly for message boxes and dock buttons.
class IconStyle final : public QProxyStyle {
  public:
    IconStyle() : QProxyStyle("Fusion") {}
    int styleHint(StyleHint hint, const QStyleOption *opt, const QWidget *w,
                  QStyleHintReturn *data) const override {
        if (hint == SH_DialogButtonBox_ButtonsHaveIcons)
            return 1;
        return QProxyStyle::styleHint(hint, opt, w, data);
    }
    QIcon standardIcon(StandardPixmap id, const QStyleOption *opt, const QWidget *w) const override {
        switch (id) {
        case SP_MessageBoxQuestion:
        case SP_DialogHelpButton:
            return toolIcon(helpPath);
        case SP_MessageBoxInformation:
            return toolIcon("M22 12A10 10 0 1 1 2 12A10 10 0 1 1 22 12M12 8V8.3M11 12H12V16H13", "#93d6f4", "#255777");
        case SP_MessageBoxWarning:
            return toolIcon("M10.3 4Q12 1 13.7 4L22 18Q23 21 20 21H4Q1 21 2 18ZM12 9V13M12 17V17.3");
        case SP_MessageBoxCritical:
            return toolIcon("M22 12A10 10 0 1 1 2 12A10 10 0 1 1 22 12M9 9L15 15M15 9L9 15", "#ff998e", "#a33832");
        case SP_DialogDiscardButton:
            return toolIcon("M3 6H21M9 6V3H15V6M6 6L7 20Q7 21 9 21H15Q17 21 17 20L18 6M10 10V17M14 10V17",
                            "#ff998e", "#a33832");
        case SP_DialogCancelButton:
            return toolIcon("M9 5L3 11L9 17M3 11H15Q21 11 21 17V19", "#ccd0d8", "#444952");
        case SP_DialogNoButton:
        case SP_DialogCloseButton:
        case SP_DockWidgetCloseButton:
        case SP_TitleBarCloseButton:
            return toolIcon("M6 6L18 18M18 6L6 18", "#ccd0d8", "#444952");
        case SP_TitleBarNormalButton:
            return toolIcon("M4 8H16V20H4ZM8 8V4H20V16H16", "#ccd0d8", "#444952");
        case SP_DialogOkButton:
        case SP_DialogApplyButton:
        case SP_DialogYesButton:
            return toolIcon("M4 12L10 18L20 6");
        case SP_DialogSaveButton:
            return toolIcon(savePath);
        case SP_DialogOpenButton:
        case SP_DirOpenIcon:
            return toolIcon(folderPath);
        case SP_FileIcon:
            return toolIcon("M5 3H14L19 8V21H5ZM14 3V8H19M9 13H15M9 17H13");
        case SP_DirClosedIcon:
        case SP_DirIcon:
            return toolIcon("M3 18V6Q3 4 5 4H10L12 7H19Q21 7 21 9V18Q21 20 19 20H5Q3 20 3 18ZM3 10H21");
        case SP_MediaPlay:
            return toolIcon("M6 4L20 12L6 20Z", "#261d0d", "#261d0d");
        case SP_MediaPause:
            return toolIcon("M6 5H9V19H6ZM15 5H18V19H15Z", "#261d0d", "#261d0d");
        case SP_MediaSkipBackward:
            return toolIcon("M5 5V19M19 5L9 12L19 19Z");
        case SP_MediaSkipForward:
            return toolIcon("M19 5V19M5 5L15 12L5 19Z");
        default:
            return QProxyStyle::standardIcon(id, opt, w);
        }
    }
    QPixmap standardPixmap(StandardPixmap id, const QStyleOption *opt, const QWidget *w) const override {
        if (id >= SP_MessageBoxInformation && id <= SP_MessageBoxQuestion)
            return standardIcon(id, opt, w).pixmap(36, 36);
        if (id == SP_DockWidgetCloseButton || id == SP_TitleBarNormalButton)
            return standardIcon(id, opt, w).pixmap(16, 16);
        return QProxyStyle::standardPixmap(id, opt, w);
    }
};

inline void installIconStyle(QApplication &app) {
    app.setStyle(new IconStyle);
    auto *spanish = new QTranslator(&app);
    if (spanish->load("qtbase_es", QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        app.installTranslator(spanish);
}
} // namespace deylam
