#pragma once
#include "scene.h"
#include <QDateTime>
#include <QLockFile>
namespace deylam {
struct RecoveryCopy {
    QString file, project; // The project is empty when it was never saved
    QDateTime saved;
    bool objects = false;
};
// Copies of unsaved work. Every session owns a folder with a lock, and one copy per document.
// A folder whose session is gone holds the work of an editor that did not close.
class Recovery {
    QString root, folder;
    std::unique_ptr<QLockFile> lock;
    QString file(bool objects) const;

  public:
    explicit Recovery(QString root);
    ~Recovery();
    // Called from a worker thread. The project itself is never written.
    void write(const Scene &scene, const RecoveryCopy &copy) const;
    void clear(bool objects) const;
    QList<RecoveryCopy> abandoned() const; // The newest first
    void adopt(const RecoveryCopy &copy) const;
    static void discard(const RecoveryCopy &copy);
};
} // namespace deylam
