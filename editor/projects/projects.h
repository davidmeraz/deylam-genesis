#pragma once
#include "scene.h"
#include <QDateTime>
#include <QFutureWatcher>
#include <functional>
namespace deylam {
// Way of a new character. A project without a mark is already in the last step.
enum JourneyStep { BaseStep, ReferenceStep, AssemblyStep, ModelingStep };
inline const QStringList journeyLabels{"Base", "References", "Assembly", "Modeling"};
QString journeyText(int step);
int journeyStep(const QString &folder);
void setJourneyStep(const QString &folder, int step);
enum class ProjectKind { Character, Base, Object, Animation };
void setProjectKind(const QString &folder, ProjectKind);
// Without a mark, the content of the scene and the name say what it is.
ProjectKind projectKind(const QString &folder, const QString &scene);
// Folder of the project that holds a file. Empty outside the root.
QString projectFolder(const QString &root, const QString &file);
struct ProjectEntry {
    QString name, folder, scene; // Working scene
    QStringList scenes;          // Newest first
    QDateTime modified;
    int step = ModelingStep;
    ProjectKind kind = ProjectKind::Character;
    QString best;    // The one that shows a character: dressed, if there is any
    QString drawing; // Its front in the table of references, while it has no clothes
};
QString animationFolder(const QString &root);
QList<ProjectEntry> animationProjects(const QString &root);
QList<ProjectEntry> listProjects(const QString &root); // Newest first
// A project of objects by folders, newest first.
QList<ProjectEntry> collections(const ProjectEntry &);
// Name that is safe for a folder. Empty when nothing usable is left.
QString projectName(QString);
// Folder of a project that does not exist yet.
QString freeFolder(const QString &root, const QString &name);
// Both give the new folder. A failure leaves everything as it was.
QString renameProject(const ProjectEntry &, const QString &name);
QString duplicateProject(const ProjectEntry &, const QString &name); // The best scene and its table
// Moves the whole folder to the trash of the system, and tells where it went.
QString removeProject(const ProjectEntry &);
// Pictures of projects, drawn in the background and kept for each version of a file.
class CoverMaker final {
  public:
    std::function<void(const QString &scene, const QImage &)> ready;
    CoverMaker();
    ~CoverMaker();
    // The kept picture, or a null one while it is drawn. Also takes "male" and "female". A base shows no face.
    QImage get(const QString &scene, bool base = false);

  private:
    struct Order {
        QString scene;
        bool base = false;
        bool operator==(const Order &) const = default;
    };
    QList<Order> queue;
    Order current;
    QFutureWatcher<QImage> watcher;
    void next();
};
} // namespace deylam
