#pragma once
#include "projectcards.h"
#include <QDialog>
class QToolButton;
namespace deylam {
class ReferencePlate;
// First screen: the chosen project in large, and all of them below by kind.
// It is not modal, so the editor keeps answering while it is open.
class Hub final : public QDialog {
  public:
    struct Actions {
        std::function<void(const QString &scene, int step)> open;
        std::function<void(const QString &base)> createCharacter; // Empty to choose the base
        std::function<void()> createBase, createObject, browse, leave;
        std::function<bool(const QString &folder)> inUse;
    };
    Hub(QString root, Actions);
    void reload(const QString &select = {}); // Folder to choose
    void say(const QString &);
    const ProjectEntry *chosen() const;
    // The new name comes from outside in the tests.
    void rename(const QString &name);
    void duplicate(const QString &name);

  private:
    QString root;
    Actions actions;
    CoverMaker covers;
    QList<ProjectEntry> projects;
    int current = -1;
    struct Section {
        QWidget *box;
        Shelf *shelf;
        QLabel *empty;
    };
    std::array<Section, 3> sections;
    ReferencePlate *picture;
    QLabel *kind, *title, *state, *message;
    JourneyPath *path;
    QPushButton *enter, *edit;
    QToolButton *scenes, *more;
    void choose(int project);
    void enterProject();
    void attempt(const std::function<QString()> &);
    QString ask(const QString &title, const QString &name);
};
} // namespace deylam
