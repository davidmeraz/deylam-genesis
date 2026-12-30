#pragma once
#include "scene.h"
#include <QDateTime>
#include <QDialog>
#include <QTimer>
#include <functional>
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
namespace deylam {
class ReferencePlate;
// Way of a new character. A project without a mark is already in the last step.
enum JourneyStep { BaseStep, ReferenceStep, AssemblyStep, ModelingStep };
inline const QStringList journeyLabels{"Base", "Referencias", "Armado", "Modelado"};
QString journeyText(int step);
int journeyStep(const QString &folder);
void setJourneyStep(const QString &folder, int step);
struct ProjectEntry {
    QString name, folder, scene; // Scene that opens by default
    QStringList scenes;          // Newest first
    QDateTime modified;
    int step = ModelingStep;
};
QList<ProjectEntry> listProjects(const QString &root);
// Name that is safe for a folder. Empty when nothing usable is left.
QString projectName(QString);
// First screen: the projects with their picture and the step where each one was left.
// It is not modal, so the editor keeps answering while it is open.
class Hub final : public QDialog {
  public:
    struct Actions {
        std::function<void(const QString &scene, int step)> open;
        std::function<void()> create, browse, leave;
        // Picture of a project. It is only drawn when asked, because it takes a moment.
        std::function<QImage(const QString &scene, bool draw)> picture;
    };
    Hub(QString root, Actions);
    void reload();
    void say(const QString &);

  private:
    QString root;
    Actions actions;
    QTimer drawing;
    int pendingCard = 0;
    void drawNext();
    QList<ProjectEntry> projects;
    QListWidget *cards, *scenes;
    QLabel *title, *state, *message;
    QPushButton *enter;
    void select(int row);
    void enterProject();
};
// First step: the body that the character starts from, and its name.
class BaseDialog final : public QDialog {
  public:
    using Render = std::function<QImage(const Scene &)>;
    // Returns false to keep the dialog open.
    using Create = std::function<bool(const Scene &, const QString &path)>;
    using Picture = std::function<QImage(const QString &scene)>;
    BaseDialog(QWidget *, QString root, Render, Picture, Create);

  private:
    QString root, loaded;
    Render render;
    Create create;
    Scene body;
    QLineEdit *name;
    QListWidget *bases;
    ReferencePlate *plate;
    QLabel *message;
    QPushButton *next;
    void addBase(const QString &label, const QString &base, const QImage &);
    void choose(int row);
    void createCharacter();
};
} // namespace deylam
