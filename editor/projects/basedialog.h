#pragma once
#include "projects/projectcards.h"
#include <QDialog>
#include <QTimer>
class QComboBox;
class QLineEdit;
class QSlider;
namespace deylam {
class ReferencePlate;
// Returns false to keep the dialog open.
using CreateProject = std::function<bool(const Scene &, const QString &path)>;
// First step of a character: the body that it starts from, and its name.
class BaseDialog final : public QDialog {
  public:
    BaseDialog(QWidget *, QString root, const QString &chosen, CreateProject);

  private:
    QString root, loaded;
    CreateProject create;
    CoverMaker covers;
    Scene body;
    QLineEdit *name;
    Shelf *bases;
    ReferencePlate *plate;
    QLabel *message;
    QPushButton *next;
    void choose(int row);
    void createCharacter();
    void refresh();
};
// A new base: measures over a factory body or over one that is already sculpted.
class BodyDialog final : public QDialog {
  public:
    BodyDialog(QWidget *, QString root, CreateProject);
    const Scene &character() const { return body; }

  private:
    QString root, loaded;
    CreateProject create;
    Scene start, body;
    J values;
    QTimer delay;
    QComboBox *source;
    QMap<QString, QSlider *> sliders;
    QMap<QString, QLabel *> numbers;
    QWidget *measures;
    QLineEdit *name;
    class BodyPlate *plate;
    QLabel *message;
    QPushButton *keep;
    void load();
    void shape(const J &offsets);
    void showValues();
    void rebuild(bool fine);
    void refresh();
    void createBase();
};
} // namespace deylam
