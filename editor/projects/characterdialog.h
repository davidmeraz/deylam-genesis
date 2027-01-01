#pragma once
#include "project/newcharacter.h"
#include <QDialog>
#include <QTimer>
#include <functional>
class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QToolButton;
namespace deylam {
class ReferencePlate;
// Dresses a character with the library and the built-in styles, next to its drawings.
class CharacterDialog final : public QDialog {
  public:
    using Render = std::function<QImage(const Scene &)>;
    struct Drawing {
        QString label;
        QImage image;
    };
    CharacterDialog(QWidget *, const Scene &, QString library, const QList<Drawing> &, Render);
    CharacterPlan plan() const;
    const Scene &character() const { return built; }
    void rebuild();
    void guide(const QString &journey); // Says the step of the way it belongs to

  private:
    const Scene base;
    Scene built;
    QString library;
    Render render;
    QTimer delay;
    bool ready = false;
    J palette;
    QString dye; // Color that the next click on a drawing picks
    QComboBox *face, *hair, *outfit, *colors, *clip;
    QListWidget *drawings;
    QMap<QString, QToolButton *> dyes;
    ReferencePlate *model, *drawing;
    QPushButton *apply;
    QLabel *way, *message;
    void fillParts();
    void pick(QColor);
    void showPalette();
};
} // namespace deylam
