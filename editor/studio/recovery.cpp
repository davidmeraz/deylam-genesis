#include "studio/recovery.h"
#include <QDir>
#include <QJsonDocument>
#include <QSaveFile>
#include <QUuid>
namespace deylam {
namespace {
QString details(const QString &file) { return file + ".json"; }
void removeIfEmpty(const QString &folder) {
    if (QDir(folder).entryList(QDir::Files | QDir::Hidden).isEmpty())
        QDir().rmdir(folder);
}
} // namespace
Recovery::Recovery(QString root) : root(root) {
    folder = QDir(root).filePath(QUuid::createUuid().toString(QUuid::WithoutBraces));
    require(QDir().mkpath(folder), "No se pudo crear la carpeta de recuperación");
    QFile::setPermissions(root, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    lock = std::make_unique<QLockFile>(folder + "/lock");
    lock->setStaleLockTime(0);
    require(lock->tryLock(), "No se pudo reservar la carpeta de recuperación");
}
Recovery::~Recovery() {
    lock->unlock();
    removeIfEmpty(folder);
}
QString Recovery::file(bool objects) const { return folder + (objects ? "/objects.dgen" : "/character.dgen"); }
void Recovery::write(const Scene &scene, const RecoveryCopy &copy) const {
    const auto target = file(copy.objects);
    save(scene, target, {});
    QSaveFile out(details(target));
    const auto json = QJsonDocument(J{{"project", copy.project},
                                      {"saved", copy.saved.toString(Qt::ISODateWithMs)},
                                      {"objects", copy.objects}})
                          .toJson();
    require(out.open(QIODevice::WriteOnly) && out.write(json) == json.size() && out.commit(), out.errorString());
}
void Recovery::clear(bool objects) const { QFile::remove(file(objects)), QFile::remove(details(file(objects))); }
QList<RecoveryCopy> Recovery::abandoned() const {
    QList<RecoveryCopy> copies;
    for (const auto &entry : QDir(root).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const auto path = entry.absoluteFilePath();
        if (path == QFileInfo(folder).absoluteFilePath())
            continue;
        QLockFile other(path + "/lock");
        other.setStaleLockTime(0);
        if (!other.tryLock())
            continue; // Another editor is using it
        for (const auto &item : QDir(path).entryInfoList({"*.dgen"}, QDir::Files)) {
            QFile in(details(item.absoluteFilePath()));
            J data;
            if (in.open(QIODevice::ReadOnly))
                data = QJsonDocument::fromJson(in.readAll()).object();
            const auto saved = QDateTime::fromString(data["saved"].toString(), Qt::ISODateWithMs);
            copies.append({item.absoluteFilePath(), data["project"].toString(),
                           saved.isValid() ? saved : item.lastModified(), item.baseName() == "objects"});
        }
        other.unlock();
        removeIfEmpty(path);
    }
    std::ranges::sort(copies, std::greater{}, &RecoveryCopy::saved);
    return copies;
}
void Recovery::adopt(const RecoveryCopy &copy) const {
    clear(copy.objects);
    const auto target = file(copy.objects);
    require(QFile::rename(copy.file, target), "No se pudo conservar la copia de recuperación");
    QFile::rename(details(copy.file), details(target));
    removeIfEmpty(QFileInfo(copy.file).path());
}
void Recovery::discard(const RecoveryCopy &copy) {
    QFile::remove(copy.file);
    QFile::remove(details(copy.file));
    removeIfEmpty(QFileInfo(copy.file).path());
}
} // namespace deylam
