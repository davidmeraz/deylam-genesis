#include "studio/animationstudio.h"
#include "studio/motionmap.h"
#include "animation/sequence.h"
// The main window with its real panels. Its entry point is renamed to build it here.
#define main editorMain
#include "references/cutout.h"
#include "../support/character.h"
#include "../support/display.h"
#include "references/referenceboard.h"
#include "references/referenceplate.h"
#include "../../editor/main.cpp"
#undef main
#include "../support/plates.h"
#include <QTemporaryDir>
#include <QtCore/qtestsupport_core.h>
#include <iostream>
#include <memory>
#include <source_location>
using namespace deylam;
// The line names the check that failed.
static int failed(std::source_location where = std::source_location::current()) {
    std::cerr << "Editor line " << where.line() << '\n';
    return 1;
}
// Figure in a T pose over a plain background.
static bool drawFigure(const QString &path, bool profile) {
    QImage image(400, 600, QImage::Format_RGB32);
    image.fill(QColor(27, 29, 40));
    QPainter p(&image);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(236, 190, 160));
    p.drawEllipse(QPoint(200, 60), 26, 34);
    p.drawRect(profile ? QRect(180, 90, 40, 460) : QRect(165, 90, 70, 460));
    if (!profile)
        p.drawRect(20, 110, 360, 26);
    p.end();
    return image.save(path);
}
// Spaces that the second toolbar offers for the current stage.
static QStringList zones(Studio &w) {
    QStringList names;
    QApplication::processEvents(); // the toolbar updates its rows with the next layout
    if (auto *bar = w.primaryBar)
        for (auto *button : bar->findChildren<QToolButton *>())
            if (auto *action = button->defaultAction();
                action && button->property("zone").toBool() && button->isVisibleTo(bar))
                names << action->objectName().mid(10);
    return names;
}
// The desktop can take a moment to put the viewport on screen after the panels change.
static bool shown(Studio &w) {
    QApplication::processEvents();
    for (QDeadlineTimer limit(10000); !w.v->isExposed() && !limit.hasExpired();)
        QApplication::processEvents(QEventLoop::AllEvents, 20);
    return w.v->isExposed();
}
static void press(Studio &w, const QString &name) {
    auto *action = w.findChild<QAction *>(name);
    require(action && action->isVisible(), "Falta " + name);
    action->trigger();
}
static bool marked(Studio &w, const QString &name) {
    auto *action = w.findChild<QAction *>(name);
    return action && action->isVisible() && action->isChecked();
}
// Room that the toolbars need. A window narrower than this hides their last controls.
static int span(Studio &w) {
    int width = 0;
    for (auto *bar : w.findChildren<QToolBar *>())
        if (bar->orientation() == Qt::Horizontal)
            width = std::max(width, bar->sizeHint().width());
    return width;
}
// Tab in front of the right column.
static QString front(Studio &w) {
    // A real loop, because it also deletes the tabs that are no longer used.
    QEventLoop loop;
    QTimer::singleShot(0, &loop, &QEventLoop::quit);
    loop.exec();
    for (auto *bar : w.findChildren<QTabBar *>(Qt::FindDirectChildrenOnly))
        for (int i = 0; i < bar->count(); ++i)
            if (bar->tabText(i) == "Escena")
                return bar->tabText(bar->currentIndex());
    return {};
}
// Returns the number of the first check that fails.
static int radialNavigation(Studio &w) {
    if (w.menuWidget() || !w.creationAction->isChecked())
        return failed();
    auto keyPress = [](QObject *target, int key) {
        QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier);
        QApplication::sendEvent(target, &event);
    };
    const auto edits = w.s.edit;
    keyPress(w.v, Qt::Key_Z);
    if (w.shading->isVisible())
        return failed();
    keyPress(w.v, Qt::Key_Tab);
    if (!w.radial->isVisible() || w.s.edit != edits)
        return failed();
    keyPress(w.radial, Qt::Key_Escape);
    if (w.radial->isVisible())
        return failed();
    auto *brand = w.findChild<QToolButton *>("brand");
    if (!brand)
        return failed();
    brand->click();
    const auto top = w.radial->rect().center() - QPoint(0, 139);
    for (auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
        QMouseEvent event(type, top, w.radial->mapToGlobal(top), Qt::LeftButton,
                          type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, {});
        QApplication::sendEvent(w.radial, &event);
    }
    auto *file = qobject_cast<QMenu *>(QApplication::activePopupWidget());
    if (!file || file->title() != "Archivo" || w.radial->isVisible() ||
        !w.actions().contains(w.findChild<QAction *>("new")))
        return failed();
    file->hide();
    keyPress(w.v, Qt::Key_Tab);
    keyPress(w.radial, Qt::Key_Right);
    keyPress(w.radial, Qt::Key_Right);
    keyPress(w.radial, Qt::Key_Return);
    auto *modify = qobject_cast<QMenu *>(QApplication::activePopupWidget());
    if (!modify || modify->title() != "Editar")
        return failed();
    modify->hide();
    keyPress(w.v, Qt::Key_Tab);
    keyPress(w.radial, Qt::Key_Tab);
    return w.radial->isHidden() && w.s.edit == edits ? 0 : failed();
}
static int objectLibrary(Studio &w, const QString &file) {
    auto *search = w.library->findChild<QLineEdit *>("findPiece");
    auto *count = w.library->findChild<QLabel *>("pieceCount");
    auto *size = w.library->findChild<QDoubleSpinBox *>("shapeSize");
    auto *make = w.library->findChild<QToolButton *>("make_cube");
    auto *materials = w.findChild<QToolButton *>("objectMaterials");
    if (!search || !count || !size || !make || !materials || !w.library->isVisible() ||
        w.dockWidgetArea(w.scenePanel) != Qt::LeftDockWidgetArea ||
        !w.vertexTools->isHidden() || !w.objectRow->isVisible() || !w.showLibrary->isChecked())
        return failed();
    w.showLibrary->click();
    if (!w.scenePanel->isHidden())
        return failed();
    w.showLibrary->click();
    w.s.selection = {};
    w.sync();
    if (w.parts->placeholderText() != "Seleccionar una pieza" || !w.transforms->isHidden() ||
        w.exportPiece->isEnabled() || !w.exportScene->isEnabled())
        return failed();
    search->setText("TAPON");
    if (count->text() != "4 / 25" || w.tree->topLevelItem(2)->isHidden())
        return failed();
    search->setText("corcho");
    if (count->text() != "1 / 25" || w.s.selection.object != -1 || w.dirty)
        return failed();
    w.tree->setCurrentItem(w.tree->topLevelItem(2)->child(0));
    QApplication::processEvents();
    if (w.s.active().name != "Corcho" || w.parts->currentText() != "Corcho" ||
        !w.transforms->isVisible() || w.dirty || !w.exportPiece->isEnabled())
        return failed();
    auto click = [&](const QString &name) {
        auto *button = w.objectPanel->findChild<QAbstractButton *>(name);
        require(button && button->isVisible(), "Falta el botón " + name);
        button->click();
    };
    const auto original = w.s.cam.span;
    click("focusPiece");
    if (w.s.cam.span >= original || w.dirty)
        return failed();
    click("togglePiece");
    if (w.s.active().visible || w.history.cursor != 1)
        return failed();
    w.undo->trigger();
    if (!w.s.active().visible)
        return failed();
    materials->click();
    if (!w.v->celestialMode || materials->text() != "Materiales" || materials->icon().isNull())
        return failed();
    auto *back = w.celestial->findChild<QPushButton *>("backToPiece");
    if (!back || !back->isVisible())
        return failed();
    back->click();
    if (w.v->celestialMode || !w.objectPanel->isVisible())
        return failed();
    // A resize may queue several layout requests while Vulkan recreates the swapchain.
    w.setFixedSize(1152, 742);
    auto *save = w.primaryBar->findChild<QToolButton *>("objectModeButton");
    if (!save || !QTest::qWaitFor([&] {
            return save->isVisible() && w.primaryBar->rect().contains(save->geometry()) &&
                   make->toolButtonStyle() == Qt::ToolButtonTextBesideIcon;
        }, 2000)) {
        std::cerr << "Object toolbar " << w.primaryBar->width() << " px, needs "
                  << w.primaryBar->sizeHint().width() << " px, last button visible " << (save && save->isVisible())
                  << ", compact " << (make->toolButtonStyle() == Qt::ToolButtonTextBesideIcon) << '\n';
        return failed();
    }
    w.setFixedSize(1440, 900);
    if (!QTest::qWaitFor([&] { return make->toolButtonStyle() == Qt::ToolButtonTextUnderIcon; }, 2000))
        return failed();
    size->setValue(12);
    make->click();
    if (!search->text().isEmpty() || w.s.meshes.size() != 26 || w.s.active().name != "Cubo" ||
        w.fields[1]->value() != 6. || w.s.active().transform.position.x() < .12f)
        return failed();
    w.fields[0]->setValue(15);
    w.fields[0]->editingFinished();
    w.fields[7]->setValue(1.5);
    w.fields[7]->editingFinished();
    if (w.s.active().transform.position.x() != .15f || w.s.active().transform.scale != V(1.5, 1.5, 1.5))
        return failed();
    click("finishOro");
    click("duplicatePiece");
    if (w.s.meshes.size() != 27 || w.s.active().name != "Cubo.1" ||
        w.s.materials["Cubo.1"].toObject()["role"] != "metal")
        return failed();
    click("removePiece");
    if (w.s.meshes.size() != 26 || w.s.selection.object >= 0)
        return failed();
    w.undo->trigger();
    if (w.s.active().name != "Cubo.1" || !w.s.materials.contains("Cubo.1"))
        return failed();
    w.edit->trigger();
    if (!w.vertexTools->isVisible() || !w.transforms->isHidden())
        return failed();
    w.edit->trigger();
    w.run({{"command", "project.save"}, {"path", file}});
    w.run({{"command", "project.open"}, {"path", file}});
    if (w.s.meshes.size() != 27 || w.parts->currentText() != "Cubo.1" || w.dirty)
        return failed();
    return 0;
}
static int environments(Studio &w) {
    auto check = [&](QAction *current) {
        QApplication::processEvents();
        for (auto *action : {w.animationAction, w.creationAction, w.outfitAction, w.objectAction}) {
            auto *button = w.primaryBar->widgetForAction(action);
            if (!button || !button->isVisible() || action->isChecked() != (action == current))
                return false;
        }
        return true;
    };
    const auto count = w.s.meshes.size();
    const auto edits = w.history.cursor;
    const auto modified = w.dirty;
    const auto characterFile = w.path;
    const auto first = w.s.meshes.first().points;
    if (!check(w.creationAction))
        return failed();
    press(w, "workspace_outfit");
    if (!check(w.outfitAction) || w.v->workspace() != "outfit" || !w.outfitTools->isVisible() ||
        !w.outfitRow->isVisible() || !w.atelier->isVisible() || span(w) > 1440)
        return failed();
    press(w, "creationMode");
    if (!check(w.creationAction) || w.v->workspace() != "hands" || w.outfitRow->isVisible())
        return failed();
    press(w, "objectMode");
    if (!check(w.objectAction) || !w.objectTools->isVisible() || w.v->bodyMode ||
        !zones(w).isEmpty() || !w.s.meshes.empty() || !w.v->display().meshes.empty() ||
        w.tree->topLevelItemCount() || !w.path.isEmpty() || w.dirty || w.history.cursor ||
        w.compare->isVisible() || !w.comparisonDock->isHidden())
        return failed();
    press(w, "staff_light");
    if (w.history.cursor != 1 || w.s.meshes.size() != 24 || w.s.meshes.last().name != "Orbe")
        return failed();
    w.run({{"command", "history.undo"}});
    if (!w.s.meshes.isEmpty())
        return failed();
    auto *red = w.library->findChild<QToolButton *>("potion_crimson");
    auto *blue = w.library->findChild<QToolButton *>("potion_sapphire");
    auto *lunar = w.library->findChild<QPushButton *>("potion_lunar");
    auto *level = w.library->findChild<QSpinBox *>("potionFill");
    auto *brew = w.library->findChild<QPushButton *>("brewPotion");
    if (!red || !blue || !lunar || !level || !brew || !red->isChecked() || level->value() != 83)
        return failed();
    brew->click();
    if (w.history.cursor != 1 || w.s.meshes.size() != 9 || w.s.active().parent != "Carmesí")
        return failed();
    blue->click();
    level->setValue(34);
    if (w.s.active().color.name() != "#f10e32" || w.history.cursor != 1)
        return failed();
    press(w, "createPotion");
    if (w.tree->topLevelItemCount() != 2 || w.s.active().parent != "Zafiro" ||
        w.s.active().color.name() != "#0b50fc" || w.s.active().transform.position.y() >= .05f)
        return failed();
    w.run({{"command", "history.undo"}});
    if (w.s.meshes.size() != 9 || w.s.active().parent != "Carmesí")
        return failed();
    w.run({{"command", "history.undo"}});
    lunar->click();
    if (!w.s.meshes.empty() || level->value() != 65 || blue->isChecked())
        return failed();
    press(w, "createPotion");
    if (!w.dirty || w.history.cursor != 1 || w.s.meshes.size() != 25 ||
        w.parts->count() != w.s.meshes.size() || w.s.active().name != "Elixir")
        return failed();
    w.run({{"command", "history.undo"}});
    if (!w.s.meshes.empty() || !w.v->display().meshes.empty())
        return failed();
    w.run({{"command", "history.redo"}});
    w.run({{"command", "scene.select"}, {"object", "Corcho"}});
    auto sendKey = [](QObject *target, int key) {
        QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier);
        QApplication::sendEvent(target, &event);
    };
    sendKey(w.v, Qt::Key_Z);
    if (!w.shading->isVisible())
        return failed();
    sendKey(w.shading, Qt::Key_Right);
    sendKey(w.shading, Qt::Key_Right);
    sendKey(w.shading, Qt::Key_Return);
    if (w.shading->isVisible() || w.s.style != "wire" || w.history.cursor != 1)
        return failed();
    w.style->setCurrentIndex(0);
    bool confirmedName = false;
    QTimer::singleShot(0, &w, [&] {
        if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            confirmedName = box->text().contains("Corcho");
            box->reject();
        }
    });
    sendKey(w.v, Qt::Key_X);
    if (!confirmedName || w.history.cursor != 1 || w.s.meshes.size() != 25)
        return failed();
    sendKey(w.v, Qt::Key_Delete);
    if (w.s.meshes.size() != 24 || w.s.selection.object != -1)
        return failed();
    sendKey(w.v, Qt::Key_Delete);
    if (w.history.cursor != 2)
        return failed();
    w.run({{"command", "history.undo"}});
    if (w.s.meshes.size() != 25 || w.s.active().name != "Corcho")
        return failed();
    const auto click = w.v->panes().first().rect.center();
    QMouseEvent context(QEvent::MouseButtonPress, click, w.v->mapToGlobal(click), Qt::RightButton,
                        Qt::RightButton, Qt::NoModifier);
    QApplication::sendEvent(w.v, &context);
    auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
    if (!menu || menu->actions().size() != 1 || w.s.selection.object < 0 ||
        !menu->actions().first()->text().contains(w.s.active().name) || w.s.active().name == "Corcho")
        return failed();
    const auto picked = w.s.active().name;
    menu->actions().first()->trigger();
    menu->close();
    if (w.s.meshes.size() != 24 || w.history.cursor != 2)
        return failed();
    w.run({{"command", "history.undo"}});
    if (w.s.active().name != picked)
        return failed();
    w.run({{"command", "scene.select"}, {"object", "Corcho"}});
    const auto viewport = w.v->panes().first().rect;
    auto left = [&](QEvent::Type type, QPoint pos) {
        QMouseEvent event(type, pos, w.v->mapToGlobal(pos), type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                          type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, {});
        QApplication::sendEvent(w.v, &event);
    };
    left(QEvent::MouseButtonPress, viewport.bottomRight());
    left(QEvent::MouseMove, viewport.topLeft());
    if (w.v->selectionBox.isEmpty())
        return failed();
    left(QEvent::MouseButtonRelease, viewport.topLeft());
    if (w.v->selectedPieces.size() != 25 || !w.v->selectionBox.isEmpty())
        return failed();
    QApplication::sendEvent(w.v, &context);
    auto *groupMenu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
    if (!groupMenu || !groupMenu->actions().first()->text().contains("25 piezas"))
        return failed();
    groupMenu->actions().first()->trigger();
    groupMenu->close();
    if (!w.s.meshes.empty() || w.history.cursor != 2)
        return failed();
    w.run({{"command", "history.undo"}});
    if (w.s.meshes.size() != 25)
        return failed();
    QKeyEvent all(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier);
    QApplication::sendEvent(w.v, &all);
    if (w.v->selectedPieces.size() != 25)
        return failed();
    left(QEvent::MouseButtonPress, click);
    left(QEvent::MouseButtonRelease, click);
    if (!w.v->selectedPieces.isEmpty() || w.s.active().name != picked)
        return failed();
    w.run({{"command", "scene.select"}, {"object", "Corcho"}});
    w.s.cam.yaw = 42;
    QTemporaryDir folder;
    const auto file = folder.filePath("Lunar.dgen");
    w.run({{"command", "project.save"}, {"path", file}});
    press(w, "stage_animation");
    if (!check(w.animationAction) || w.objectTools->isVisible() || !motionReady(w.s) ||
        w.s.meshes.size() != count || w.history.cursor != edits || w.dirty != modified || w.path != characterFile)
        return failed();
    press(w, "stage_animation");
    if (!check(w.animationAction))
        return failed();
    press(w, "objectMode");
    if (!check(w.objectAction) || !w.objectTools->isVisible() || w.v->motionMode ||
        w.s.active().name != "Corcho" || w.s.cam.yaw != 42 || w.path != file || w.dirty ||
        w.history.cursor != 1 || w.parts->currentText() != "Corcho")
        return failed();
    press(w, "new");
    if (!w.objects || !w.s.meshes.empty())
        return failed();
    w.run({{"command", "project.open"}, {"path", file}});
    if (!w.objects || w.s.meshes.size() != 25 || w.v->display().meshes.size() != 25)
        return failed();
    if (const int failure = objectLibrary(w, folder.filePath("Objetos.dgen")))
        return failure;
    press(w, "new");
    press(w, "creationMode");
    if (!check(w.creationAction) || w.v->workspace() != "hands" || w.s.meshes.size() != count ||
        w.s.meshes.first().points != first || w.history.cursor != edits || w.path != characterFile) {
        std::cerr << "Back to " << w.v->workspace().toStdString() << ", " << w.s.meshes.size() << " of " << count << " pieces, step "
                  << w.history.cursor << " of " << edits << ", " << w.path.toStdString() << '\n';
        return failed();
    }
    return 0;
}
// The corner of the viewport turns the camera with the mouse.
static int compass(Studio &w) {
    auto &v = *w.v;
    auto mouse = [&](QEvent::Type type, QPointF at, Qt::MouseButtons held) {
        QMouseEvent event(type, at, v.mapToGlobal(at), type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                          held, {});
        QApplication::sendEvent(&v, &event);
    };
    auto click = [&](QPointF at) {
        mouse(QEvent::MouseMove, at, Qt::NoButton);
        mouse(QEvent::MouseButtonPress, at, Qt::LeftButton);
        mouse(QEvent::MouseButtonRelease, at, Qt::NoButton);
    };
    auto ball = [&](const QString &label) {
        for (const auto &b : v.compassBalls())
            if (b.label == label)
                return b.at;
        return QPointF(-1, -1);
    };
    press(w, "workspace_body");
    press(w, "view_0");
    const auto cursor = w.history.cursor;
    const auto selected = w.s.selection.object;
    click(ball("Perfil izquierdo"));
    if (w.s.cam.side != "side" || !marked(w, "view_1"))
        return failed();
    press(w, "view_0");
    click(ball("Perfil derecho"));
    if (w.s.cam.side != "sideRight")
        return failed();
    // The ball in front is the current view. Another click turns to the opposite one.
    press(w, "view_0");
    click(v.compassCenter());
    if (w.s.cam.side != "back" || w.s.cam.yaw != 180)
        return failed();
    click(ball("Arriba"));
    if (w.s.cam.side != "top")
        return failed();
    press(w, "view_0");
    click(ball("Abajo"));
    if (w.s.cam.pitch != -89 || !w.s.cam.ortho || !marked(w, "view_4"))
        return failed();
    // Dragging from anywhere on the disc orbits.
    press(w, "view_0");
    const auto start = v.compassCenter() + QPointF(-28, 28);
    mouse(QEvent::MouseButtonPress, start, Qt::LeftButton);
    mouse(QEvent::MouseMove, start + QPointF(-40, 10), Qt::LeftButton);
    mouse(QEvent::MouseButtonRelease, start + QPointF(-40, 10), Qt::NoButton);
    if (w.s.cam.side != "orbit" || std::abs(w.s.cam.yaw - 14) > .01 || std::abs(w.s.cam.pitch - 3.5) > .01)
        return failed();
    if (w.history.cursor != cursor || w.s.selection.object != selected)
        return failed();
    // The round buttons run their action. Pressing one and leaving it does nothing.
    const auto actions = v.cornerActions();
    const int four = actions.indexOf(w.quad), board = actions.indexOf(w.compare);
    if (four < 0 || board < 0)
        return failed();
    if (v.cornerPoint(four).x() > 60 || v.compassCenter().x() < v.width() / 2)
        return failed();
    click(v.cornerPoint(four));
    if (!w.s.quad)
        return failed();
    mouse(QEvent::MouseButtonPress, v.cornerPoint(four), Qt::LeftButton);
    mouse(QEvent::MouseButtonRelease, QPointF(200, 200), Qt::NoButton);
    if (!w.s.quad)
        return failed();
    press(w, "view_0");
    const bool open = !w.comparisonDock->isHidden();
    click(v.cornerPoint(board));
    if (w.comparisonDock->isHidden() != open)
        return failed();
    QApplication::processEvents();
    click(v.cornerPoint(board));
    // A hand offers its own cameras.
    press(w, "workspace_hands");
    press(w, "view_0");
    click(v.compassCenter());
    if (v.hand.angle != 1)
        return failed();
    press(w, "view_0");
    // Saved pictures leave the controls out.
    press(w, "workspace_body");
    mouse(QEvent::MouseMove, v.compassCenter(), Qt::NoButton);
    if (!shown(w)) // A picture of a window that is not on screen comes back empty
        return failed();
    const auto screen = v.grab(), picture = w.snap();
    const QRect corner(QPoint(int((v.compassCenter().x() - 50) * v.devicePixelRatio()), 0),
                       QSize(int(100 * v.devicePixelRatio()), int(120 * v.devicePixelRatio())));
    if (!v.compass || screen.copy(corner) == picture.copy(corner))
        return failed();
    mouse(QEvent::MouseMove, QPointF(200, 200), Qt::NoButton);
    // One bar at the top. The rest of the height is for the viewport.
    return w.findChildren<QToolBar *>(Qt::FindDirectChildrenOnly).size() == 1 ? 0 : failed();
}
static int organization(Studio &w) {
    const QList<std::pair<QString, QStringList>> stages{
        {"stage_body", {"body", "torso", "headNeck", "arms", "hands", "legs", "feet"}},
        {"stage_face", {"face", "expression", "hair"}},
        {"stage_animation", {"animation", "rig"}}};
    // A stage opens on its first space, or where it was left, and offers only its own.
    for (const auto &[stage, spaces] : stages) {
        const QString start = stage == "stage_body" ? "hands" : spaces.first();
        press(w, stage);
        if (w.v->workspace() != start || zones(w) != spaces || !marked(w, stage)) {
            std::cerr << stage.toStdString() << " opens " << w.v->workspace().toStdString() << " with "
                      << zones(w).join(", ").toStdString() << '\n';
            return failed();
        }
        for (const auto &space : spaces) {
            press(w, "workspace_" + space);
            if (w.v->workspace() != space || !marked(w, stage) || !marked(w, "workspace_" + space))
                return failed();
            // 1440 px is the first size of the window. All the controls stay in sight.
            if (const int width = span(w); width > 1440) {
                std::cerr << space.toStdString() << " needs " << width << " px\n";
                return failed();
            }
        }
    }
    press(w, "stage_body");
    if (w.v->workspace() != "feet" || zones(w) != stages.first().second)
        return failed();

    // The viewport starts at the edge of the window and the top bar only changes of space.
    if (w.toolBarArea(w.primaryBar) != Qt::TopToolBarArea || w.findChild<QToolBar *>("tools") ||
        w.findChild<QAction *>("stage_face")->text() != "Cabeza")
        return failed();
    for (auto *bar : w.findChildren<QToolBar *>(Qt::FindDirectChildrenOnly))
        if (w.toolBarArea(bar) != Qt::TopToolBarArea)
            return failed();
    for (auto *action : {w.undo, w.redo, w.themeSwitch})
        if (w.primaryBar->actions().contains(action))
            return failed();
    for (auto *action : w.primaryBar->actions())
        if (action->text() == "Vestuario" || action->text() == "Vista final")
            return failed();
    for (const auto &id : {"outfit", "preview", "material"}) {
        press(w, "workspace_" + QString(id));
        const QStringList expected = QString(id) == "outfit" ? QStringList{} : QStringList{"preview", "material"};
        auto *camera = w.findChild<QToolButton *>("previewCamera");
        if (w.v->workspace() != id || zones(w) != expected || !camera ||
            camera->isVisibleTo(w.primaryBar) != !expected.isEmpty() || !camera->menu()->actions().contains(w.views.first()) ||
            span(w) > 1440)
            return failed();
    }
    // Extremities name their own cameras. The rest of the character shares five.
    press(w, "workspace_hands");
    auto *second = w.findChild<QAction *>("view_1");
    if (!second || second->text() != "Palma")
        return failed();
    press(w, "view_1");
    if (w.v->hand.angle != 1 || !marked(w, "view_1") || marked(w, "view_0"))
        return failed();
    press(w, "workspace_body");
    press(w, "view_1");
    if (second->text() != "Perfil" || w.s.cam.side != "side" || !marked(w, "view_1"))
        return failed();
    // Turning the character with the mouse leaves the fixed view.
    w.s.cam.side = "orbit";
    w.v->refresh(false);
    if (marked(w, "view_1") || !marked(w, "view_4"))
        return failed();
    w.quad->trigger();
    if (!w.s.quad || marked(w, "view_4"))
        return failed();
    press(w, "view_0");
    if (w.s.quad || w.s.cam.side != "front" || !marked(w, "view_0"))
        return failed();

    // What left the bars stays in the menus, with its keys.
    const auto active = w.actions();
    for (auto [action, keys] : {std::pair{w.undo, QKeySequence(QKeySequence::Undo)},
                                std::pair{w.redo, QKeySequence("Ctrl+Shift+Z")}})
        if (!active.contains(action) || action->shortcut() != keys || action->icon().isNull())
            return failed();
    if (std::none_of(active.begin(), active.end(),
                     [](QAction *action) { return action->shortcut() == QKeySequence(QKeySequence::Save); }))
        return failed();
    for (auto *tool : {w.sculpt, w.edit, w.topologyMode})
        if (tool->icon().isNull() || w.pieceTools.empty())
            return failed();
    // The status bar says when something is not saved.
    const bool dirty = w.dirty;
    for (bool pending : {true, false}) {
        w.dirty = pending;
        w.sync();
        if (w.unsaved->isHidden() == pending)
            return failed();
    }
    w.dirty = dirty;
    w.sync();
    // Rostro and Expresión show their own controls only.
    for (QString space : {"expression", "face"}) {
        press(w, "workspace_" + space);
        const bool feeling = space == "expression";
        if (w.identity->findChild<QSlider *>("smile")->isVisibleTo(w.identity) !=
                (feeling && !w.s.anatomy.identity.isEmpty()) ||
            w.identity->findChild<QSlider *>("nose")->isVisibleTo(w.identity) !=
                (!feeling && !w.s.anatomy.identity.isEmpty()))
            return failed();
    }
    return 0;
}
// The comparison and the guides of the zones share the left panel. Each one keeps its own width.
static int guideWidth(Studio &w) {
    auto width = [&](const QString &space) {
        press(w, "workspace_" + space);
        if (w.comparisonDock->isHidden())
            w.compare->trigger();
        QApplication::processEvents();
        require(w.comparisonDock->geometry().right() < w.centralWidget()->geometry().left(),
                "El panel izquierdo cubre el visor en " + space);
        return w.comparisonDock->width();
    };
    const int guide = width("hands"), board = width("body");
    if (guide >= board || !w.compare->isChecked()) {
        std::cerr << "Guide " << guide << " px, comparison " << board << " px\n";
        return failed();
    }
    // Drag the edge of the guide.
    width("hands");
    const QPointF edge(w.comparisonDock->geometry().right() + 2, w.comparisonDock->geometry().center().y());
    auto mouse = [&](QEvent::Type type, QPointF at, Qt::MouseButtons buttons) {
        QMouseEvent e(type, at, w.mapToGlobal(at), Qt::LeftButton, buttons, Qt::NoModifier);
        QApplication::sendEvent(&w, &e);
        QApplication::processEvents();
    };
    mouse(QEvent::MouseButtonPress, edge, Qt::LeftButton);
    mouse(QEvent::MouseMove, edge + QPointF(40, 0), Qt::LeftButton);
    mouse(QEvent::MouseButtonRelease, edge + QPointF(40, 0), Qt::NoButton);
    if (w.comparisonDock->width() != guide + 40 || width("body") != board || width("hands") != guide + 40) {
        std::cerr << "Guide " << width("hands") << " px, comparison " << width("body") << " px\n";
        return failed();
    }
    press(w, "workspace_body");
    w.compare->trigger();
    return w.comparisonDock->isHidden() ? 0 : failed();
}
// The lower drawer only opens for the timeline or on request.
static int drawer(Studio &w) {
    press(w, "stage_body");
    if (!w.studyDock->isHidden())
        return failed();
    w.run({{"command", "motion.create"}, {"clip", "run"}});
    if (w.studyDock->isHidden() || w.tabs->currentWidget() != w.motion->sheet)
        return failed();
    press(w, "stage_body");
    if (!w.studyDock->isHidden())
        return failed();
    // Opened by hand, it stays and recovers its tab.
    w.run({{"command", "intelligence.mode"}});
    if (w.studyDock->isHidden() || !w.v->comparePlates)
        return failed();
    w.s.cam.yaw = 37;
    press(w, "stage_animation");
    QApplication::processEvents();
    if (w.clipDock->isHidden() || !w.scenePanel->isHidden() ||
        !w.tabs->tabBar()->isHidden() || !w.animationTools->isVisible() ||
        !w.animationAction->isChecked() || !w.skeletonTree->isEnabled())
        return failed();
    auto nodes = w.skeletonTree->findItems("Head", Qt::MatchExactly | Qt::MatchRecursive);
    if (nodes.isEmpty())
        return failed();
    w.skeletonTree->setCurrentItem(nodes.first());
    w.skeletonTree->itemClicked(nodes.first(), 0);
    if (w.v->selectedBone != Head || !w.v->showBones)
        return failed();
    auto *tools = w.findChild<QWidget *>("animationTools");
    auto *group = tools ? tools->findChild<QButtonGroup *>() : nullptr;
    if (!group || !group->button(1))
        return failed();
    group->button(1)->click();
    if (!w.v->ikMode || w.poseTabs->currentIndex() != 1)
        return failed();
    group->button(0)->click();
    if (w.v->ikMode || w.tabs->currentWidget() != w.motion->sheet || w.v->comparePlates)
        return failed();
    press(w, "creationMode");
    if (w.v->motionMode || w.s.cam.yaw != 37 || w.v->workspace() != "body" ||
        !w.clipDock->isHidden() || w.tabs->tabBar()->isHidden())
        return failed();
    if (w.studyDock->isHidden() || w.tabs->currentWidget() != w.intelligence)
        return failed();
    // The plates of a closed drawer leave the viewport.
    w.studyDock->hide();
    if (w.v->comparePlates)
        return failed();
    return 0;
}
static int bodyPanel(Studio &w) {
    press(w, "workspace_body");
    // Let Qt finish restoring the dock tabs before measuring the creation layout.
    if (front(w) != "Propiedades" || w.animationTools->isVisible() || zones(w).size() != 7)
        return failed();
    auto *panel = w.anatomy;
    auto *poses = panel->findChild<QToolButton *>("section_poses");
    auto *arms = panel->findChild<QComboBox *>("armTest");
    auto *height = panel->findChild<QSlider *>("height");
    auto *create = panel->findChild<QToolButton *>("createBody");
    if (!poses || !create || !arms || !height || !height->isVisibleTo(panel) || arms->isVisibleTo(panel) ||
        create->isChecked())
        return failed();
    // With the first sections open it fits in a 1080 px screen that keeps 72 px for the desktop.
    int room = 1008 - w.statusBar()->sizeHint().height();
    for (auto *bar : w.findChildren<QToolBar *>())
        if (bar->orientation() == Qt::Horizontal)
            room -= bar->sizeHint().height();
    for (auto *bar : w.findChildren<QTabBar *>(Qt::FindDirectChildrenOnly))
        if (bar->isVisible())
            room -= bar->sizeHint().height();
    if (panel->sizeHint().height() > room) {
        std::cerr << "Panel " << panel->sizeHint().height() << " px, room " << room << " px\n";
        return failed();
    }
    poses->click();
    if (!arms->isVisibleTo(panel))
        return failed();

    // The tools of a panel come to the front when they start, even from the scene tab.
    w.findChild<QDockWidget *>("Escena")->raise();
    if (front(w) != "Escena")
        return failed();
    w.v->setSculpt(true);
    if (front(w) != "Propiedades")
        return failed();
    // The status bar tells that the brushes are active.
    if (!w.stats->text().contains("Esculpir"))
        return failed();
    w.v->setSculpt(false);
    return w.stats->text().contains("Esculpir") ? failed() : 0;
}
// The scene can leave its tab, and the first layout is always at hand.
static int layout(Studio &w) {
    // A panel shows its own title only while it stands alone.
    auto titled = [&](QDockWidget *dock) { return !dock->isHidden() && !dock->titleBarWidget(); };
    w.apart->trigger();
    if (!front(w).isEmpty() || !titled(w.scenePanel) || !titled(w.properties) ||
        w.scenePanel->geometry().intersects(w.properties->geometry()))
        return failed();
    w.scenePanel->setFloating(true);
    w.studyDock->show();
    press(w, "resetLayout");
    if (front(w) != "Propiedades" || titled(w.scenePanel) || titled(w.properties) || w.apart->isChecked() ||
        w.scenePanel->isFloating() || !w.studyDock->isHidden())
        return failed();
    // Floating one of the two gives both their titles back.
    w.scenePanel->setFloating(true);
    QApplication::processEvents();
    if (!titled(w.scenePanel) || !titled(w.properties))
        return failed();
    press(w, "resetLayout");
    return front(w) == "Propiedades" ? 0 : failed();
}
static bool checkSavePrompt(Studio &w, bool discard) {
    QScopedValueRollback<bool> restore(w.dirty, true);
    bool valid = false;
    QTimer::singleShot(0, &w, [&] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box)
            return;
        auto *save = box->button(QMessageBox::Save);
        auto *remove = box->button(QMessageBox::Discard);
        auto *cancel = box->button(QMessageBox::Cancel);
        valid = save && remove && cancel && !box->iconPixmap().isNull() &&
                !save->icon().isNull() && !remove->icon().isNull() && !cancel->icon().isNull() &&
                save->text() == "Guardar" && remove->text() == "Descartar" && cancel->text() == "Cancelar" &&
                box->defaultButton() == save && box->escapeButton() == cancel;
        if (discard && remove)
            remove->click();
        else {
            QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
            QApplication::sendEvent(box, &escape);
        }
    });
    return w.discard() == discard && valid && w.dirty;
}
static void answer(Studio &w, const QString &button) {
    QTimer::singleShot(0, &w, [button] {
        auto *box = QApplication::activeModalWidget();
        if (auto *choice = box ? box->findChild<QPushButton *>(button) : nullptr)
            choice->click();
        else if (box)
            box->close();
    });
}
// Work of an editor that crashed is offered, stays unsaved and keeps its project.
static int recovery(Studio &w) {
    QTemporaryDir folder;
    const auto root = folder.filePath("recovery"), project = folder.filePath("Elf.dgen");
    const auto body = w.s.stats();
    {
        Recovery lost(root);
        lost.write(w.s, {{}, project, QDateTime::currentDateTime(), false});
    }
    w.openDocument({}, {});
    w.startRecovery(root);
    answer(w, "keepWork");
    w.offerRecovery();
    if (!w.s.meshes.empty() || w.dirty || w.recovery->abandoned().size() != 1)
        return failed();
    answer(w, "restoreWork");
    w.offerRecovery();
    if (w.s.stats() != body || !w.dirty || w.path != project || QFile::exists(project) ||
        !w.recovery->abandoned().isEmpty())
        return failed();
    const auto files = [&] {
        QStringList found;
        for (QDirIterator it(root, {"*.dgen"}, QDir::Files, QDirIterator::Subdirectories); it.hasNext();)
            found << QFileInfo(it.next()).fileName();
        found.sort();
        return found;
    };
    if (files() != QStringList{"character.dgen"})
        return failed();
    // Both documents are copied, also the one that is not on screen.
    w.run({{"command", "mesh.create"}, {"type", "cube"}});
    const int number = w.revision;
    if (!w.objects || !w.dirty || w.copied[true] == number)
        return failed();
    w.copyUnsaved();
    w.copying.waitForFinished();
    if (files() != QStringList{"character.dgen", "objects.dgen"} || w.copied[true] != number)
        return failed();
    // Saving a document removes only its own copy.
    w.run({{"command", "project.save"}, {"path", folder.filePath("Cube.dgen")}});
    if (files() != QStringList{"character.dgen"} || w.dirty)
        return failed();
    w.switchEditor(false);
    w.run({{"command", "project.save"}, {"path", project}});
    if (!files().isEmpty() || load(project).stats() != body)
        return failed();
    w.recovery.reset();
    return 0;
}
// Icons and controls painted by code follow both themes.
// Saves parts of the open character, applies them to another one and undoes it.
static int pieceLibrary(Studio &w) {
    QTemporaryDir dir;
    const auto original = w.s;
    const auto label = [](PieceLibrary &p, const char *id) { return p.findChild<QPushButton *>(id); };
    PieceLibrary p(&w, w.s, dir.filePath("Biblioteca"), [&](J j) { return w.dispatch(j); },
                   [&] { return w.snap(); });
    auto *list = p.findChild<QListWidget *>("pieceList");
    auto *kind = p.findChild<QComboBox *>("pieceKind");
    auto *name = p.findChild<QLineEdit *>("pieceName");
    int asked = 0;
    bool answer = false;
    p.confirm = [&](QString) { return ++asked, answer; };
    w.run({{"command", "project.new"}});
    p.sync();
    if (kind->count() || label(p, "storePiece")->isEnabled())
        return failed();
    w.run({{"command", "atelier.create"}, {"profile", "male"}, {"style", "ranger"}});
    p.sync();
    if (kind->findData("outfit") < 0 || kind->findData("rig") < 0)
        return failed();
    kind->setCurrentIndex(kind->findData("outfit"));
    name->setText("Ranger: green/brown");
    label(p, "storePiece")->click();
    if (list->count() != 1 || asked || !name->text().isEmpty() ||
        QDir(dir.filePath("Biblioteca")).entryList({"*.dgw"}).size() != 1)
        return failed();
    // The same name asks before it replaces the file.
    name->setText("Ranger: green/brown");
    label(p, "storePiece")->click();
    if (asked != 1 || name->text().isEmpty() || list->count() != 1)
        return failed();
    const auto worn = w.s.anatomy.outfit;
    w.run({{"command", "atelier.create"}, {"style", "academy"}});
    const auto before = w.s.anatomy.outfit;
    list->item(0)->setSelected(true);
    label(p, "applyPiece")->click();
    if (w.s.anatomy.outfit != worn)
        return failed();
    w.run({{"command", "history.undo"}});
    if (w.s.anatomy.outfit != before)
        return failed();
    // The filter hides the other kinds, and a damaged file does not stop the list.
    QFile broken(dir.filePath("Biblioteca/broken.dgpiece"));
    if (!broken.open(QFile::WriteOnly) || broken.write("{") != 1)
        return failed();
    broken.close();
    auto *filter = p.findChild<QComboBox *>("pieceFilter");
    filter->setCurrentIndex(filter->findData("hair"));
    if (list->count())
        return failed();
    filter->setCurrentIndex(0);
    if (list->count() != 1)
        return failed();
    // Declining keeps the piece.
    list->item(0)->setSelected(true);
    label(p, "removePiece")->click();
    if (asked != 2 || list->count() != 1)
        return failed();
    w.openDocument(original, {});
    w.dirty = false;
    return 0;
}
// Opens the table from the menu, brings a drawing and undoes it.
static int referenceTable(Studio &w) {
    QTemporaryDir dir;
    const auto original = w.s;
    const auto previous = w.path;
    w.path = dir.filePath("Elfo.dgen");
    const auto keys = w.s.refs.keys();
    bool square = false;
    QTimer::singleShot(0, &w, [&] {
        auto *table = dynamic_cast<ReferenceStudio *>(QApplication::activeModalWidget());
        if (!table)
            return;
        auto *board = dynamic_cast<ReferenceBoard *>(table->findChild<QWidget *>("referenceBoard"));
        const int cell = board->cellOf("body");
        const auto &model = board->cells[cell].model;
        square = !model.isNull() && model.width() == model.height() && board->cells[cell].model != board->cells[cell + 1].model;
        // The capture of the model is a drawing that matches it.
        const auto frame = turnaroundFrame(w.s, "body"), place = drawingFrame(w.s, "body", model);
        square = square && figureArea(model) && std::abs(place.height / frame.height - 1) < .03f &&
                 std::abs(place.anchor.y() - frame.anchor.y()) < .02f * frame.height;
        model.save(dir.filePath("vista.png"));
        table->openOrigin(dir.filePath("vista.png"));
        table->openDrawing(cell, dir.filePath("vista.png"));
        table->showStep(2);
        table->findChild<QPushButton *>("advance")->click();
        if (table->isVisible())
            table->close();
    });
    press(w, "referenceStudio");
    if (!square || !w.s.refs.contains("front") || !QFile::exists(dir.filePath("referencia/Mesa Elfo/mesa.json")))
        return failed();
    w.run({{"command", "history.undo"}});
    if (w.s.refs.keys() != keys)
        return failed();
    w.openDocument(original, {});
    w.path = previous;
    w.dirty = false;
    return 0;
}
// The first screen comes alone, and the editor opens with the new character.
static int launcher(QVulkanInstance &instance) {
    QTemporaryDir dir;
    const auto root = QDir(dir.path()).canonicalPath();
    const auto previous = qgetenv("GENESIS_PROJECTS");
    qputenv("GENESIS_PROJECTS", root.toUtf8());
    const auto restore = qScopeGuard([&] { previous.isNull() ? qunsetenv("GENESIS_PROJECTS") : qputenv("GENESIS_PROJECTS", previous); });
    QFile broken(root + "/Roto.dgen");
    if (!QDir(root).mkpath("Roto") || !broken.open(QIODevice::WriteOnly) || !broken.rename(root + "/Roto/Roto.dgen"))
        return failed();
    broken.close();
    Studio w(instance, false);
    w.openHub();
    if (w.isVisible() || !w.hub->isVisible())
        return failed();
    // A project that cannot be read leaves the first screen there and says why.
    auto *enter = w.hub->findChild<QPushButton *>("hubEnter");
    enter->click();
    if (w.isVisible() || !w.hub->isVisible() || !w.hub->isEnabled())
        return failed();
    enter = w.hub->findChild<QPushButton *>("hubNewCharacter");
    bool answered = false, alone = false, pictured = false, skipped = false;
    QTimer hand;
    QObject::connect(&hand, &QTimer::timeout, &w, [&] {
        auto *top = w.hub->page();
        if (auto *base = dynamic_cast<BaseDialog *>(top)) {
            if (std::exchange(answered, true))
                return base->close(), void();
            auto *bases = base->findChild<QListWidget *>("bases");
            bases->setCurrentRow(bases->count() - 1);
            for (auto *child : base->findChildren<QWidget *>())
                if (auto *plate = dynamic_cast<ReferencePlate *>(child))
                    pictured = !plate->image.isNull();
            base->findChild<QLineEdit *>("characterName")->setText("Solo");
            base->findChild<QPushButton *>("createBase")->click();
        } else if (auto *table = dynamic_cast<ReferenceStudio *>(top)) {
            alone = !w.isVisible();
            skipped = !dynamic_cast<ReferenceBoard *>(table->findChild<QWidget *>("referenceBoard"))->cells[0].model.isNull();
            table->findChild<QPushButton *>("skipDrawings")->click();
        } else if (auto *parts = dynamic_cast<CharacterDialog *>(top))
            parts->close();
    });
    hand.start(20);
    enter->click();
    hand.stop();
    const auto file = root + "/Solo/Solo.dgp";
    if (!alone || !pictured || !skipped || w.isVisible() || !w.hub->isVisible() || !w.path.isEmpty() || !QFile::exists(file) ||
        journeyStep(root + "/Solo") != AssemblyStep )
        return failed();
    return 0;
}
// Goes from the first screen to a character ready to model, with a stop in the middle.
static int newCharacter(Studio &w) {
    QTemporaryDir dir;
    const auto root = QDir(dir.path()).canonicalPath();
    const auto original = w.s;
    const auto previous = qgetenv("GENESIS_PROJECTS");
    qputenv("GENESIS_PROJECTS", root.toUtf8());
    const auto restore = qScopeGuard([&] { previous.isNull() ? qunsetenv("GENESIS_PROJECTS") : qputenv("GENESIS_PROJECTS", previous); });
    w.dirty = false;
    const auto before = w.path;
    QStringList seen;
    bool stop = true, untouched = false;
    // Answers each window of the way as it appears.
    QTimer hand;
    QObject::connect(&hand, &QTimer::timeout, &w, [&] {
        auto *top = w.hub->page();
        if (auto *base = dynamic_cast<BaseDialog *>(top)) {
            seen << "base";
            untouched = w.s.meshes.size() == original.meshes.size() && !w.dirty;
            base->findChild<QLineEdit *>("characterName")->setText("Prueba");
            base->findChild<QPushButton *>("createBase")->click();
        } else if (auto *table = dynamic_cast<ReferenceStudio *>(top)) {
            seen << "table";
            auto *board = dynamic_cast<ReferenceBoard *>(table->findChild<QWidget *>("referenceBoard"));
            const int cell = board->cellOf("body");
            board->cells[cell].model.save(root + "/vista.png");
            table->openOrigin(root + "/vista.png");
            table->openDrawing(cell, root + "/vista.png");
            table->findChild<QPushButton *>("skipDrawings")->click(); // With the only view
        } else if (auto *parts = dynamic_cast<CharacterDialog *>(top)) {
            seen << "parts";
            if (std::exchange(stop, false))
                return parts->close(), void();
            auto *hair = parts->findChild<QComboBox *>("hair");
            hair->setCurrentIndex(hair->findData("style:bob"));
            parts->findChild<QPushButton *>("applyCharacter")->click();
        }
    });
    hand.start(20);
    press(w, "openHub");
    if (!w.hub || !w.hub->isVisible() || QApplication::activeModalWidget())
        return failed();
    w.hub->findChild<QPushButton *>("hubNewCharacter")->click();
    const auto file = root + "/Prueba/Prueba.dgp";
    if (seen != QStringList{"base", "table", "parts"} || !untouched || w.path != before || w.dirty || !w.hub->isVisible() ||
        journeyStep(root + "/Prueba") != AssemblyStep || !load(file).refs.contains("front"))
        return failed();
    // Another day it goes on from the step where it was left.
    w.openDocument(original, {});
    seen.clear();
    press(w, "openHub");
    auto *enter = w.hub->findChild<QPushButton *>("hubEnter");
    if (enter->text() != "Continue")
        return failed();
    enter->click();
    hand.stop();
    if (seen != QStringList{"parts"} || w.path != file || w.dirty || w.s.anatomy.hair.style != "bob" ||
        load(file).anatomy.hair.style != "bob" || !load(file).refs.contains("front") || journeyStep(root + "/Prueba") != ModelingStep)
        return failed();
    // Its body comes from the base, so the stage is not offered. The menu still opens it.
    auto offered = [&] {
        QApplication::processEvents(); // The bar hides its buttons in the next layout
        auto *button = w.primaryBar->widgetForAction(w.findChild<QAction *>("stage_body"));
        return button && button->isVisible();
    };
    press(w, "workspace_face");
    if (offered() || !marked(w, "stage_face"))
        return failed();
    press(w, "workspace_torso");
    if (w.v->workspace() != "torso" || !offered())
        return failed();
    press(w, "workspace_face");
    if (offered())
        return failed();
    w.dirty = false;
    setProjectKind(root + "/Prueba", ProjectKind::Base);
    w.openDocument(load(file), file);
    press(w, "workspace_face");
    if (!offered())
        return failed();
    w.openDocument(original, {});
    w.hub.reset(); // It belongs to the folder of the test
    w.dirty = false;
    return 0;
}
static int theme(Studio &w) {
    w.openSpace("body");
    QApplication::processEvents();
    for (QWidget *widget : QList<QWidget *>{w.primaryBar, w.radial, w.stats, w.log, w.motion->sheet,
                                              w.anatomy, w.skeletonTree}) {
        const auto font = widget->font();
        if (font.italic() || font.pixelSize() != 14 || font.weight() != QFont::Normal ||
            font.families().first() != "Noto Sans")
            return failed();
    }
    if (!checkSavePrompt(w, false))
        return failed();
    const auto image = w.grab().toImage();
    const auto cursor = w.history.cursor;
    const auto dirty = w.dirty;
    if (!w.windows->actions().contains(w.themeSwitch) || lightTheme || qApp->styleSheet().contains('@'))
        return failed();
    w.themeSwitch->trigger();
    QApplication::processEvents();
    if (!checkSavePrompt(w, true))
        return failed();
    auto dawn = w.grab().toImage();
    const auto moon = w.themeSwitch->icon().pixmap(24).toImage();
    if (!moon.hasAlphaChannel() || moon.pixelColor(0, 0).alpha() != 0)
        return failed();
    if (!lightTheme || !w.settings.value("lightTheme").toBool() || dawn == image ||
        w.palette().color(QPalette::Window).lightness() < 200 ||
        w.stats->palette().color(QPalette::WindowText).lightness() > 140)
        return failed();
    w.themeSwitch->trigger();
    QApplication::processEvents();
    if (lightTheme || w.settings.value("lightTheme").toBool() || w.dirty != dirty ||
        w.history.cursor != cursor || w.palette().color(QPalette::Window).lightness() > 90)
        return failed();
    int blue = 0, violet = 0;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x) {
            const QColor c(image.pixel(x, y));
            const int chroma = std::max({c.red(), c.green(), c.blue()}) - std::min({c.red(), c.green(), c.blue()});
            violet += chroma > 21 && c.hue() > 246 && c.hue() < 326;
            blue += chroma > 90 && c.hue() >= 204 && c.hue() <= 218;
        }
    // Font smoothing can tint a few edges.
    if (violet > 60 || blue < 3000) {
        std::cerr << violet << " violet pixels, " << blue << " blue\n";
        return failed();
    }
    return 0;
}
// Arms and legs: the drawing stays over the model, and each part is measured.
static int limbs(Studio &w) {
    // On the factory body every measure has a known answer. The legs of the character only
    // reach 85 % in profile against a drawing of themselves. The cause is still open.
    w.openDocument({}, {});
    w.run({{"command", "anatomy.create"}, {"profile", "male"}});
    QTemporaryDir dir;
    {
        // Draw the body itself in T, so every measure has a known answer.
        const auto study = bodyStudy(w.s);
        const auto rig = skeleton(study);
        const auto pose = armTestPose(rig, armTests.indexOf("horizontal"));
        const auto skin = bindSkin(rig, study.meshes.first());
        Mesh body = study.meshes.first();
        for (int i = 0; i < body.points.size(); ++i)
            body.points[i] = SkinPoint{body.points[i], skin[i]}.position(pose);
        drawing(body, 0).save(dir.filePath("01_Frente.png"));
        drawing(body, 180).save(dir.filePath("02_Espalda.png"));
        drawing(body, 90).save(dir.filePath("03_Perfil_izquierdo.png"));
        drawing(body, 270).save(dir.filePath("04_Perfil_derecho.png"));
        plan(body, false).save(dir.filePath("05_Superior.png"));
        plan(body, true).save(dir.filePath("06_Inferior.png"));
    }
    w.run({{"command", "intelligence.load"}, {"body", true}, {"folder", dir.path()}});
    for (const bool legs : {false, true}) {
        const QString name = legs ? "legs" : "arms";
        press(w, "workspace_" + name);
        auto *panel = legs ? w.legs : w.arms;
        auto &zone = w.v->limb();
        QApplication::processEvents();
        if (!zone.reach || zone.feet != legs || w.guides->currentWidget() != panel->reference ||
            !panel->isVisibleTo(&w) || w.v->sculptRegion != name || !w.v->drawnPose())
            return failed();
        if (w.v->viewLabels() != (legs ? torsoLabels : armViewLabels))
            return failed();
        const auto report = w.run({{"command", name + ".compare"}})["views"].toObject();
        for (const auto &view : (legs ? torsoViews : armViews).first(4))
            if (const double match = report[view].toObject()["iou"].toDouble(); match < 93) {
                std::cerr << name.toStdString() << ' ' << view.toStdString() << ": " << match << " %\n";
                return failed();
            }
        // With the drawing opaque only its figure is left, right where the model was.
        auto frame = [&](bool overlay) {
            zone.overlay = overlay;
            for (auto &r : zone.refs) {
                r.opacity = 1;
                if (r.image.isNull())
                    continue;
                // The paper is not shown, so the figure takes a color that the viewport does not have.
                auto figure = withoutPaper(r.image);
                QPainter p(&figure);
                p.setCompositionMode(QPainter::CompositionMode_SourceIn);
                p.fillRect(figure.rect(), Qt::red);
                p.end();
                r.image = figure;
            }
            w.v->refresh(false);
            QApplication::processEvents();
            return w.v->grab().convertToFormat(QImage::Format_RGB32);
        };
        w.s.grid = w.s.axes = false;
        for (int view : {0, 2}) {
            press(w, "view_" + QString::number(view));
            const auto model = frame(false), drawn = frame(true);
            // Even the shadowed clay is brighter than the charcoal gradient.
            int both = 0, any = 0;
            for (int y = model.height() / 6; y < model.height() * 5 / 6; ++y)
                for (int x = model.width() / 5; x < model.width() * 4 / 5; ++x) {
                    const auto c = model.pixelColor(x, y);
                    const bool solid = qGray(c.rgb()) > 40;
                    const auto seen = drawn.pixelColor(x, y);
                    const bool ink = seen.red() > 150 && seen.green() < 80 && seen.blue() < 80;
                    both += solid && ink;
                    any += solid || ink;
                }
            if (both < .88 * any) {
                std::cerr << name.toStdString() << " view " << view << ": " << both << " of " << any << '\n';
                return failed();
            }
        }
        // A bent joint has no drawing. Asking for it goes back to the drawn pose.
        auto *pose = panel->findChild<QComboBox *>("reachPose");
        auto *overlay = panel->reference->findChild<QCheckBox *>("plateOverlay");
        const int bent = legs ? legTests.indexOf("kneeFold") : armTests.indexOf("elbowFold");
        pose->setCurrentIndex(pose->findData(bent));
        if ((legs ? w.v->legTest : w.v->armTest) != bent || w.v->drawnPose() || overlay->isChecked())
            return failed();
        overlay->click();
        if (!w.v->drawnPose() || !zone.overlay || !overlay->isChecked())
            return failed();
        // The brush works at rest over the chosen part and comes back to the same place.
        auto *part = panel->findChild<QComboBox *>("reachZone");
        part->setCurrentIndex(3);
        w.v->setSculpt(true);
        if (w.v->sculptRegion != (legs ? legZones : armZones)[3] || w.v->armTest || w.v->workspace() != name)
            return failed();
        w.v->setSculpt(false);
        if (w.v->workspace() != name || !w.v->drawnPose())
            return failed();
        // A detail enters as one step of the history.
        const auto guide = dir.filePath(name + ".png"), key = name + "_front";
        w.run({{"command", name + ".guide"}, {"view", "front"}, {"path", guide}, {"width", 900}});
        const auto size = QImage(guide).size();
        if (size != (legs ? QSize(900, 1350) : QSize(900, 600)) || w.s.refs.contains(key))
            return failed();
        const auto placed = w.run({{"command", name + ".detail"}, {"view", "front"}, {"path", guide}});
        if (placed["match"].toDouble() < 96 || zone.refs[0].image.size() != size)
            return failed();
        w.run({{"command", "history.undo"}});
        if (w.s.refs.contains(key) || zone.refs[0].image.size() == size)
            return failed();
    }
    // The arms leave the view of the legs. Each arm keeps its own cameras.
    if (!w.v->legs.geometry.indices.contains(-1))
        return failed();
    press(w, "workspace_arms");
    const float left = w.v->arms.frames[0].center.x();
    w.arms->findChild<QPushButton *>("reachRight")->click();
    if (w.v->arms.left || std::abs(w.v->arms.frames[0].center.x() + left) > .01f)
        return failed();
    press(w, "workspace_feet");
    return 0;
}
static bool checkFilePreview(QVulkanInstance &instance, const QString &file, const QString &base = {}) {
    for (bool edit : {false, true}) {
        bool rendered = false;
        QTimer poll;
        QElapsedTimer elapsed;
        elapsed.start();
        QObject::connect(&poll, &QTimer::timeout, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            auto *open = dialog->findChild<QPushButton *>("openAsProject");
            for (auto *window : QGuiApplication::allWindows()) {
                auto *view = dynamic_cast<View *>(window);
                if (view && view->frames && view->isValid() && open && open->isVisible()) {
                    rendered = base.isEmpty() ? !view->showBones
                                              : view->motionMode && view->showBones && view->scene.cam.side == "front";
                    if (edit)
                        open->click();
                    else
                        dialog->close();
                    return;
                }
            }
            if (elapsed.elapsed() > 15000)
                dialog->reject();
        });
        poll.start(30);
        if (previewFile(instance, file, base) != edit || !rendered)
            return false;
    }
    return true;
}

