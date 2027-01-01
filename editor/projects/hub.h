#pragma once
#include "projects/projectcards.h"
#include <QDialog>
class QButtonGroup;
class QGridLayout;
class QLineEdit;
class QScrollArea;
class QStackedWidget;
class QVBoxLayout;
namespace deylam {
// First screen: characters, bases, objects and animation projects, each in its own tab with its own actions.
// It is not modal, so the editor keeps answering while it is open.
class Hub final : public QDialog {
  public:
    struct Actions {
        std::function<void(const QString &scene, int step)> open;
        std::function<void(const QString &base)> createCharacter; // Empty to choose the base
        std::function<void()> createBase, createObject, importObject, browse, leave;
        std::function<bool(const QString &folder)> inUse;
        std::function<void(const QString &file)> openAnimation;
    };
    Hub(QString root, Actions);
    void reload(const QString &select = {}); // Folder to show
    void say(const QString &);
    // Shows a dialog as a page of this window and waits for its result.
    int run(QDialog &);
    QDialog *page() const { return current; }
    void showTab(ProjectKind);
    ProjectKind tab() const;
    const QList<ProjectCard *> &cards(ProjectKind kind) const { return pages[int(kind)].cards; }
    // The new name comes from outside in the tests.
    void rename(const ProjectEntry &, const QString &name);
    void duplicate(const ProjectEntry &, const QString &name);
    void remove(ProjectEntry); // Asks before

  private:
    struct Page {
        QScrollArea *scroll;
        QGridLayout *grid;
        QList<ProjectCard *> cards;
        QPushButton *empty = nullptr;
        int columns = 0;
        QString makeText;
        std::function<void()> make;
    };
    QString root;
    Actions actions;
    CoverMaker covers;
    std::array<Page, 4> pages;
    QButtonGroup *tabs;
    QStackedWidget *screens, *stack, *tools;
    QLabel *message, *pageTitle, *count;
    QLineEdit *search;
    QComboBox *sort;
    void center(QSize);
    void newAnimation();
    void openAnimation(const QString &file);
    void arrange();
    bool eventFilter(QObject *, QEvent *) override;
    QVBoxLayout *pageBody;
    QDialog *current = nullptr;
    void addPage(ProjectKind, const QString &name, const char *id, const QList<QPushButton *> &buttons);
    void fill(ProjectKind, const QList<ProjectEntry> &, const QString &select);
    void fillMenu(QMenu *, const ProjectCard *);
    void enter(const ProjectCard *);
    void attempt(const std::function<QString()> &);
    QString ask(const QString &title, const QString &name);
    void showEvent(QShowEvent *) override;
    void reject() override; // From a page it goes back to the projects
};
} // namespace deylam
