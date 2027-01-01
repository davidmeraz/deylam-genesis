#include "studio/studio.h"
namespace deylam {
void Studio::changed() {
    dirty = true;
    ++revision;
}
bool Studio::idle() const {
    return !busy && !QApplication::activeModalWidget() && !(hub && hub->page()) && v->tool.isEmpty() && !v->stroke && v->dragKnot < 0 &&
           v->corners.empty() && !QApplication::mouseButtons();
}
void Studio::startRecovery(const QString &folder) {
    try {
        recovery = std::make_unique<Recovery>(folder);
    } catch (const std::exception &e) {
        message("Sin copias de recuperación: " + QString::fromUtf8(e.what()));
        return;
    }
    connect(&copying, &QFutureWatcher<QString>::finished, this, [this] {
        const auto error = copying.result();
        if (error.isEmpty())
            return;
        copied = {-1, -1}; // Try again next time
        message("No se pudo guardar la copia de recuperación: " + error);
    });
    copyTimer.setSingleShot(true);
    connect(&copyTimer, &QTimer::timeout, this, [this] { copyUnsaved(); });
    copyTimer.start(copyInterval);
}
void Studio::copyUnsaved() {
    if (!recovery)
        return;
    if (!idle() || copying.isRunning()) {
        copyTimer.start(5000);
        return;
    }
    copyTimer.start(copyInterval);
    // Scenes share their data until one of them changes, so these copies are immediate.
    QList<std::pair<Scene, RecoveryCopy>> pending;
    const auto add = [&](const Scene &scene, const QString &project, bool unsaved, int number, bool ofObjects) {
        if (!unsaved || copied[ofObjects] == number)
            return;
        copied[ofObjects] = number;
        pending.append({scene, {{}, project, QDateTime::currentDateTime(), ofObjects}});
    };
    add(s, path, dirty, revision, objects);
    add(parked.scene, parked.path, parked.dirty, parked.revision, !objects);
    if (pending.empty())
        return;
    copying.setFuture(QtConcurrent::run([pending, target = recovery.get()]() -> QString {
        try {
            for (const auto &[scene, copy] : pending)
                target->write(scene, copy);
        } catch (const std::exception &e) {
            return QString::fromUtf8(e.what());
        }
        return {};
    }));
}
void Studio::forgetCopy(bool ofObjects) {
    if (!recovery)
        return;
    copying.waitForFinished();
    recovery->clear(ofObjects);
    copied[ofObjects] = -1;
}
void Studio::offerRecovery() {
    if (!recovery)
        return;
    std::array<bool, 2> restored{};
    for (const auto &copy : recovery->abandoned()) {
        // An older copy of the same kind would replace the recovered document. It is offered next time.
        if (restored[copy.objects])
            continue;
        QMessageBox box(QMessageBox::NoIcon, "Trabajo sin guardar", "¿Recuperar los cambios?", QMessageBox::NoButton,
                        this);
        box.setObjectName("recoverWork");
        box.setTextFormat(Qt::PlainText);
        box.setInformativeText(
            QString("%1 · %2\nEl editor se cerró sin guardar. La copia es del %3.\nEl proyecto no cambia hasta que guardes.")
                .arg(copy.objects ? "Objetos" : "Personajes",
                     copy.project.isEmpty() ? "Sin título" : QFileInfo(copy.project).fileName(),
                     QLocale(QLocale::Spanish).toString(copy.saved, "d 'de' MMMM, H:mm")));
        auto *restore = box.addButton("Recuperar", QMessageBox::AcceptRole);
        auto *remove = box.addButton("Descartar", QMessageBox::DestructiveRole);
        auto *later = box.addButton("Más tarde", QMessageBox::RejectRole);
        restore->setObjectName("restoreWork");
        remove->setObjectName("discardWork");
        later->setObjectName("keepWork");
        box.setDefaultButton(restore);
        box.setEscapeButton(later);
        box.exec();
        if (box.clickedButton() == remove)
            Recovery::discard(copy);
        else if (box.clickedButton() == restore) {
            try {
                const auto scene = load(copy.file);
                reveal();
                openDocument(scene, copy.project);
                changed();
                recovery->adopt(copy);
                copied[copy.objects] = revision;
                restored[copy.objects] = true;
                sync();
                message("Trabajo recuperado. Guarda el proyecto para conservarlo.");
            } catch (const std::exception &e) {
                message("No se pudo recuperar la copia: " + QString::fromUtf8(e.what()));
            }
        }
    }
}
} // namespace deylam
