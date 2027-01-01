#pragma once
#include "projects/projects.h"
#include <QListWidget>
class QComboBox;
class QMenu;
class QLabel;
class QPushButton;
namespace deylam {
// Grid of small cards to choose from.
class Shelf final : public QListWidget {
  public:
    explicit Shelf(const char *id);
    QListWidgetItem *add(const QString &name, const QString &scene, const QString &below);
    void picture(const QString &scene, const QImage &);
    QString scene(int row) const;
};
// Project in the first screen: its picture, the scene that opens and the button that enters.
class ProjectCard final : public QFrame {
  public:
    static constexpr int cardHeight = 312;
    const ProjectEntry project;
    std::function<void()> enter, changed; // Changed: another scene is chosen
    QMenu *menu;
    QPushButton *go;
    QComboBox *scenes;
    explicit ProjectCard(ProjectEntry);
    QString scene() const;
    int step() const; // Only the working scene goes on with the way of the character
    void picture(const QString &scene, const QImage &);
    bool pictured() const;

  private:
    class CardCover *cover;
    void refresh();
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;
};
QString dateText(const QDateTime &);
QLabel *plainLabel(const QString &, bool quiet = true);
QPushButton *plainButton(const QString &, const char *id, bool primary = false);
} // namespace deylam