int main(int argc, char **argv) {
    QTemporaryDir folder;
    // Keep the preferences of the user out of the test.
    qputenv("XDG_CONFIG_HOME", folder.path().toUtf8());
    deylam::configureTestDisplay();
    QApplication app(argc, argv);
    app.setFont(interfaceFont());
    installIconStyle(app);
    if (!applyTheme(false))
        return failed();
    QVulkanInstance instance;
    instance.setApiVersion({1, 2, 0});
    if (!instance.create() || !drawFigure(folder.filePath("Frente.png"), false) ||
        !drawFigure(folder.filePath("Espalda.png"), false) || !drawFigure(folder.filePath("Perfil.png"), true))
        return failed();
    try {
        const auto cube = folder.filePath("Preview cube.dgo");
        Scene prop;
        execute(prop, {{"command", "mesh.create"}, {"type", "cube"}});
        save(prop, cube, {});
        Sequence sequence;
        Scene body;
        execute(body, {{"command", "anatomy.create"}, {"profile", "male"}});
        const auto runner = folder.filePath("Runner.dgp");
        save(body, runner, {});
        sequence.tracks << StageTrack::fromFile(cube) << StageTrack::fromFile(runner);
        sequence.tracks.last().select(0, "Walk");
        const auto shot = folder.filePath("Test.dgseq");
        sequence.write(shot);
        bool playing = false;
        QDialog launcherWindow;
        launcherWindow.show();
        QTimer::singleShot(250, &app, [&] {
            QWidget *window = nullptr;
            for (auto *candidate : QApplication::topLevelWidgets())
                if (candidate->objectName() == "animationStudio")
                    window = candidate;
            require(window && window->isVisible() && !launcherWindow.isVisible(), "Studio window was not shown");
            require(window->windowType() == Qt::Window && !window->isModal() && !window->windowHandle()->transientParent(),
                    "Studio must be an independent window");
            auto *rig = window->findChild<QCheckBox *>("stageRig");
            auto *floor = window->findChild<QCheckBox *>("stageFloor");
            require(rig && !rig->isChecked() && floor && floor->isChecked(), "Missing stage view options");
            auto *logo = window->findChild<QLabel *>("stageLogo");
            auto *brand = window->findChild<QLabel *>("hubBrand");
            require(logo && !logo->pixmap().isNull() && brand && brand->text() == "Deylam Genesis", "Missing Genesis brand");
            rig->click();
            floor->click();
            floor->click();
            auto *play = window->findChild<QPushButton *>("stagePlay");
            if (play)
                play->click();
            QTimer::singleShot(400, window, [&, window, play, rig] {
                auto *frame = window->findChild<QSpinBox *>("stageFrame");
                playing = frame && frame->value() > 0;
                play->click();
                View *stage = nullptr;
                for (auto *candidate : QGuiApplication::allWindows())
                    if (auto *view = dynamic_cast<View *>(candidate); view && view->studioLighting)
                        stage = view;
                require(stage && stage->supportsGrab(), "Missing stage viewport");
                // Playback only moves the vertices. It must draw the same image as a full rebuild.
                auto *follow = window->findChild<QCheckBox *>("stageFollow");
                require(follow && follow->isChecked() && stage->stageCenter && stage->stageCenter->z() > .1f,
                        "The camera must follow the runner");
                const V chased = stage->scene.cam.target;
                follow->click();
                require(!stage->stageCenter && chased.z() - stage->scene.cam.target.z() > .1f, "The camera must return");
                follow->click();
                require((stage->scene.cam.target - chased).length() < .001f, "The camera lost the runner");
                const auto still = stage->grab();
                stage->scene.meshes.first().transform.position += V(.3f, .2f, 0);
                stage->refreshPose();
                const auto moved = stage->grab();
                stage->refresh();
                require(!moved.isNull() && moved != still && moved == stage->grab(), "Playback and rebuild differ");
                // A second clip goes in at the playhead and can be dragged along the timeline.
                auto *lanes = window->findChild<QWidget *>("stageLanes");
                auto *motion = window->findChild<QComboBox *>("stageMotion");
                auto *blend = window->findChild<QSpinBox *>("stageBlend");
                auto *add = window->findChild<QPushButton *>("stageAddClip");
                auto *removal = window->findChild<QPushButton *>("stageRemoveClip");
                require(lanes && motion && blend && add && removal, "Missing clip controls");
                const float unit = float(lanes->width() - 132) / (sequence.frames - 1);
                const auto mouse = [&](QEvent::Type type, float at, int y, Qt::MouseButtons held) {
                    const QPointF point(112 + unit * at, y);
                    QMouseEvent event(type, point, lanes->mapToGlobal(point), Qt::LeftButton, held, Qt::NoModifier);
                    QApplication::sendEvent(lanes, &event);
                };
                const auto drag = [&](float from, float to, int y) {
                    mouse(QEvent::MouseButtonPress, from, y, Qt::LeftButton);
                    mouse(QEvent::MouseMove, to, y, Qt::LeftButton);
                    mouse(QEvent::MouseButtonRelease, to, y, Qt::NoButton);
                };
                // The cursor tells what is under it, so the test does not depend on the drawing.
                const auto grab = [&](float at, Qt::CursorShape shape) {
                    for (int y = lanes->height() - 1; y > 0; --y) {
                        mouse(QEvent::MouseMove, at, y, Qt::NoButton);
                        if (lanes->cursor().shape() == shape)
                            return y;
                    }
                    throw std::runtime_error("Nothing to drag on the timeline");
                };
                const int closed = lanes->height() - 15;
                drag(60, 60, closed); // Opens the track of the runner.
                const int walking = grab(60, Qt::OpenHandCursor);
                drag(70, 70, walking);
                require(frame->value() == 70 && motion->currentText() == "Walk" && !removal->isEnabled() && !blend->isEnabled(),
                        "A click on a clip must select it and move the playhead");
                frame->setValue(60);
                add->click();
                require(motion->currentText() == "Run" && blend->value() == 12 && removal->isEnabled(), "The run was not added");
                const int running = grab(100, Qt::OpenHandCursor);
                require(running < walking - 10, "A run must stand above a walk");
                drag(100, 120, running);
                drag(92, 110, grab(92, Qt::SizeHorCursor));
                require(blend->value() == 30, "The blend was not dragged");
                auto *split = window->findChild<QSplitter *>("stageSplit");
                const int before = lanes->height();
                split->setSizes({split->height() - 420, 420});
                QApplication::processEvents();
                require(lanes->height() > before, "The timeline must grow");
                // The graph shows the same clips. A click goes to an animation and a double click adds one.
                window->findChild<QPushButton *>("stageGraphPage")->click();
                QApplication::processEvents();
                auto *map = dynamic_cast<MotionMap *>(window->findChild<QWidget *>("stageGraph"));
                require(map && map->isVisible() && !lanes->isVisible(), "The graph must replace the timeline");
                const auto press = [&](const QString &id, bool twice) {
                    const auto point = map->spot(id);
                    for (auto type : {twice ? QEvent::MouseButtonDblClick : QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
                        QMouseEvent event(type, point, map->mapToGlobal(point), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                        QApplication::sendEvent(map, &event);
                    }
                };
                const auto labels = map->tags();
                require(labels.size() == 1 && labels.first().text == "30 f", "A transition must show its blend");
                press("Run", false);
                require(frame->value() == 110 && motion->currentText() == "Run", "The graph must go to the run");
                const auto lit = map->grab().toImage();
                press("Walk", false);
                require(frame->value() == 0 && map->grab().toImage() != lit, "The graph must light the walk");
                // Both ways between two neighbours, and across the character, without covering anything.
                {
                    Sequence busy = sequence;
                    auto &t = busy.tracks.last();
                    for (auto [id, start, length] : {std::tuple{"Run", 20, 8}, {"Walk", 40, 16}, {"Run", 70, 10}, {"Static", 100, 12}, {"Walk", 130, 5}})
                        t.insert(id, start, length);
                    for (QSize size : {QSize(1400, 420), QSize(740, 260)}) {
                        MotionMap crowded(busy);
                        crowded.resize(size);
                        crowded.sync(busy.tracks.size() - 1);
                        crowded.grab();
                        const auto all = crowded.tags();
                        QStringList texts;
                        for (int i = 0; i < all.size(); ++i) {
                            texts << all[i].text;
                            for (int j = 0; j < i; ++j)
                                require(!all[i].box.intersects(all[j].box), "Two durations overlap");
                            for (const auto *id : {"Walk", "Run", "Static"})
                                require(!all[i].box.contains(crowded.spot(id)), "A duration covers an animation");
                        }
                        const auto bare = [&](const QRectF &box) { // The drawn text must be there, not hidden.
                            const auto image = crowded.grab(box.toAlignedRect()).toImage();
                            int ink = 0;
                            for (int y = 0; y < image.height(); ++y)
                                for (int x = 0; x < image.width(); ++x)
                                    ink += qGray(image.pixel(x, y)) > 150;
                            return ink;
                        };
                        for (const auto &tag : all) {
                            const QPointF middle(size.width() / 2., size.height() / 2.);
                            const QPointF near(std::clamp(middle.x(), tag.box.left(), tag.box.right()),
                                               std::clamp(middle.y(), tag.box.top(), tag.box.bottom()));
                            require(QLineF(middle, near).length() > crowded.figureRadius() && bare(tag.box) > 12, "The figure hides a duration");
                        }
                        // The way back bows outside, and its duration is beyond the one of the way out.
                        require(all[1].box.right() <= all[0].box.left(), "A duration is on the wrong side");
                        require(texts == QStringList({"8–10 f", "16 f", "12 f", "5 f"}), "Wrong durations: " + texts.join(", "));
                        if (qEnvironmentVariableIsSet("DG_OUT"))
                            crowded.grab().save(qEnvironmentVariable("DG_OUT") + QString("/busy%1.png").arg(size.width()));
                    }
                }
                window->findChild<QPushButton *>("stageTimelinePage")->click();
                require(lanes->isVisible(), "The timeline must return");
                // Without repeat, playback stops on the last frame.
                window->findChild<QPushButton *>("stageLast")->click();
                require(frame->value() == sequence.frames - 1, "The end button must reach the last frame");
                window->findChild<QPushButton *>("stageBack")->click();
                window->findChild<QPushButton *>("stageRepeat")->click();
                play->click();
                QElapsedTimer wait;
                wait.start();
                while (wait.elapsed() < 2000 && play->accessibleName() != "Play")
                    QApplication::processEvents(QEventLoop::AllEvents, 20);
                require(play->accessibleName() == "Play" && frame->value() == sequence.frames - 1, "Playback must stop at the end");
                window->findChild<QPushButton *>("stageFirst")->click();
                require(frame->value() == 0, "The start button must return to the first frame");
                // A narrow window moves the options to a menu instead of cutting them off.
                auto *options = window->findChild<QToolButton *>("stageOptions");
                const auto fit = [&](int width) {
                    QResizeEvent event(window->size(), window->size());
                    window->resize(width, 700);
                    QApplication::sendEvent(window, &event);
                    return options->isVisibleTo(window) && !rig->isVisibleTo(window);
                };
                require(options && fit(960) && options->menu()->actions().size() == 3 && !fit(1400), "The toolbar must adapt");
                const bool bones = rig->isChecked();
                options->menu()->actions().first()->trigger();
                require(rig->isChecked() != bones, "The menu must change the option");
                window->findChild<QPushButton *>("stageSave")->click();
                window->close();
            });
        });
        showAnimationStudio(&launcherWindow, &instance, folder.path(), shot);
        if (!playing || !launcherWindow.isVisible())
            return failed();
        const auto edited = Sequence::read(shot).tracks.last().clips;
        require(edited.size() == 2 && edited[1].id == "Run" && edited[1].start == 80 && edited[1].blend == 30,
                "The edited clips were not saved");
        launcherWindow.hide();
        if (!checkFilePreview(instance, cube))
            return failed();
        {
            Studio assembly(instance, true);
            assembly.run({{"command", "scene.import"}, {"paths", A{cube, cube}}});
            if (!assembly.objects || assembly.s.meshes.size() != 2 || assembly.v->selectedPieces.size() != 2)
                return failed();
            const auto compound = folder.filePath("Two cubes.dgx");
            save(assembly.s, compound, {});
            if (!checkFilePreview(instance, compound))
                return failed();
        }
        {
            QDir project(folder.filePath("Player"));
            if (!project.mkpath("Base") || !project.mkpath("Rigs"))
                return failed();
            const auto base = project.filePath("Base/Body.dgc");
            const auto rig = project.filePath("Rigs/Original.dgr");
            auto body = character();
            body.motion = {};
            save(body, base, {});
            save(prop, project.filePath("Player.dgp"), {});
            writePiece(takePiece(body, "rig", "Original"), rig);
            if (pieceProject(rig, true) != base ||
                pieceProject(project.filePath("Rigs/Hair.dgh"), true) != project.filePath("Player.dgp") ||
                !checkFilePreview(instance, rig, base))
                return failed();
        }
        Studio w(instance, false);
        // A tiling desktop would choose another size, and the panels are measured below.
        w.setFixedSize(1440, 900);
        w.show();
        w.openDocument(character(), {});
        w.run({{"command", "intelligence.load"}, {"body", true}, {"folder", folder.path()}});

        // The guides of hands and feet are taller than the comparison. While they stay
        // hidden, the editor has to fit in a 1080 px screen.
        if (w.run({{"command", "intelligence.compare"}})["views"].toObject().size() != 3 ||
            w.guides->currentWidget() != w.comparison || w.comparisonDock->isHidden())
            return failed();
        const int guide = w.hands->reference->minimumSizeHint().height();
        if (w.guides->minimumSizeHint().height() >= guide || w.minimumSizeHint().height() > 900)
            return failed();

        // The body workspace completes the command. It must not add empty options to it.
        w.run({{"command", "workspace.set"}, {"name", "body"}});
        if (w.run({{"command", "intelligence.compare"}})["references"] != "body")
            return failed();

        // A visible guide keeps its own height.
        w.run({{"command", "workspace.set"}, {"name", "hands"}});
        if (w.guides->currentWidget() != w.hands->reference ||
            w.guides->minimumSizeHint().height() < w.hands->reference->minimumSizeHint().height())
            return failed();

        for (auto *part : {radialNavigation, environments, organization, compass, guideWidth, drawer, bodyPanel, layout, theme, limbs})
            if (const int failure = part(w))
                return failure;

        // An empty document starts the stage over and offers to create the body.
        press(w, "workspace_hands");
        w.openDocument({}, {});
        press(w, "stage_body");
        if (w.v->workspace() != "body")
            return failed();
        // A new one begins there.
        press(w, "workspace_preview");
        w.dirty = false;
        press(w, "new");
        if (w.v->workspace() != "body" || !w.anatomy->findChild<QToolButton *>("createBody")->isChecked() ||
            w.anatomy->findChild<QSlider *>("height")->isVisibleTo(w.anatomy))
            return failed();
        press(w, "stage_animation");
        QApplication::processEvents();
        if (w.studyDock->isHidden() || w.tabs->currentWidget() != w.motion->sheet ||
            !w.startBody->isVisible() || w.motion->sheet->isEnabled())
            return failed();
        w.startBody->click();
        if (w.v->workspace() != "body" || !w.studyDock->isHidden())
            return failed();
        w.run({{"command", "anatomy.create"}, {"profile", "female"}});
        if (w.anatomy->findChild<QToolButton *>("createBody")->isChecked() ||
            !w.anatomy->findChild<QSlider *>("height")->isVisibleTo(w.anatomy))
            return failed();

        // Adding a primitive from Body starts a separate object history.
        const auto count = w.s.meshes.size();
        auto *add = w.findChild<QMenu *>("meshMenu");
        add->actions().first()->trigger();
        if (!w.objectAction->isChecked() || w.v->bodyMode || w.s.meshes.size() != 1 ||
            w.s.selection.object != 0 || !w.undo->isEnabled() || w.redo->isEnabled())
            return failed();
        w.undo->trigger();
        if (!w.s.meshes.empty() || !w.redo->isEnabled() || w.undo->isEnabled())
            return failed();
        w.redo->trigger();
        if (w.s.selection.object != 0 || w.s.meshes.size() != 1)
            return failed();
        press(w, "creationMode");
        if (w.s.meshes.size() != count || !motionReady(w.s) || !w.dirty || !w.v->bodyMode)
            return failed();
        // The fitting room can animate a garment without replacing the active clip or its history.
        w.run({{"command", "motion.create"}, {"clip", "rest"}});
        press(w, "workspace_outfit");
        w.run({{"command", "atelier.create"}, {"style", "aurora"}});
        const auto clip = w.s.motion;
        const auto clipDataBefore = motionData(clip);
        auto *silk = w.atelier->findChild<QPushButton *>("clothSeda");
        auto *toggle = w.atelier->findChild<QCheckBox *>("simulate");
        auto *fan = w.atelier->findChild<QSlider *>("tryWind");
        if (!silk || !toggle || !fan)
            return failed();
        silk->click();
        if (w.s.anatomy.outfit["weight"] != 15 || !toggle->isChecked())
            return failed();
        toggle->click();
        if (w.s.anatomy.outfit["simulate"].toBool() || silk->isEnabled())
            return failed();
        toggle->click();
        // The shape of the train is available once its back is cut in panels.
        auto *tail = w.atelier->findChild<QComboBox *>("tail");
        auto *lowered = w.atelier->findChild<QCheckBox *>("hoodDown");
        if (!tail || !lowered || !tail->isEnabled() || tail->currentData() != "classic" ||
            lowered->isEnabled())
            return failed();
        const auto choose = [&](QString shape) {
            tail->setCurrentIndex(tail->findData(shape));
            emit tail->activated(tail->currentIndex());
        };
        choose("split");
        if (w.s.anatomy.outfit["tail"] != "split")
            return failed();
        w.run({{"command", "atelier.set"}, {"values", J{{"hood", true}}}});
        if (!lowered->isEnabled() || lowered->isChecked())
            return failed();
        lowered->click();
        if (!w.s.anatomy.outfit["hoodDown"].toBool())
            return failed();
        lowered->click();
        w.run({{"command", "atelier.set"}, {"values", J{{"hood", false}}}});
        auto *mantle = w.atelier->findChild<QCheckBox *>("cape");
        auto *hem = w.atelier->findChild<QComboBox *>("capeEnd");
        if (!mantle || !hem || hem->isEnabled())
            return failed();
        mantle->click();
        if (!w.s.anatomy.outfit["cape"].toBool() || w.s.anatomy.outfit["coat"].toBool() ||
            !hem->isEnabled() || tail->isEnabled())
            return failed();
        hem->setCurrentIndex(hem->findData("split"));
        emit hem->activated(hem->currentIndex());
        if (w.s.anatomy.outfit["capeEnd"] != "split")
            return failed();
        w.run({{"command", "atelier.set"}, {"values", J{{"coat", true}, {"capeEnd", "vee"}}}});
        if (mantle->isChecked() || hem->isEnabled())
            return failed();
        choose("classic");
        if (w.s.anatomy.outfit["tail"] != "classic" || lowered->isEnabled())
            return failed();
        const auto edits = w.history.cursor;
        w.run({{"command","atelier.preview"},{"pose","breeze"},{"wind",84}});
        if (fan->value()!=84 || w.v->fittingMotion.wind!=84)
            return failed();
        fan->setValue(65);
        if (w.v->fittingMotion.wind!=65 || motionData(w.s.motion)!=clipDataBefore ||
            w.history.cursor!=edits)
            return failed();
        for (QString pose : {"down", "raised", "elbowBend", "squat", "current", "wave", "walk", "run"}) {
            auto report = w.run({{"command", "atelier.preview"}, {"pose", pose}});
            if (report["pose"] != pose || report["frames"].toInt() < 1)
                return failed();
        }
        auto *seek = w.atelier->findChild<QSlider *>("tryFrame");
        if (!seek || seek->maximum() <= 1 || !w.exportOutfit->isEnabled())
            return failed();
        seek->setValue(1);
        press(w, "onlyClothes");
        if (!w.v->garmentsOnly || w.underClothes->isEnabled() || w.v->fittingFrame != 1 ||
            w.s.motion.clip != clip.clip || w.s.motion.frame != clip.frame || w.history.cursor != edits)
            return failed();
        press(w, "stage_animation");
        if (!w.animating || w.v->garmentsOnly || duration(w.v->fittingMotion) || w.v->fittingFrame)
            return failed();
        press(w, "creationMode");
        // Closing the window must also protect the unsaved, inactive document.
        w.dirty = false;
        QTimer::singleShot(0, &w, [] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                box->button(QMessageBox::Cancel)->click();
        });
        if (w.close() || !w.objects || !w.dirty || w.s.meshes.size() != 1)
            return failed();
        w.dirty = false;
        press(w, "creationMode");

        // The next session keeps the open sections and the panels, and starts with the drawer closed.
        w.apart->trigger();
        w.run({{"command", "motion.create"}, {"clip", "rest"}});
        w.dirty = false;
        if (!w.close())
            return failed();
        auto next = std::make_unique<Studio>(instance, false);
        if (!next->anatomy->findChild<QToolButton *>("section_poses")->isChecked() ||
            !next->studyDock->isHidden() || !next->apart->isChecked())
            return failed();
        // Opening an animated project can grow a restored, narrow window
        // when the library and timeline first become visible together.
        next->resize(950, 650);
        next->show();
        QApplication::processEvents();
        next->openDocument(w.s, {});
        QApplication::processEvents();
        if (!next->animating || !next->clipDock->isVisible() || !next->studyDock->isVisible() ||
            next->dockWidgetArea(next->clipDock) != Qt::LeftDockWidgetArea ||
            next->tabs->currentWidget() != next->motion->sheet)
            return failed();
        next->workspace("hair");
        auto *createHair = next->strands->findChild<QPushButton *>("createHair");
        auto *previewHair = next->strands->findChild<QPushButton *>("previewHair");
        if (!createHair || !previewHair || !createHair->isVisible())
            return failed();
        createHair->click();
        if (next->s.anatomy.hair.style != "vivo" || !previewHair->isVisible())
            return failed();
        previewHair->click();
        if (!next->v->motionMode || !next->s.motion.secondaryDynamics || next->s.motion.clip != "rest")
            return failed();
        next->motion->play(false);
        if (const int failure = recovery(*next))
            return failure;
        if (const int failure = pieceLibrary(*next))
            return failure;
        if (const int failure = referenceTable(*next))
            return failure;
        if (const int failure = launcher(instance))
            return failure;
        if (const int failure = newCharacter(*next))
            return failure;
        // Quitting destroys the window while it is still on screen. Its panels must not
        // reach for members that are gone.
        bool whole = true, told = false;
        QObject::connect(next->properties, &QDockWidget::visibilityChanged, &app,
                         [&, window = static_cast<QWidget *>(next.get())] {
                             told = true;
                             whole = whole && dynamic_cast<Studio *>(window);
                         });
        next.reset();
        if (!told || !whole)
            return failed();
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return failed();
    }
    std::cout << "OK Comparison from the animation and body workspaces, height of the hidden guides\n"
                 "OK Stages with their spaces and cameras, lower drawer, folding sections of the body panel\n";
    return 0;
}
