#pragma once
#include "scene.h"
#include <QWidget>
#include <functional>

class QComboBox;
class QDoubleSpinBox;
class QLineEdit;
class QLabel;
class QMenu;
class QToolButton;
class QTreeWidget;
class QPushButton;

namespace deylam {
class Section;
class ObjectLibrary final : public QWidget {
    QTreeWidget &tree;
    QLineEdit *search;
    QLabel *count;
    QDoubleSpinBox *size;
    QComboBox *placement;
    QList<QToolButton *> thumbnails;
    bool eventFilter(QObject *, QEvent *) override;
    void filter();
    J shape(const QString &type, const QString &label) const;

  public:
    ObjectLibrary(QTreeWidget &, QMenu &, std::function<bool(J)>, std::function<void()> sculpt);
    void resetSearch();
    void sync(const Scene &);
};

// The object page shares the transform fields with the character editor.
class ObjectInspector final : public QWidget {
    QWidget *details, *navigation;
    Section *finish;
    QLabel *note, *summary;
    QPushButton *focus, *visibility, *color;
    QComboBox *parts;

  public:
    ObjectInspector(QComboBox &, std::function<bool(J)>, std::function<void()> materials);
    void sync(const Scene &);
};
} // namespace deylam
