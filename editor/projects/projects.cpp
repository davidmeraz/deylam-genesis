#include "project/formats.h"
#include "projects/projects.h"
#include "project/cover.h"
#include "project/newcharacter.h"
#include <QtConcurrent>
#include <QtCore>
namespace deylam {
namespace {
constexpr auto markFile = "personaje.json";
const QStringList stepKeys{"base", "references", "assembly", "modeling"}, kindKeys{"character", "base", "object"};
constexpr QSize coverSize{800, 600};
constexpr int keptCovers = 300;
J readMark(const QString &folder) {
    QFile file(QDir(folder).filePath(markFile));
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : J{};
}
void writeMark(const QString &folder, const QString &key, const QString &value) {
    auto mark = readMark(folder);
    mark[key] = value;
    QSaveFile file(QDir(folder).filePath(markFile));
    require(file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(mark).toJson()) > 0 && file.commit(),
            "Could not save project status");
}
QString tableOf(const QString &folder, const QString &scene) {
    return folder + "/referencia/Mesa " + scene;
}
bool factory(const QString &scene) {
    return scene == "male" || scene == "female";
}
QDir coverFolder() {
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/covers";
}
QString coverFile(const QString &scene, bool base) {
    const QFileInfo info(scene);
    const auto version = factory(scene) ? scene + GENESIS_VERSION
                                        : info.absoluteFilePath() + QString::number(info.lastModified().toMSecsSinceEpoch());
    return coverFolder().filePath(QCryptographicHash::hash((version + (base ? "base" : "") + QString::number(coverSize.width())).toUtf8(), QCryptographicHash::Sha1).toHex() + ".png");
}
Scene coverScene(const QString &scene, bool base) {
    if (base || factory(scene)) {
        try {
            return characterBase(scene);
        } catch (const std::exception &) { // A body with manual changes shows as it is
        }
    }
    return load(scene);
}
QImage drawCover(const QString &scene, bool base, const QString &file) {
    try {
        const auto shown = coverScene(scene, base);
        auto frame = coverFrame(shown, float(coverSize.width()) / coverSize.height());
        if (shown.anatomy.profile.isEmpty()) { // Room for the labels of the card
            frame.height *= 1.3f;
            frame.center.setY(frame.center.y() - frame.height * .03f);
        }
        const auto image = coverImage(shown, coverSize, frame);
        if (coverFolder().mkpath(".")) {
            image.save(file);
            const auto old = coverFolder().entryInfoList({"*.png"}, QDir::Files, QDir::Time);
            for (int i = keptCovers; i < old.size(); ++i)
                QFile::remove(old[i].filePath());
        }
        return image;
    } catch (const std::exception &) {
        return {}; // Opening the project says what is wrong with it
    }
}
} // namespace
QString journeyText(int step) {
    return QString("New character · step %1 of %2 · %3").arg(step + 1).arg(journeyLabels.size()).arg(journeyLabels[step]);
}
int journeyStep(const QString &folder) {
    const int step = stepKeys.indexOf(readMark(folder)["step"].toString());
    return step < 0 ? int(ModelingStep) : step;
}
void setJourneyStep(const QString &folder, int step) {
    writeMark(folder, "step", stepKeys.at(step));
}
void setProjectKind(const QString &folder, ProjectKind kind) {
    require(kind != ProjectKind::Animation, "A sequence is a standalone file");
    writeMark(folder, "kind", kindKeys.at(int(kind)));
}
ProjectKind projectKind(const QString &folder, const QString &scene) {
    if (const int kind = kindKeys.indexOf(readMark(folder)["kind"].toString()); kind >= 0)
        return ProjectKind(kind);
    if (!hasCharacter(scene))
        return ProjectKind::Object;
    return QFileInfo(folder).fileName().split(' ').last().compare("base", Qt::CaseInsensitive) == 0
               ? ProjectKind::Base
               : ProjectKind::Character;
}
// Characters can group projects, but an existing project of that name still owns its files.
static bool characterGroup(const QFileInfo &folder) {
    return folder.fileName() == "Characters" && !QDir(folder.filePath()).exists(markFile) &&
           QDir(folder.filePath()).entryList(patterns(documentSuffixes), QDir::Files).isEmpty();
}
QString projectFolder(const QString &root, const QString &file) {
    if (file.isEmpty())
        return {};
    const auto inside = QDir(root).relativeFilePath(QFileInfo(file).absoluteFilePath());
    if (inside.startsWith("..") || QDir::isAbsolutePath(inside) || !inside.contains('/'))
        return {};
    const auto folder = root + "/" + inside.section('/', 0, 0);
    if (inside.count('/') >= 2 && characterGroup(QFileInfo(folder)))
        return folder + "/" + inside.section('/', 1, 1);
    return folder;
}
QString projectName(QString name) {
    static const QRegularExpression unsafe(R"([/\\:*?"<>|\x00-\x1f])");
    name = name.trimmed().replace(unsafe, "-");
    while (name.startsWith('.'))
        name.remove(0, 1);
    return name.trimmed();
}
// The chosen front of the body in a table, or nothing.
static QString drawnFront(const QString &table) {
    QFile file(table + "/mesa.json");
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const auto front = QJsonDocument::fromJson(file.readAll())["views"]["body_front"];
    const auto name = front["versions"][front["current"].toInt()]["file"].toString();
    const auto path = table + "/" + name;
    return !name.isEmpty() && QFileInfo(name).fileName() == name && QFile::exists(path) ? path : QString();
}
// The working scene while it wears something. If not, the newest one with clothes, and then with hair.
static QString bestScene(const ProjectEntry &entry) {
    const auto own = dressOf(entry.scene);
    if (own.outfit)
        return entry.scene;
    QString haired = own.hair ? entry.scene : QString();
    for (const auto &scene : entry.scenes) {
        const auto dress = dressOf(scene);
        if (dress.outfit)
            return scene;
        if (dress.hair && haired.isEmpty())
            haired = scene;
    }
    return haired.isEmpty() ? entry.scene : haired;
}
QString animationFolder(const QString &root) {
    const QDir documents(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    if (QDir(root) == QDir(documents.filePath("Genesis Projects")))
        return documents.filePath("Studio Animations");
    return QDir(root).filePath("Studio Animations");
}
QList<ProjectEntry> animationProjects(const QString &root) {
    // Early versions saved directly in the Genesis project tree. Keep those files discoverable.
    QStringList locations{root};
    const auto animations = animationFolder(root);
    if (QDir(root).relativeFilePath(animations).startsWith("../"))
        locations << animations;
    QList<ProjectEntry> projects;
    for (const auto &path : locations) {
        QDirIterator files(path, {"*.dgseq"}, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
        while (files.hasNext()) {
            const auto file = files.nextFileInfo();
            projects << ProjectEntry{file.completeBaseName(), file.absolutePath(), file.absoluteFilePath(),
                                     {file.absoluteFilePath()}, file.lastModified(), ModelingStep, ProjectKind::Animation,
                                     file.absoluteFilePath(), {}};
        }
    }
    return projects;
}
QList<ProjectEntry> listProjects(const QString &root) {
    QList<ProjectEntry> list;
    constexpr auto dirs = QDir::Dirs | QDir::NoDotAndDotDot;
    QFileInfoList folders;
    for (const auto &folder : QDir(root).entryInfoList(dirs)) {
        if (characterGroup(folder))
            folders << QDir(folder.filePath()).entryInfoList(dirs | QDir::NoSymLinks);
        else
            folders << folder;
    }
    for (const auto &folder : std::as_const(folders)) {
        QFileInfoList files;
        QDirIterator walk(folder.filePath(), patterns(documentSuffixes), QDir::Files, QDirIterator::Subdirectories);
        while (walk.hasNext())
            files << walk.nextFileInfo();
        if (files.isEmpty())
            continue;
        std::ranges::sort(files, [](const auto &a, const auto &b) { return a.lastModified() > b.lastModified(); });
        ProjectEntry entry{folder.fileName(), folder.filePath(), {}, {}, files.first().lastModified(), journeyStep(folder.filePath())};
        for (const auto &file : std::as_const(files))
            entry.scenes << file.filePath();
        // The scene with the name of the folder is the working one.
        entry.scene = entry.scenes.first();
        for (const auto &suffix : documentSuffixes) {
            const auto own = folder.filePath() + "/" + folder.fileName() + "." + suffix;
            const auto match = std::ranges::find_if(entry.scenes, [&](const auto &path) {
                return path.compare(own, Qt::CaseInsensitive) == 0;
            });
            if (match != entry.scenes.end()) {
                entry.scene = *match;
                break;
            }
        }
        entry.kind = projectKind(entry.folder, entry.scene);
        entry.best = entry.kind == ProjectKind::Character && entry.step == ModelingStep ? bestScene(entry) : entry.scene;
        if (entry.kind == ProjectKind::Character && !dressOf(entry.best).outfit)
            entry.drawing = drawnFront(tableOf(entry.folder, QFileInfo(entry.scene).completeBaseName()));
        list << entry;
    }
    std::ranges::sort(list, [](const auto &a, const auto &b) { return a.modified > b.modified; });
    return list;
}
QList<ProjectEntry> collections(const ProjectEntry &project) {
    QList<ProjectEntry> list;
    for (const auto &scene : project.scenes) { // Newest first
        const QFileInfo file(scene);
        auto it = std::ranges::find(list, file.absolutePath(), &ProjectEntry::folder);
        if (it == list.end())
            it = list.insert(list.end(), {file.dir().dirName(), file.absolutePath(), scene, {}, file.lastModified(), ModelingStep, project.kind});
        it->scenes << scene;
    }
    return list;
}
QString freeFolder(const QString &root, const QString &name) {
    const auto label = projectName(name);
    require(!label.isEmpty(), "Enter a name");
    const auto folder = root + "/" + label;
    require(!QFileInfo::exists(folder), "A project with this name already exists. Choose another name.");
    return folder;
}
QString renameProject(const ProjectEntry &project, const QString &name) {
    if (projectName(name) == project.name)
        return project.folder;
    const auto target = freeFolder(QFileInfo(project.folder).absolutePath(), name);
    const auto label = QFileInfo(target).fileName();
    QList<std::pair<QString, QString>> moves{{project.folder, target}};
    for (const auto &file : QDir(project.folder).entryInfoList(patterns(documentSuffixes), QDir::Files))
        if (file.completeBaseName() == project.name)
            moves << std::pair{target + "/" + file.fileName(), target + "/" + label + "." + file.suffix()};
    if (QFileInfo::exists(tableOf(project.folder, project.name)))
        moves << std::pair{tableOf(target, project.name), tableOf(target, label)};
    for (int i = 0; i < moves.size(); ++i)
        if (!QDir().rename(moves[i].first, moves[i].second)) {
            while (i-- > 0)
                QDir().rename(moves[i].second, moves[i].first);
            require(false, "Could not rename the project. No changes were made.");
        }
    return target;
}
QString removeProject(const ProjectEntry &project) {
    QString place;
    require(QFile::moveToTrash(project.folder, &place), "Could not move the project to the trash. No changes were made.");
    return place;
}
QString duplicateProject(const ProjectEntry &project, const QString &name) {
    const auto target = freeFolder(QFileInfo(project.folder).absolutePath(), name);
    const auto label = QFileInfo(target).fileName();
    require(QDir().mkpath(target), "Could not create the folder");
    auto undo = qScopeGuard([&] { QDir(target).removeRecursively(); });
    const auto copy = [](const QString &from, const QString &to) { require(QFile::copy(from, to), "Could not copy the project"); };
    copy(project.best, target + "/" + label + "." + QFileInfo(project.best).suffix());
    if (const QDir table(tableOf(project.folder, QFileInfo(project.best).completeBaseName())); table.exists()) {
        const auto place = tableOf(target, label);
        require(QDir().mkpath(place), "Could not create the folder");
        for (const auto &file : table.entryInfoList(QDir::Files))
            copy(file.filePath(), place + "/" + file.fileName());
    }
    setJourneyStep(target, project.step);
    setProjectKind(target, project.kind);
    undo.dismiss();
    return target;
}
CoverMaker::CoverMaker() {
    QObject::connect(&watcher, &QFutureWatcher<QImage>::finished, &watcher, [this] {
        const auto scene = std::exchange(current, Order{}).scene;
        const auto image = watcher.result();
        next();
        if (ready && !image.isNull())
            ready(scene, image);
    });
}
CoverMaker::~CoverMaker() {
    watcher.disconnect();
    watcher.waitForFinished();
}
QImage CoverMaker::get(const QString &scene, bool base) {
    if (const QImage kept(coverFile(scene, base)); !kept.isNull())
        return kept;
    const Order order{scene, base};
    if (order != current && !queue.contains(order))
        queue << order;
    if (current.scene.isEmpty())
        next();
    return {};
}
void CoverMaker::next() {
    if (queue.isEmpty())
        return;
    current = queue.takeFirst();
    watcher.setFuture(QtConcurrent::run(drawCover, current.scene, current.base, coverFile(current.scene, current.base)));
}
} // namespace deylam
