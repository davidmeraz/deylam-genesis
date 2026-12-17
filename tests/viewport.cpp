#include <QDialog>
#include <QTimer>
#include <QTabWidget>
#include <QTableWidget>
#include "live.h"
#include "identity.h"
#include "intelligencepanel.h"
#include "plates.h"
#include "motion.h"
#include "motionpanel.h"
#include "celestialpanel.h"
#include <QToolButton>
#include <QMenu>
#include "atelierpanel.h"
#include <QCheckBox>
#include <QComboBox>
#include <QSpinBox>
#include "strandpanel.h"
#include "strands.h"
#include "identitypanel.h"
#include <QPushButton>
#include "view.h"
#include "anatomypanel.h"
#include "handpanel.h"
#include "torsopanel.h"
#include <QSlider>
#include <QScrollArea>
#include <QLabel>
#include <QApplication>
#include <QTest>
#include <QTemporaryDir>
#include <iostream>
using namespace deylam;
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QVulkanInstance inst;
    inst.setApiVersion({1, 2, 0});
    if (inst.supportedExtensions().contains("VK_EXT_swapchain_colorspace"))
        inst.setExtensions({"VK_EXT_swapchain_colorspace"});
    if (!inst.create())
        return 1;
    View v;
    auto hideOnExit = qScopeGuard([&] { v.hide(); });
    v.setVulkanInstance(&inst);
    // Keep the compositor from tiling the test between scripted clicks.
    // QTest delivers input directly, so desktop input must not alter the camera.
    v.QWindow::setFlags(Qt::Tool | Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput);
    v.setMinimumSize({720, 640});
    v.setMaximumSize({720, 640});
    v.resize(720, 640);
    auto &s = v.scene;
    s.append(primitive("cube"));
    s.frame();
    execute(s, {{"command", "camera.set"}, {"view", "front"}});
    s.selection = {};
    int commits = 0;
    v.changed = [&] { v.refresh(); };
    v.info = [](QString) {};
    v.commit = [&](Scene, QString) { commits++; };
    v.show();
    if (!QTest::qWaitForWindowExposed(&v))
        return 2;
    if (!QTest::qWaitFor([&] { return v.isValid() && v.frames > 0; }, 5000))
        return 3;
    auto p = v.panes().first();
    auto center = p.rect.center();
    QTest::mouseClick(&v, Qt::LeftButton, {}, center);
    if (s.selection.object != 0)
        return 4;
    QTest::keyClick(&v, Qt::Key_Tab);
    if (!s.edit)
        return 5;
    auto screen = [&](int i) {
        auto n = p.vp.map(s.active().points[i]);
        return center + QPoint(n.x() * p.rect.width() / 2, -n.y() * p.rect.height() / 2);
    };
    QTest::mouseClick(&v, Qt::LeftButton, {}, screen(6));
    QTest::mouseClick(&v, Qt::LeftButton, Qt::ShiftModifier, screen(7));
    if (s.selection.vertices != QSet<int>{6, 7})
        return 6;
    QTest::keyClick(&v, Qt::Key_G);
    QTest::keyClick(&v, Qt::Key_X);
    auto dest = v.start.toPoint() + QPoint(18, 0);
    QTest::mouseMove(&v, dest);
    QTest::keyClick(&v, Qt::Key_Return);
    if (commits != 1 || s.active().points[6].x() <= .5)
        return 7;
    QTest::keyClick(&v, Qt::Key_R);
    QTest::keyClick(&v, Qt::Key_Escape);
    if (!v.tool.isEmpty() || commits != 1)
        return 8;
    s.quad = true;
    s.style = "edges";
    v.refresh();
    QTest::qWait(100);
    if (v.panes().size() != 4 || !v.supportsGrab() || v.grab().isNull())
        return 9;
    s = Scene{};
    s.append(primitive("sculpt_sphere"));
    s.frame();
    execute(s, {{"command", "camera.set"}, {"view", "front"}});
    v.refresh();
    QTest::qWait(60);
    auto withAxes = v.grab();
    s.axes = s.grid = false;
    v.refresh();
    QTest::qWait(60);
    auto withoutAxes = v.grab();
    // The grid and axes behind the sphere must not be visible through its center.
    QRect patch(withAxes.width() / 2 - 40, withAxes.height() / 2 - 40, 80, 80);
    if (withAxes.copy(patch) != withoutAxes.copy(patch)) {
        std::cerr << "Axes visible through sphere\n";
        return 16;
    }
    auto original = s.active().points;
    QTest::keyClick(&v, Qt::Key_B);
    if (!v.sculptMode)
        return 10;
    QTest::mousePress(&v, Qt::LeftButton, {}, center);
    QTest::mouseMove(&v, center + QPoint(40, 0));
    if (original == s.active().points)
        return 11;
    QTest::keyClick(&v, Qt::Key_Escape);
    QTest::mouseRelease(&v, Qt::LeftButton, {}, center);
    if (commits != 1 || original != s.active().points)
        return 12;
    QTest::mousePress(&v, Qt::LeftButton, {}, center);
    QTest::mouseMove(&v, center + QPoint(36, 0));
    QTest::mouseRelease(&v, Qt::LeftButton, {}, center + QPoint(70, 0));
    if (commits != 2 || original == s.active().points || v.stroke)
        return 13;
    QTest::mousePress(&v, Qt::LeftButton, Qt::ShiftModifier, center);
    if (v.dab.brush != Brush::Smooth)
        return 14;
    QTest::mouseRelease(&v, Qt::LeftButton, Qt::ShiftModifier, center);
    if (commits != 3)
        return 15;
    // Optional smoke test on a local .dgen with an active surface visible from the front.
    if (argc == 2) {
        s = load(argv[1]);
        s.quad = false;
        execute(s, {{"command", "camera.set"}, {"view", "front"}});
        // Probe the central column rather than assuming the active mesh covers the origin.
        auto inv = v.panes().first().vp.inverted();
        bool found = false;
        for (int y = v.height() / 3; y < 2 * v.height() / 3; ++y) {
            auto o = inv.map(V(0, 1 - 2.f * y / v.height(), -1));
            if (trace(s, o, V(0, 0, -1)).object == s.selection.object) {
                center = QPoint(v.width() / 2, y);
                found = true;
                break;
            }
        }
        if (!found || s.selection.object < 0)
            return 20;
        auto before = s;
        v.radius = 23;
        QTest::mousePress(&v, Qt::LeftButton, {}, center);
        QTest::mouseMove(&v, center + QPoint(24, 0));
        QTest::mouseRelease(&v, Qt::LeftButton, {}, center + QPoint(24, 0));
        if (commits != 4 || s.active().points == before.active().points)
            return 17;
        for (int i = 0; i < s.meshes.size(); i++) {
            if (i != s.selection.object && s.meshes[i].points != before.meshes[i].points)
                return 18;
            if (s.meshes[i].faces != before.meshes[i].faces)
                return 19;
        }
        std::cout << "OK local stroke on " << s.active().name.toStdString() << "\n";
    }
    s = Scene{};
    s.append(primitive("cube"));
    s.frame();
    execute(s, {{"command", "camera.set"}, {"view", "front"}});
    QTest::keyClick(&v, Qt::Key_T);
    if (!v.topologyMode || v.sculptMode)
        return 21;
    v.setTopology(true, true);
    int baseline = commits;
    auto at = [&](int x, int y) {
        QTest::mouseClick(&v, Qt::LeftButton, {}, v.panes().first().rect.center() + QPoint(x, y));
    };
    at(-50, -50);
    at(0, -50);
    at(0, 50);
    at(-50, 50);
    if (commits != baseline + 1 || s.meshes.size() != 2)
        return 22;
    at(2, -50);
    at(50, -50);
    at(50, 50);
    at(2, 50);
    if (commits != baseline + 2 || s.meshes[1].points.size() != 6 || s.meshes[1].faces.size() != 2)
        return 23;
    at(60, 60);
    QTest::keyClick(&v, Qt::Key_Escape);
    if (!v.corners.empty() || !v.drawing)
        return 24;
    QTest::keyClick(&v, Qt::Key_Escape);
    if (v.drawing || !v.topologyMode)
        return 25;
    s = Scene{};
    execute(s, {{"command", "anatomy.create"}, {"profile", "male"}});
    QTest::keyClick(&v, Qt::Key_A);
    if (!v.anatomyMode || v.topologyMode || v.sculptMode)
        return 26;
    History changes;
    v.commit = [&](Scene old, QString label) { changes.record(old, s, label); };
    AnatomyPanel panel(v, [&](J cmd) {
        auto old = s;
        execute(s, cmd);
        v.commit(old, "anatomy");
        return true;
    });
    panel.sync();
    auto *slider = panel.findChild<QSlider *>("height");
    if (!slider || slider->value() != 180)
        return 27;
    auto initial = s.active().points;
    slider->setSliderDown(true);
    slider->setValue(175);
    slider->setValue(170);
    slider->setSliderDown(false);
    if (s.anatomy.params["height"] != 170 || initial == s.active().points || changes.cursor != 1)
        return 28;
    changes.step(s, -1);
    panel.sync();
    if (slider->value() != 180 || s.active().points != initial || changes.cursor != 0)
        return 29;
    QTest::keyClick(&v, Qt::Key_B);
    if (v.anatomyMode || !v.sculptMode)
        return 30;
    std::cout << "OK Anatomy slider, single-step undo, mode switching\n";
    QTest::keyClick(&v, Qt::Key_I);
    if (!v.identityMode || v.sculptMode || v.anatomyMode || v.topologyMode)
        return 31;
    execute(s, {{"command", "identity.create"}});
    IdentityPanel face(v, [&](J cmd) {
        auto old = s;
        execute(s, cmd);
        v.commit(old, "identity");
        return true;
    });
    auto *blink = face.findChild<QSlider *>("blink");
    auto *happy = face.findChild<QPushButton *>("happy");
    if (!blink || !happy || !face.findChild<QSlider *>("anime") ||
        !face.findChild<QSlider *>("angular") || s.cam.span > .4 ||
        !face.findChild<QSlider *>("skullWidth") || !face.findChild<QSlider *>("earLength") ||
        !face.findChild<QSlider *>("earRim") || !face.findChild<QSlider *>("eyeVolume") ||
        !face.findChild<QSlider *>("eyeTaper") || !face.findChild<QSlider *>("eyeProfile"))
        return 32;
    {
        auto refs = s.refs;
        PortraitReferences plates(v, [&](J command) {
            execute(s, command);
            return true;
        });
        for (QString key : {"front", "side", "sideRight"}) {
            auto &image = s.refs["face_" + key].image;
            image = QImage(12, 16, QImage::Format_ARGB32);
            image.fill(Qt::cyan);
        }
        plates.sync();
        auto *overlay = plates.findChild<QCheckBox *>("faceOverlay");
        if (!v.faceReferences() || !overlay)
            return 32;
        for (QString key : {"sideRight", "side", "front"}) {
            auto *button = plates.findChild<QPushButton *>("face_" + key);
            if (!button || button->icon().isNull())
                return 32;
            button->click();
            if (!button->isChecked() || v.panes().first().side != key)
                return 32;
        }
        overlay->click();
        if (!v.faceOverlay)
            return 32;
        overlay->click();
        s.refs = refs;
    }
    auto *link = face.findChild<QCheckBox *>("useSculptedHead");
    if (!link || link->isChecked())
        return 32;
    auto rest = s.anatomy.evaluated;
    link->click();
    face.sync();
    if (!link->isChecked() || face.findChild<QSlider *>("skullWidth")->isEnabled() ||
        !face.findChild<QSlider *>("earLength")->isEnabled() || !blink->isEnabled() ||
        s.meshes.first().points != bodyStudy(s).active().points)
        return 32;
    changes.step(s, -1);
    face.sync();
    if (link->isChecked() || !face.findChild<QSlider *>("skullWidth")->isEnabled() ||
        s.anatomy.evaluated != rest)
        return 32;
    blink->setSliderDown(true);
    blink->setValue(55);
    blink->setValue(100);
    blink->setSliderDown(false);
    if (s.anatomy.identity["blink"] != 100 || changes.cursor != 1 || s.anatomy.evaluated == rest)
        return 33;
    changes.step(s, -1);
    face.sync();
    if (blink->value() != 0 || s.anatomy.evaluated != rest)
        return 34;
    happy->click();
    if (s.anatomy.identity["smile"] != 92 || changes.cursor != 1)
        return 35;
    v.refresh();
    QTest::qWait(100);
    if (v.grab().isNull())
        return 36;
    QTest::keyClick(&v, Qt::Key_A);
    if (v.identityMode || !v.anatomyMode || s.cam.span < 1)
        return 37;
    std::cout << "OK Identity live blink, undo, pose and portrait mode\n";
    execute(s, {{"command", "strands.create"}, {"style", "short"}});
    QTest::keyClick(&v, Qt::Key_H);
    if (!v.strandsMode || v.identityMode || v.anatomyMode || selectedLock(s) != 0)
        return 38;
    {
        auto refs = s.refs;
        auto hair = s.anatomy.hair;
        PortraitReferences panel(v, [&](J cmd) {
            execute(s, cmd);
            return true;
        }, true);
        for (QString k : {"front", "side", "back", "top"}) {
            auto &image = s.refs["hair_" + k].image;
            image = QImage(20, 18, QImage::Format_RGB32);
            image.fill(Qt::yellow);
        }
        panel.sync();
        for (QString k : {"side", "back", "top", "front"}) {
            auto *button = panel.findChild<QPushButton *>("hair_" + k);
            if (!button || button->icon().isNull())
                return 38;
            button->click();
            if (!button->isChecked() || v.panes().first().side != k || s.anatomy.hair != hair)
                return 38;
        }
        auto *overlay = panel.findChild<QCheckBox *>("hairOverlay");
        if (!overlay || !v.hairReferences())
            return 38;
        overlay->click();
        if (!v.hairOverlay || v.faceOverlay)
            return 38;
        auto *scale = panel.findChild<QSpinBox *>("hairScale");
        if (!scale || !scale->isEnabled())
            return 38;
        scale->setValue(106);
        if (qRound(s.refs["hair_front"].scale * 100) != 106 || s.refs["hair_side"].scale != 1)
            return 38;
        overlay->click();
        s.refs = refs;
    }
    StrandPanel strands(v, [&](J cmd) {
        auto old = s;
        execute(s, cmd);
        v.commit(old, "strands");
        return true;
    });
    auto *width = strands.findChild<QSlider *>("width");
    const int cursor = changes.cursor;
    if (!width || width->value() != 35)
        return 39;
    auto initialHair = s.anatomy.hair;
    {
        auto *button = strands.findChild<QPushButton *>("hairCoverage");
        if (!button)
            return 39;
        bool previewed = false;
        QTimer::singleShot(0, &strands, [&] {
            auto *modal = QApplication::activeModalWidget();
            if (!modal)
                return;
            auto *edge = modal->findChild<QSpinBox *>("fillEdge");
            auto *map = modal->findChild<QLabel *>("coverageMap");
            if (edge && map) {
                edge->setValue(9);
                for (auto *b : modal->findChildren<QPushButton *>())
                    if (b->text() == "Simular")
                        b->click();
                previewed =
                    !map->pixmap().isNull() && s.anatomy.hair.locks.size() > initialHair.locks.size();
            }
            modal->close();
        });
        button->click();
        if (!previewed || s.anatomy.hair != initialHair || changes.cursor != cursor)
            return 39;
        QTimer::singleShot(0, &strands, [&] {
            auto *modal = QApplication::activeModalWidget();
            if (!modal)
                return;
            for (auto text : {"Simular", "Aplicar"})
                for (auto *b : modal->findChildren<QPushButton *>())
                    if (b->text() == text)
                        b->click();
            if (modal->isVisible())
                modal->close();
        });
        button->click();
        if (changes.cursor != cursor + 1 || initialHair == s.anatomy.hair)
            return 39;
        changes.step(s, -1);
        if (changes.cursor != cursor || s.anatomy.hair != initialHair)
            return 39;
    }
    {
        auto *fit = strands.findChild<QPushButton *>("hairIntegration");
        if (!fit || !strands.findChild<QCheckBox *>("protectGuide") ||
            !strands.findChild<QPushButton *>("hairCompare"))
            return 39;
        bool simulated = false;
        QTimer::singleShot(0, &strands, [&] {
            auto *modal = QApplication::activeModalWidget();
            if (!modal)
                return;
            for (auto *b : modal->findChildren<QPushButton *>())
                if (b->text() == "Simular") {
                    b->click();
                    simulated = !v.rootColors.empty() && initialHair != s.anatomy.hair;
                }
            modal->close();
        });
        fit->click();
        if (!simulated || !v.rootColors.empty() || initialHair != s.anatomy.hair || changes.cursor != cursor)
            return 39;
    }
    {
        auto refs = s.refs;
        auto &ref = s.refs["hair_front"];
        ref.image = QImage(64, 64, QImage::Format_RGB32);
        ref.image.fill(Qt::black);
        QTimer::singleShot(0, &strands, [&] {
            auto *modal = QApplication::activeModalWidget();
            if (!modal)
                return;
            auto *scroll = modal->findChild<QScrollArea *>();
            if (scroll)
                QTest::mouseClick(scroll->widget(), Qt::LeftButton, {}, QPoint(18, 18));
            for (auto *button : modal->findChildren<QPushButton *>())
                if (button->text() == "Guardar máscaras") {
                    button->click();
                    return;
                }
            modal->close();
        });
        strands.findChild<QPushButton *>("hairCompare")->click();
        if (changes.cursor != cursor + 1 || qRed(hairMask(s, "front").pixel(18, 18)) != 255)
            return 39;
        changes.step(s, -1);
        if (changes.cursor != cursor || s.refs.contains("mask_hair_front"))
            return 39;
        s.refs = refs;
    }
    auto *solo = strands.findChild<QCheckBox *>("hairOnly");
    if (!solo || solo->isChecked())
        return 39;
    {
        auto *mode = strands.findChild<QComboBox *>("hairXray");
        auto *opacity = strands.findChild<QSlider *>("xrayOpacity");
        if (!mode || !opacity || opacity->isEnabled() || v.inspectingHair())
            return 39;
        auto picture = [&] {
            const auto frame = v.frames;
            v.refresh(false);
            if (!QTest::qWaitFor([&] { return v.frames > frame; }, 5000))
                return QImage{};
            return v.grab();
        };
        auto original = picture();
        mode->setCurrentIndex(mode->findData("character"));
        if (!v.inspectingHair() || !opacity->isEnabled())
            return 39;
        auto ghost = picture();
        opacity->setValue(70);
        auto darker = picture();
        mode->setCurrentIndex(mode->findData("hair"));
        auto translucentHair = picture();
        if (ghost.isNull() || original.isNull() || darker.isNull() || translucentHair.isNull() ||
            original == ghost || ghost == darker || darker == translucentHair ||
            translucentHair == original || ghost.pixelColor(5, 5).alpha() != 255)
            return 39;
        solo->click();
        if (v.inspectingHair() || mode->isEnabled())
            return 39;
        solo->click();
        if (!v.inspectingHair() || !mode->isEnabled())
            return 39;
        mode->setCurrentIndex(mode->findData("off"));
        if (original != picture() || changes.cursor != cursor || s.anatomy.hair != initialHair)
            return 39;
    }
    {
        const int cap = firstLock(s) - 1;
        s.meshes.last().visible = false;
        auto original = s;
        solo->click();
        if (!v.isolatingHair() || !v.display().meshes.at(cap).visible ||
            v.display().meshes.last().visible || changes.cursor != cursor)
            return 39;
        for (int i = 0; i < s.meshes.size(); ++i) {
            if (s.meshes.at(i).visible != original.meshes.at(i).visible ||
                v.display().meshes.at(i).visible != (i >= cap && s.meshes.at(i).visible))
                return 39;
        }
        solo->click();
        if (!v.display().meshes.first().visible || v.display().meshes.last().visible ||
            s.anatomy.hair != initialHair || changes.cursor != cursor)
            return 39;
        s.meshes.last().visible = true;
        solo->click();
    }
    {
        auto *rear = strands.findChild<QSlider *>("backVolume");
        auto *reset = strands.findChild<QPushButton *>("resetHairZones");
        if (!rear || !reset || rear->value() != 100)
            return 39;
        rear->setSliderDown(true);
        rear->setValue(90);
        rear->setValue(85);
        rear->setSliderDown(false);
        if (changes.cursor != cursor + 1 || s.anatomy.hair.backVolume != 85)
            return 39;
        reset->click();
        if (s.anatomy.hair != initialHair)
            return 39;
        changes.step(s, -1);
        if (s.anatomy.hair.backVolume != 85)
            return 39;
        changes.step(s, -1);
        strands.sync();
        if (changes.cursor != cursor || rear->value() != 100)
            return 39;
    }
    width->setSliderDown(true);
    width->setValue(36);
    width->setValue(40);
    width->setSliderDown(false);
    if (changes.cursor != cursor + 1 || s.anatomy.hair.locks.first().width != 40)
        return 40;
    changes.step(s, -1);
    if (s.anatomy.hair != initialHair)
        return 41;
    QTest::qWait(90);
    auto hairPane = v.panes().first();
    auto tip = hairPane.vp.map(guidePoints(s.anatomy, 0).last());
    QPoint origin(qRound((tip.x() + 1) * v.width() / 2), qRound((1 - tip.y()) * v.height() / 2));
    QPoint destTip = origin + QPoint(14, 5);
    QTest::mousePress(&v, Qt::LeftButton, {}, origin);
    if (v.dragKnot != 4)
        return 42;
    QTest::mouseMove(&v, destTip);
    QTest::keyClick(&v, Qt::Key_Escape);
    QTest::mouseRelease(&v, Qt::LeftButton, {}, destTip);
    if (v.dragKnot != -1 || !v.strandsMode || initialHair != s.anatomy.hair || changes.cursor != cursor)
        return 43;
    QTest::mousePress(&v, Qt::LeftButton, {}, origin);
    QTest::mouseMove(&v, destTip);
    QTest::mouseRelease(&v, Qt::LeftButton, {}, destTip);
    auto moved = hairPane.vp.map(guidePoints(s.anatomy, 0).last());
    if (changes.cursor != cursor + 1 || v.dragKnot != -1 ||
        std::abs((moved.x() - tip.x()) * v.width() / 2 - 14) > .05)
        return 44;
    changes.step(s, -1);
    if (initialHair != s.anatomy.hair || v.grab().isNull())
        return 45;
    auto *anime = strands.findChild<QPushButton *>("animeProfile");
    auto *copyProfile = strands.findChild<QPushButton *>("copyProfile");
    auto *comb = strands.findChild<QCheckBox *>("combHair");
    if (!anime || !copyProfile || !comb)
        return 45;
    anime->click();
    copyProfile->click();
    if (s.anatomy.hair.locks[1].thickness != 52 || changes.cursor != cursor + 2)
        return 45;
    comb->click();
    QTest::mousePress(&v, Qt::LeftButton, {}, origin);
    QTest::mouseMove(&v, destTip);
    QTest::mouseRelease(&v, Qt::LeftButton, {}, destTip);
    if (changes.cursor != cursor + 3 || !v.combHair ||
        s.anatomy.hair.locks[0].points.first() != initialHair.locks[0].points.first() ||
        s.anatomy.hair.locks[0].points.last() == initialHair.locks[0].points.last())
        return 45;
    comb->click();
    for (int i = 0; i < 3; ++i)
        changes.step(s, -1);
    if (initialHair != s.anatomy.hair)
        return 45;
    QTest::keyClick(&v, Qt::Key_I);
    if (v.strandsMode || !v.identityMode || v.isolatingHair() || !v.display().meshes.first().visible)
        return 46;
    face.sync();
    auto *hide = face.findChild<QCheckBox *>("hideHair");
    if (!hide || !hide->isEnabled())
        return 80;
    auto grab = [&] {
        v.refresh();
        QTest::qWait(75);
        return v.grab();
    };
    auto portraitWithHair = grab();
    hide->click();
    if (!v.hideHair || portraitWithHair == grab() || !s.meshes.last().visible)
        return 81;
    hide->click();
    if (v.hideHair)
        return 82;
    std::cout << "OK Strands guide drag, cancel, undo, inspector and mode switching\n";
    execute(s, {{"command", "atelier.create"}, {"style", "astral"}});
    QTest::keyClick(&v, Qt::Key_V);
    if (!v.atelierMode || v.strandsMode || v.identityMode || s.cam.span < 1)
        return 47;
    AtelierPanel wardrobe(v, [&](J cmd) {
        auto old = s;
        execute(s, cmd);
        v.commit(old, "atelier");
        return true;
    });
    int step = changes.cursor;
    auto *length = wardrobe.findChild<QSlider *>("length");
    auto *coat = wardrobe.findChild<QCheckBox *>("coat");
    if (!length || !coat || !coat->isChecked() || length->value() != 72)
        return 48;
    length->setSliderDown(true);
    length->setValue(48);
    length->setValue(45);
    length->setSliderDown(false);
    if (s.anatomy.outfit["length"] != 45 || changes.cursor != step + 1)
        return 49;
    changes.step(s, -1);
    wardrobe.sync();
    if (length->value() != 72 || s.anatomy.hair != initialHair)
        return 50;
    coat->click();
    wardrobe.sync();
    if (length->isEnabled() || s.anatomy.outfit["coat"] != false || changes.cursor != step + 1)
        return 51;
    v.refresh();
    QTest::qWait(100);
    if (v.grab().isNull())
        return 52;
    QTest::keyClick(&v, Qt::Key_H);
    if (v.atelierMode || !v.strandsMode)
        return 53;
    std::cout << "OK Atelier slider, toggling garments, undo, viewport and mode switching\n";
    QTest::keyClick(&v, Qt::Key_C);
    if (!v.celestialMode || v.strandsMode || !s.celestial.empty())
        return 54;
    execute(s, {{"command", "celestial.frame"}});
    execute(s, {{"command", "scene.select"}, {"object", "Wear.Doublet"}});
    CelestialPanel lightingPanel(v, [&](J cmd) {
        auto old = s;
        execute(s, cmd);
        v.commit(old, "celestial");
        return true;
    });
    auto solid = grab();
    auto *studio = lightingPanel.findChild<QPushButton *>("studio");
    auto *inkWidth = lightingPanel.findChild<QSlider *>("width");
    auto *azimuth = lightingPanel.findChild<QSlider *>("azimuth");
    auto *shine = lightingPanel.findChild<QSlider *>("shine");
    if (!studio || !inkWidth || !azimuth || !shine)
        return 55;
    studio->click();
    lightingPanel.sync();
    auto lit = grab();
    if (lit.isNull() || lit == solid || !s.celestial["enabled"].toBool())
        return 56;
    auto *hairShadow = lightingPanel.findChild<QSlider *>("hairShadow");
    if (!hairShadow || hairShadow->value() != 0)
        return 56;
    hairShadow->setValue(90);
    if (grab() == lit)
        return 56;
    v.hideHair = true;
    auto bare = grab();
    changes.step(s, -1);
    lightingPanel.sync();
    if (hairShadow->value() != 0 || grab() != bare)
        return 56;
    auto *hairInk = lightingPanel.findChild<QSlider *>("hairInk");
    if (!hairInk || hairInk->value() != 0)
        return 56;
    hairInk->setValue(85);
    if (grab() != bare)
        return 56;
    v.hideHair = false;
    if (grab() == lit)
        return 56;
    changes.step(s, -1);
    lightingPanel.sync();
    if (hairInk->value() != 0 || grab() != lit)
        return 56;
    step = changes.cursor;
    inkWidth->setSliderDown(true);
    inkWidth->setValue(20);
    inkWidth->setValue(0);
    inkWidth->setSliderDown(false);
    if (changes.cursor != step + 1 || s.celestial["width"] != 0 || grab() == lit)
        return 57;
    changes.step(s, -1);
    lightingPanel.sync();
    if (inkWidth->value() != 13 || grab() != lit)
        return 58;
    azimuth->setValue(70);
    if (grab() == lit)
        return 59;
    shine->setValue(75);
    if (s.materials["Wear.Doublet"].toObject()["shine"] != 75)
        return 60;
    QTest::keyClick(&v, Qt::Key_Escape);
    if (v.celestialMode || !s.celestial["enabled"].toBool())
        return 61;
    std::cout << "OK Celestial inspector, outline pass, light, undo and mode switching\n";
    QTest::keyClick(&v, Qt::Key_M);
    if (!v.motionMode || v.celestialMode)
        return 62;
    execute(s, {{"command", "celestial.frame"}, {"region", "full"}});
    execute(s, {{"command", "motion.create"}, {"clip", "wave"}});
    auto originalBody = s.meshes.at(0).points;
    MotionPanel playback(v, [&](J cmd) {
        execute(s, cmd);
        if (cmd["command"] == "motion.seek")
            playback.timeline();
        else
            playback.sync();
        v.updatePose();
        return true;
    });
    auto startPose = grab();
    int geometry = v.geom;
    QTest::keyClick(&v, Qt::Key_Space);
    QTest::qWait(220);
    QTest::keyClick(&v, Qt::Key_Space);
    if (!s.motion.frame || v.geom != geometry || v.grab() == startPose)
        return 63;
    auto *track = playback.findChild<QSlider *>("timeline");
    auto *bones = playback.findChild<QCheckBox *>("bones");
    if (!track || !bones)
        return 64;
    track->setValue(0);
    if (s.motion.frame || v.grab() != startPose)
        return 65;
    auto *style = playback.findChild<QComboBox *>("stylePreset");
    auto *silhouette = playback.findChild<QSpinBox *>("silhouette");
    if (!style || !silhouette)
        return 311;
    style->setCurrentIndex(style->findData(30));
    style->activated(style->currentIndex());
    if (s.motion.anime != 30 || !silhouette->isEnabled())
        return 312;
    style->setCurrentIndex(style->findData(0));
    style->activated(style->currentIndex());
    if (s.motion.anime != 0 || silhouette->isEnabled())
        return 313;
    auto *addLayer = playback.findChild<QPushButton *>("addLayer");
    auto *layerWeight = playback.findChild<QSpinBox *>("layer_amount");
    auto *clearLayer = playback.findChild<QPushButton *>("clearLayer");
    if (!addLayer || !clearLayer || !layerWeight)
        return 308;
    addLayer->click();
    layerWeight->setValue(35);
    if (!s.motion.layer.source || s.motion.layer.amount != 35)
        return 309;
    clearLayer->click();
    if (s.motion.layer.source)
        return 310;
    auto *curveButton = playback.findChild<QPushButton *>("showCurves");
    auto *graph = playback.findChild<QWidget *>("curveEditor");
    auto *tangent = playback.findChild<QComboBox *>("tangentMode");
    auto *slope = playback.findChild<QDoubleSpinBox *>("tangentOut");
    if (!curveButton || !graph || !tangent || !slope)
        return 304;
    curveButton->click();
    graph->resize(950,240);
    QTest::mouseDClick(graph, Qt::LeftButton, {}, QPoint(500,130));
    const int curveFrame = s.motion.frame;
    const int curveJoint = v.selectedBone;
    if (!track->isHidden() || !s.motion.keys.value(curveJoint).contains(curveFrame))
        return 305;
    tangent->setCurrentIndex(tangent->findData("manual"));
    tangent->activated(tangent->currentIndex());
    slope->setValue(4.5);
    if (s.motion.tangents.value(curveJoint).value(curveFrame)[0].out != 4.5f)
        return 306;
    curveButton->click();
    execute(s, {{"command","motion.remove"},{"bone",boneNames[curveJoint]},{"frame",curveFrame}});
    playback.sync();
    track->setValue(0);
    if (!s.motion.tangents.empty() || !s.motion.keys.empty())
        return 307;
    auto *dual = playback.findChild<QSpinBox *>("dualQuaternion");
    if (!dual || dual->value())
        return 301;
    dual->setValue(100);
    if (s.motion.dualQuaternion != 100 || grab() == startPose)
        return 302;
    dual->setValue(0);
    if (grab() != startPose)
        return 303;
    geometry = v.geom;
    auto *volume = playback.findChild<QCheckBox *>("preserveVolume");
    auto *strain = playback.findChild<QCheckBox *>("strainMap");
    if (!volume || !volume->isChecked() || !strain || strain->isChecked())
        return 191;
    // Accessible toggle actions change the checked state without emitting clicked().
    strain->toggle();
    if (!v.showStrain || v.grab() == startPose || v.geom != geometry)
        return 192;
    const auto strainRevision = v.revision;
    track->setValue(1);
    if (v.revision == strainRevision || v.geom != geometry)
        return 284;
    track->setValue(0);
    strain->click();
    if (v.showStrain || v.grab() != startPose)
        return 193;
    volume->click();
    if (s.motion.preserveVolume || grab() == startPose)
        return 194;
    volume->click();
    if (!s.motion.preserveVolume || grab() != startPose)
        return 195;
    geometry = v.geom;
    auto *twist = playback.findChild<QSlider *>("rotationY");
    auto *cancel = playback.findChild<QPushButton *>("cancelPosePreview");
    if (!twist || !cancel || cancel->isEnabled())
        return 188;
    const auto unchanged = motionData(s.motion);
    twist->setValue(40);
    if (!v.posePreview || v.grab() == startPose || motionData(s.motion) != unchanged || v.geom != geometry)
        return 189;
    cancel->click();
    if (v.posePreview || v.grab() != startPose || twist->value() != 0)
        return 190;
    auto *speed = playback.findChild<QComboBox *>("playSpeed");
    auto *loop = playback.findChild<QCheckBox *>("playLoop");
    if (!speed || !loop || !loop->isChecked() || v.motionFraction != 0)
        return 180;
    speed->setCurrentIndex(speed->findData(2.));
    loop->click();
    track->setValue(track->maximum() - 1);
    playback.play(true);
    QTest::qWait(110);
    if (s.motion.frame != track->maximum() || v.motionFraction || v.geom != geometry)
        return 181;
    loop->click();
    track->setValue(0);
    bones->click();
    if (!v.showBones || v.grab() == startPose)
        return 66;
    auto *anatomical = playback.findChild<QCheckBox *>("anatomicalRig");
    if (!anatomical)
        return 202;
    const auto lines = v.grab();
    anatomical->click();
    const auto solidRig = grab();
    if (!v.inspectRig() || solidRig == lines)
        return 203;
    v.skinOpacity = 0;
    if (grab() == solidRig)
        return 204;
    v.skinOpacity = 32;
    v.weightMap = true;
    if (grab() == solidRig)
        return 205;
    v.weightMap = false;
    auto *sections = playback.findChild<QCheckBox *>("footSections");
    auto *slice = playback.findChild<QComboBox *>("footSectionPivot");
    auto *adaptive = playback.findChild<QCheckBox *>("adaptiveFeet");
    if (!sections || !slice || slice->count() != 17 || !adaptive || adaptive->isChecked())
        return 321;
    sections->toggle();
    const auto withSection = grab();
    if (!v.footSections || withSection == solidRig)
        return 322;
    slice->setCurrentIndex(0);
    if (v.footSectionIndex != 0 || grab() == withSection)
        return 323;
    sections->toggle();
    slice->setCurrentIndex(16);
    if (v.footSections || grab() != solidRig)
        return 324;
    anatomical->click();
    auto rig = skeleton(s);
    auto pose = sampleClip(rig, s.motion).first();
    auto pane = v.panes().first();
    auto hand = pane.vp.map(pose.skin[HandR].map(rig[HandR]));
    QTest::mouseClick(&v, Qt::LeftButton, {},
                      pane.rect.center() + QPoint(qRound(hand.x() * pane.rect.width() / 2),
                                                  qRound(-hand.y() * pane.rect.height() / 2)));
    if (v.selectedBone != HandR)
        return 67;
    // Drag IK handles without touching FK, cancel a preview, then turn an FK ring.
    const auto preRig = s.motion;
    const auto posHand = pane.rect.center() + QPoint(qRound(hand.x() * pane.rect.width() / 2),
                                                     qRound(-hand.y() * pane.rect.height() / 2));
    auto *rigTabs = playback.findChild<QTabWidget *>("motionTabs");
    auto *rings = playback.findChild<QCheckBox *>("fkRings");
    auto *blend = playback.findChild<QSpinBox *>("ikWeight");
    if (!rigTabs || !rings || !blend)
        return 195;
    rigTabs->setCurrentIndex(1);
    if (!v.ikMode || effectors[v.effector] != HandR || !v.showBones)
        return 196;
    const auto ikOverlay = v.grab();
    auto goal = posHand + QPoint(7, -13);
    QTest::mousePress(&v, Qt::LeftButton, {}, posHand);
    QTest::mouseMove(&v, goal);
    if (!v.posePreview || !s.motion.ik.empty() || v.grab() == ikOverlay)
        return 197;
    QTest::keyClick(&v, Qt::Key_Escape);
    QTest::mouseRelease(&v, Qt::LeftButton, {}, goal);
    if (v.posePreview || v.rigDrag || !s.motion.ik.empty())
        return 198;
    QTest::mousePress(&v, Qt::LeftButton, {}, posHand);
    QTest::mouseRelease(&v, Qt::LeftButton, {}, goal);
    if (v.rigDrag || s.motion.ik.value(HandR).size() != 3 || s.motion.keys != preRig.keys)
        return 199;
    auto keyed = s.motion.ik[HandR][0];
    auto projected = pane.vp.map(keyed.target);
    if (std::abs((projected.x() - hand.x()) * pane.rect.width() / 2 - 7) > 1 ||
        std::abs((projected.y() - hand.y()) * pane.rect.height() / 2 - 13) > 1)
        return 200;
    blend->setValue(35);
    playback.findChild<QPushButton *>("keyIK")->click();
    if (s.motion.ik[HandR][0].weight != .35f)
        return 201;
    playback.findChild<QPushButton *>("removeIK")->click();
    if (s.motion.ik[HandR].contains(0))
        return 202;
    s.motion = preRig;
    rigTabs->setCurrentIndex(0);
    rings->click();
    QTest::mousePress(&v, Qt::LeftButton, {}, posHand + QPoint(32, 0));
    QTest::mouseRelease(&v, Qt::LeftButton, {}, posHand + QPoint(0, -32));
    if (std::abs(s.motion.keys[HandR][0].x() - 90) > 3 || !s.motion.ik.empty())
        return 203;
    rings->click();
    s.motion = preRig;
    playback.sync();
    // In profile the midpoint of each arch is clear of the ankle and both
    // existing branches. The link must appear only with the rig overlay.
    const auto fullCamera = s.cam;
    for (auto [heel, fore] : {std::pair{HeelL, ForefootL}, std::pair{HeelR, ForefootR}}) {
        execute(s,
                {{"command", "celestial.frame"}, {"region", heel == HeelL ? "footLeft" : "footRight"}});
        s.cam.pitch = 0;
        s.cam.yaw = heel == HeelL ? 65 : -65;
        auto withRig = grab();
        const auto footPane = v.panes().first();
        auto midpoint = footPane.vp.map(
            (pose.skin[heel].map(rig[heel]) + pose.skin[fore].map(rig[fore])) * .5f);
        QPoint pixel(qRound((1 + midpoint.x()) * withRig.width() / 2),
                     qRound((1 - midpoint.y()) * withRig.height() / 2));
        QRect center(pixel - QPoint(3, 3), QSize(7, 7));
        bones->click();
        if (!withRig.rect().contains(center) || withRig.copy(center) == grab().copy(center))
            return 176;
        bones->click();
    }
    s.cam = fullCamera;
    v.refresh();
    auto *gesture = playback.findChild<QPushButton *>("keyGesture");
    if (!gesture || !gesture->isEnabled())
        return 140;
    gesture->click();
    if (!s.motion.keys.contains(fingerJoint(5)) || s.motion.keys.contains(fingerJoint(0)))
        return 141;
    auto *footKey = playback.findChild<QPushButton *>("keyFootGesture");
    if (!footKey || !footKey->isEnabled())
        return 171;
    footKey->click();
    if (!s.motion.keys.contains(toeJoint(9, 2)) || s.motion.keys.contains(toeJoint(0)) ||
        !s.motion.keys.contains(fingerJoint(5)))
        return 172;
    auto *footGesture = playback.findChild<QComboBox *>("footGesture");
    if (!footGesture || footGesture->findData("heelOut") < 0)
        return 174;
    footGesture->setCurrentIndex(footGesture->findData("heelOut"));
    footKey->click();
    if (!s.motion.keys.contains(HeelR) || s.motion.keys.contains(HeelL) ||
        !s.motion.keys.contains(toeJoint(9, 2)))
        return 175;
    auto *copyKey = playback.findChild<QPushButton *>("copyKey");
    auto *nextKey = playback.findChild<QPushButton *>("nextKey");
    auto *target = playback.findChild<QSpinBox *>("targetFrame");
    auto *allKeys = playback.findChild<QCheckBox *>("allKeys");
    if (!copyKey || !nextKey || !target || !allKeys || !copyKey->isEnabled())
        return 182;
    target->setValue(25);
    copyKey->click();
    if (s.motion.frame != 25 || !s.motion.keys[HeelR].contains(25) || copyKey->isEnabled())
        return 183;
    nextKey->click();
    if (s.motion.frame != 0)
        return 184;
    allKeys->click();
    if (copyKey->isEnabled() || nextKey->isEnabled())
        return 185;
    // Drag a summary marker to retime all keyed joints, then Ctrl-drag to copy.
    track->resize(852, 84);
    auto drag = [&](int from, int to, Qt::KeyboardModifiers modifiers) {
        QPoint start(120 + 10 * from, 39), end(120 + 10 * to, 39);
        QTest::mousePress(track, Qt::LeftButton, modifiers, start);
        QTest::mouseMove(track, end);
        QTest::mouseRelease(track, Qt::LeftButton, modifiers, end);
    };
    drag(25, 32, {});
    if (s.motion.frame != 32 || s.motion.keys[HeelR].contains(25) || !s.motion.keys[HeelR].contains(32))
        return 186;
    drag(32, 42, Qt::ControlModifier);
    if (s.motion.frame != 42 || !s.motion.keys[HeelR].contains(32) || !s.motion.keys[HeelR].contains(42))
        return 187;
    {
        const auto previousMotion = s.motion;
        execute(s, {{"command", "motion.create"}, {"clip", "run"}});
        playback.sync();
        auto *review = playback.findChild<QPushButton *>("reviewMotion");
        auto *hip = playback.findChild<QSpinBox *>("hipShape");
        auto *toe = playback.findChild<QSpinBox *>("toeShape");
        if (!review || !hip || !toe || toe->value() != 0)
            return 314;
        const auto initial = motionData(s.motion);
        // Exercise worker cancellation, a seek after sorting, and a single
        // preset application. The comparison itself must remain read-only.
        for (int step = 0; step < 3; ++step) {
            const auto before = motionData(s.motion);
            bool completed = false;
            QTimer::singleShot(0, &playback, [&] {
                auto *dialog = playback.findChild<QDialog *>("motionReview");
                if (!dialog)
                    return;
                auto guard = qScopeGuard([&] { if (dialog->isVisible()) dialog->reject(); });
                if (!step) {
                    completed = true;
                    return;
                }
                auto *table = dialog->findChild<QTableWidget *>("reviewTable");
                auto *preview = dialog->findChild<QCheckBox *>("reviewPreset");
                auto *alerts = dialog->findChild<QCheckBox *>("reviewAlerts");
                auto *apply = dialog->findChild<QPushButton *>("applyRunPreset");
                auto *jump = dialog->findChild<QPushButton *>("reviewSeek");
                if (!table || !preview || !alerts || !apply || !jump ||
                    !QTest::qWaitFor([&] { return table->rowCount() == 60 && jump->isEnabled(); }, 15000))
                    return;
                if (step == 1) {
                    alerts->click();
                    table->sortItems(6, Qt::DescendingOrder);
                    for (int row = 0; row < table->rowCount(); ++row)
                        if (table->isRowHidden(row) ==
                            table->item(row, 0)->data(Qt::BackgroundRole).isValid())
                            return;
                    alerts->click();
                    table->sortItems(0, Qt::DescendingOrder);
                    table->setCurrentCell(2, 0);
                    jump->click();
                } else {
                    table->setCurrentCell(4, 0);
                    preview->click();
                    if (!QTest::qWaitFor([&] { return apply->isVisible() && apply->isEnabled(); }, 15000)
                        || motionData(s.motion) != before || jump->isEnabled() || table->currentRow() != 4)
                        return;
                    apply->click();
                }
                completed = true;
            });
            review->click();
            if (!completed || (!step && motionData(s.motion) != initial) || (step && s.motion.frame != 57))
                return 315;
        }
        if (!s.motion.footLock || hip->value() != 100 || motionData(s.motion)["keys"] != initial["keys"])
            return 316;
        track->setValue(5);
        auto corrected = grab();
        hip->setValue(0);
        if (s.motion.correctives[3] || corrected.isNull() || corrected == grab())
            return 317;
        track->setValue(6);
        if (toe->value() != 100 || s.motion.correctives[4] != 100)
            return 318;
        toe->setValue(0);
        if (s.motion.correctives[4] || motionData(s.motion)["keys"] != initial["keys"] || grab().isNull())
            return 319;
        s.motion = previousMotion;
        playback.sync();
        v.refresh();
        std::cout << "OK Motion review, cancel, sorted seek, preview, apply and hip skinning\n";
    }
    QTest::keyClick(&v, Qt::Key_Escape);
    if (v.motionMode || s.meshes.at(0).points != originalBody)
        return 68;
    std::cout << "OK Motion playback, GPU skinning, frame seek, bone overlay and picking\n";
    {
        auto prior = s;
        auto historySize = changes.cursor;
        for (QString mode : {"preview", "material", "outfit", "rig", "animation", "hair", "expression",
                             "face", "body"}) {
            v.setWorkspace(mode);
            if (v.workspace() != mode || s.meshes.size() != prior.meshes.size() ||
                s.anatomy.rest != prior.anatomy.rest || s.anatomy.identity != prior.anatomy.identity ||
                s.anatomy.hair != prior.anatomy.hair || changes.cursor != historySize)
                return 84;
            if (mode == "face" && !v.hideHair)
                return 85;
        }
        if (v.display().meshes.size() != 1 || v.display().active().name != "Body" ||
            !v.display().anatomy.identity.isEmpty() || !v.display().anatomy.hair.locks.isEmpty())
            return 86;
        v.measurements = false;
        auto isolated = grab();
        if (isolated.isNull())
            return 87;
        auto camera = s.cam;
        auto frames = v.turntable();
        if (frames.size() != 8 || frames[0].pixelColor(5, 5).alpha() != 255 || frames[0] == frames[2] ||
            s.cam.yaw != camera.yaw || s.cam.side != camera.side || s.cam.pitch != camera.pitch)
            return 101;
        v.reliefMap = true;
        auto heat = grab();
        v.reliefMap = false;
        if (heat.isNull() || heat == isolated)
            return 102;
        panel.sync();
        auto *test = panel.findChild<QComboBox *>("armTest");
        if (!test || test->count() != armTests.size())
            return 105;
        auto visibleBody = [](const QImage &frame) {
            return frame.copy(0, 50, frame.width(), frame.height() - 50);
        };
        QImage previous;
        for (int i = 1; i < test->count(); ++i) {
            test->setCurrentIndex(i);
            auto current = visibleBody(grab());
            if (current.isNull() || current == previous || v.armTest != i)
                return 106;
            previous = current;
        }
        auto *legs = panel.findChild<QComboBox *>("legTest");
        if (!legs || legs->count() != legTests.size())
            return 111;
        for (int i = 1; i < legs->count(); ++i) {
            // From the front the toes hide the rear pad. Check both heel
            // rotations against the same rear close-up in neutral pose.
            if (legTests.at(i) == "heelIn") {
                legs->setCurrentIndex(0);
                execute(s, {{"command", "celestial.frame"}, {"region", "footLeft"}});
                s.cam.yaw = 180;
                s.cam.pitch = 0;
                previous = visibleBody(grab());
            }
            legs->setCurrentIndex(i);
            auto current = visibleBody(grab());
            if (current.isNull() || current == previous || v.legTest != i || test->currentIndex() ||
                v.armTest)
                return 112;
            previous = current;
        }
        s.cam = camera;
        legs->setCurrentIndex(0);
        if (visibleBody(grab()) != visibleBody(isolated) ||
            motionData(s.motion) != motionData(prior.motion) || changes.cursor != historySize)
            return 107;
        auto originalCamera = s.cam;
        execute(s, {{"command", "celestial.frame"}, {"region", "handLeft"}});
        v.followLimb("handLeft");
        auto target = s.cam.target;
        test->setCurrentIndex(3);
        if (s.cam.target.distanceToPoint(target) < .12f || v.trackedBone != HandL)
            return 114;
        test->setCurrentIndex(0);
        if (s.cam.target.distanceToPoint(target) > .0001f)
            return 115;
        s.cam = originalCamera;
        v.refresh();
        if (v.trackedBone != -1)
            return 116;
        auto *region = panel.findChild<QComboBox *>("bodyRegion");
        if (!region)
            return 103;
        auto *neck = panel.findChild<QPushButton *>("frameNeckBase");
        region->setCurrentText("Base del cuello");
        if (!neck || neck->isHidden() || v.sculptRegion != "neckBase")
            return 109;
        region->setCurrentIndex(10);
        if (!neck->isHidden())
            return 110;
        if (v.sculptRegion != "feet")
            return 104;
        region->setCurrentIndex(0);
        legs->setCurrentIndex(1);
        test->setCurrentIndex(4);
        if (v.legTest || legs->currentIndex())
            return 113;
        legs->setCurrentIndex(5);
        v.setSculpt(true);
        if (v.armTest || v.legTest)
            return 108;
        v.brush = Brush::Inflate;
        v.radius = 24;
        v.intensity = 12;
        auto pane = v.panes().first();
        auto n = pane.vp.map(V(0, s.anatomy.params["height"].toDouble() * .0065, 0));
        auto chest =
            pane.rect.center() + QPoint(n.x() * pane.rect.width() / 2, -n.y() * pane.rect.height() / 2);
        QTest::mousePress(&v, Qt::LeftButton, {}, chest);
        if (!v.stroke || !v.bodyMode || !currentMaster(s))
            return 88;
        QTest::keyClick(&v, Qt::Key_Escape);
        QTest::mouseRelease(&v, Qt::LeftButton, {}, chest);
        if (s.anatomy.rest != prior.anatomy.rest || changes.cursor != historySize)
            return 89;
        QTest::mouseClick(&v, Qt::LeftButton, {}, chest);
        if (!currentMaster(s) || s.anatomy.rest.first() == prior.anatomy.rest.first() ||
            changes.cursor != historySize + 1)
            return 90;
        changes.step(s, -1);
        QTest::keyClick(&v, Qt::Key_B);
        if (!v.anatomyMode || !v.bodyMode || s.anatomy.rest != prior.anatomy.rest)
            return 91;
        auto savedCamera = s.cam;
        {
            QTemporaryDir folder;
            QImage sheet(380, 240, QImage::Format_ARGB32);
            sheet.fill(Qt::black);
            for (int y = 10; y < 230; ++y)
                for (int x = 0; x < 380; ++x)
                    if (std::abs(x % 190 - 95) < (y < 80 ? 28 : y < 100 ? 15 : y < 132 ? 80 : 43))
                        sheet.setPixelColor(x, y, x < 190 ? QColor("#ffcead") : QColor("#f7ba97"));
            sheet.setPixelColor(94, 45, Qt::black);
            if (!QDir(folder.path()).mkdir("referencia") ||
                !sheet.save(folder.filePath("referencia/Anatomia del torso.png")))
                return 177;
            TorsoPanel torso(v, [](J) { return false; });
            std::unique_ptr<QWidget> guide(torso.reference);
            torso.project(folder.filePath("test.dgen"));
            v.setWorkspace("torso");
            torso.sync();
            if (v.workspace() != "torso" || v.sculptRegion != "torso" || v.armTest != 3 ||
                v.panes().first().side != "front" || v.torso.refs[0].image == v.torso.refs[1].image)
                return 178;
            auto front = grab();
            v.torso.overlay = true;
            if (front.isNull() || grab() == front)
                return 179;
            auto result = torso.compare(true);
            if (result.images.size() != 2 || result.report["pose"] != "horizontal" ||
                result.report["views"].toObject()["front"].toObject()["iou"].toDouble() <= 0)
                return 180;
            v.torso.refs[0].x += .16;
            auto moved = torso.compare(false);
            if (moved.images["front"] == result.images["front"] ||
                moved.images["back"] != result.images["back"])
                return 181;
            v.torso.quad = true;
            if (v.panes().size() != 4 || v.panes()[1].side != "back" ||
                v.panes()[3].side != "sideRight" || v.panes()[2].subset.isEmpty() ||
                !v.panes()[0].subset.isEmpty())
                return 182;
            QImage sides(320, 240, QImage::Format_ARGB32);
            sides.fill(Qt::black);
            for (int y = 12; y < 228; ++y)
                for (int x = 0; x < 320; ++x)
                    if (std::abs(x % 160 - 80) < (y < 80 ? 28 : y < 100 ? 17 : 33))
                        sides.setPixelColor(x, y, x < 160 ? QColor("#f7cead") : QColor("#ffba97"));
            if (!sides.save(folder.filePath("referencia/Anatomia del torso de perfil.png")))
                return 187;
            torso.project(folder.filePath("test.dgen"));
            v.focusLimb(2);
            torso.sync();
            auto profiles = torso.compare(true);
            if (profiles.images.size() != 4 || profiles.images["side"].isNull() ||
                profiles.images["sideRight"] == profiles.images["side"] ||
                profiles.images["front"] != result.images["front"])
                return 188;
            auto side = grab();
            v.torso.overlay = true;
            if (side.isNull() || grab() == side)
                return 189;
            v.torso.refs[2].x += .1;
            auto movedProfile = torso.compare(false);
            if (movedProfile.images["side"] == profiles.images["side"] ||
                movedProfile.images["sideRight"] != profiles.images["sideRight"])
                return 190;
            v.focusLimb(4);
            if (v.panes().first().side != "oblique" || grab().isNull())
                return 191;
            v.focusLimb(1);
            auto *zone = torso.findChild<QComboBox *>("torsoZone");
            auto *pose = torso.findChild<QComboBox *>("torsoPose");
            if (!zone || !pose)
                return 183;
            zone->setCurrentIndex(torsoZones.indexOf("neckBase"));
            auto *heat = torso.findChild<QCheckBox *>("curvatureMap");
            auto *inspect = torso.findChild<QPushButton *>("volumeInspector");
            if (!heat || !inspect)
                return 211;
            auto neutral = grab();
            heat->click();
            if (!v.curvatureMap || grab() == neutral)
                return 212;
            heat->click();
            auto initial = v.body.active().points;
            bool compared = false;
            QTimer::singleShot(0, &torso, [&] {
                auto *modal = QApplication::activeModalWidget();
                if (!modal)
                    return;
                auto *run = modal->findChild<QPushButton *>("simulateVolume");
                auto *toggle = modal->findChild<QPushButton *>("toggleVolume");
                if (run && toggle) {
                    run->click();
                    bool preview = v.body.active().points != initial;
                    toggle->click();
                    compared = preview && v.body.active().points == initial;
                    toggle->click();
                }
                modal->close();
            });
            inspect->click();
            if (!compared || v.body.active().points != initial)
                return 213;
            pose->setCurrentIndex(4);
            if (v.sculptRegion != "neckBase" || v.armTest != 4)
                return 184;
            v.setSculpt(true);
            if (v.armTest || v.workspace() != "torso" || !v.sculptMode || v.sculptRegion != "neckBase")
                return 185;
            v.setSculpt(false);
            TorsoPanel head(v, [](J) { return false; }, true);
            std::unique_ptr<QWidget> headGuide(head.reference);
            head.project(folder.filePath("test.dgen"));
            v.setWorkspace("headNeck");
            head.sync();
            const auto crop = v.headNeck.refs[0].image;
            if (v.torso.active || v.workspace() != "headNeck" || v.armTest ||
                v.sculptRegion != "headNeck" || crop.isNull() ||
                crop.height() >= v.torso.refs[0].image.height() ||
                v.headNeck.frames[0].span >= v.torso.frames[0].span ||
                v.headNeck.frames[0].center.y() <= v.torso.frames[0].center.y() ||
                crop.pixelColor(49, 40) != QColor(Qt::black) || qAlpha(crop.pixel(0, 0)))
                return 192;
            {
                auto saved = s.celestial;
                auto history = changes;
                auto original = v.body.active().points;
                std::unique_ptr<QToolButton> menu(lineMenu(v, nullptr, [&](J j) {
                    execute(s, j);
                    v.refresh();
                    return true;
                }));
                menu->menu()->actions().at(2)->trigger();
                if (s.celestial["lineMode"] != "anatomy")
                    return 219;
                auto drawn = grab();
                execute(s, {{"command", "celestial.set"}, {"values", J{{"lineOpacity", 0}}}});
                if (drawn.isNull() || drawn == grab())
                    return 220;
                execute(s, {{"command", "celestial.set"},
                            {"values", J{{"lineOpacity", 90}, {"lineMode", "anime"}}}});
                const auto clean = grab();
                execute(s, {{"command", "celestial.set"}, {"values", J{{"jawShadow", 90}}}});
                const auto shaded = grab();
                execute(s, {{"command", "celestial.set"}, {"values", J{{"jawShadow", 0}}}});
                if (shaded.isNull() || shaded == clean || grab() != clean)
                    return 237;
                auto pt = v.panes().first().rect.center();
                auto pencil = Qt::ControlModifier | Qt::ShiftModifier;
                auto dest = pt + QPoint(19, 3);
                QTest::mousePress(&v, Qt::LeftButton, pencil, pt);
                QTest::mouseRelease(&v, Qt::LeftButton, pencil, dest);
                if (s.celestial["lineStrokes"].toArray().empty() || v.body.active().points != original ||
                    clean == grab())
                    return 221;
                auto strokes = s.celestial;
                QTest::mousePress(&v, Qt::LeftButton, pencil, pt);
                QTest::keyClick(&v, Qt::Key_Escape);
                QTest::mouseRelease(&v, Qt::LeftButton, pencil, dest);
                if (s.celestial != strokes)
                    return 222;
                changes.step(s, -1);
                if (!s.celestial["lineStrokes"].toArray().empty() || grab() != clean)
                    return 223;
                changes = history;
                s.celestial = saved;
                v.refresh();
                std::cout << "OK Anatomical lines, Vulkan coverage, brush cancel and undo\n";
            }
            auto heads = head.compare(true);
            if (heads.images.size() != 4 || heads.report["pose"] != "normal" ||
                heads.images["front"] == result.images["front"])
                return 193;
            auto regional = heads.report["views"].toObject();
            if (!regional["front"].toObject().contains("jawIoU") ||
                regional["front"].toObject().contains("chinIoU") ||
                regional["back"].toObject().contains("jawIoU") ||
                !regional["sideRight"].toObject().contains("chinIoU") ||
                regional["side"].toObject()["jawRect"].toArray().size() != 4)
                return 214;
            auto *ears = headGuide->findChild<QCheckBox *>("headNeckEars");
            if (!ears || !ears->isChecked() || !v.headEars() || heads.report["ears"] != true)
                return 199;
            auto withEars = grab();
            ears->click();
            auto bare = head.compare(false);
            if (v.headEars() || bare.report["ears"] != false || withEars == grab() ||
                heads.images["front"] == bare.images["front"] || v.body.meshes.size() != 1)
                return 200;
            ears->click();
            if (head.compare(false).images["front"] != heads.images["front"])
                return 201;
            v.headNeck.quad = true;
            if (v.panes().size() != 4 || !v.panes()[2].subset.isEmpty() || grab().isNull())
                return 194;
            v.focusLimb(2);
            auto skull = grab();
            v.headNeck.overlay = true;
            if (skull == grab() || v.panes()[0].side != "side")
                return 195;
            // The jaw sheet is a visual guide with a separate registration, not a full skull mask.
            QImage triptych(450, 125, QImage::Format_ARGB32);
            triptych.fill(Qt::black);
            for (int k = 0; k < 3; ++k)
                for (int y = 10; y < 110; ++y)
                    for (int x = 15; x < 130 - 10 * k; ++x)
                        triptych.setPixelColor(k * 150 + x, y, QColor(220, 140 + k * 20, 120));
            auto jawFile = folder.filePath("referencia/mandibula.png");
            if (!triptych.save(jawFile))
                return 239;
            head.project(folder.filePath("test.dgen"));
            head.sync();
            auto *jawTab = headGuide->findChild<QPushButton *>("jawReference");
            auto *toggle = headGuide->findChild<QCheckBox *>("plateOverlay");
            if (!jawTab || !toggle || !jawTab->isChecked() || !v.jawReference || v.headNeck.angle != 2 ||
                v.jawOverlay || v.jawRefs[2].image.width() != 105 || !v.jawRefs[1].image.isNull() ||
                v.headNeck.refs[0].image != crop)
                return 240;
            for (int k = 0; k < 3; ++k) {
                auto *button = headGuide->findChild<QPushButton *>("jawView" + QString::number(k));
                if (!button)
                    return 241;
                button->click();
                if (v.headNeck.angle != jawAngles[k] || !toggle->isEnabled() ||
                    v.jawRefs[jawAngles[k]].image.width() != 115 - k * 10)
                    return 242;
            }
            auto lowAngle = grab();
            toggle->click();
            if (!v.jawOverlay || v.headNeck.overlay ||
                !v.panes().first().label.contains("Contrapicado") || lowAngle.isNull() ||
                grab() == lowAngle)
                return 243;
            v.jawRefs[4].scale = 1.35;
            if (head.compare(true).images["front"] != heads.images["front"] || v.jawReference ||
                toggle->isEnabled())
                return 244;
            jawTab->click();
            if (!v.jawReference || !toggle->isChecked() || v.jawRefs[4].scale != 1.35f)
                return 245;
            if (!QFile::remove(jawFile))
                return 246;
            head.project(folder.filePath("test.dgen"));
            head.sync();
            if (v.jawReference || !v.jawRefs[4].image.isNull() || v.jawOverlay)
                return 247;
            v.focusLimb(2);
            v.headNeck.overlay = true;
            auto *part = head.findChild<QComboBox *>("headNeckZone");
            if (!part)
                return 196;
            auto *jaw = head.findChild<QPushButton *>("defineJaw");
            if (!jaw)
                return 215;
            auto oldHead = v.body.active().points;
            bool reverted = false;
            QTimer::singleShot(0, &head, [&] {
                auto *modal = QApplication::activeModalWidget();
                if (!modal)
                    return;
                auto *simulate = modal->findChild<QPushButton *>("simulateVolume");
                auto *edge = modal->findChild<QSpinBox *>("jawEdge");
                if (simulate && edge && edge->isVisible()) {
                    simulate->click();
                    bool changed = v.body.active().points != oldHead;
                    edge->setValue(60);
                    reverted = changed && v.body.active().points == oldHead;
                }
                modal->close();
            });
            jaw->click();
            if (!reverted || part->currentIndex() != headNeckZones.indexOf("jaw"))
                return 216;
            auto *chin = head.findChild<QPushButton *>("refineChin");
            if (!chin)
                return 230;
            bool profiled = false;
            QTimer::singleShot(0, &head, [&] {
                auto *modal = QApplication::activeModalWidget();
                if (!modal)
                    return;
                auto *simulate = modal->findChild<QPushButton *>("simulateVolume");
                auto *depth = modal->findChild<QLabel *>("submentalDepth");
                auto *height = modal->findChild<QSpinBox *>("chinHeight");
                if (simulate && depth && height && height->isVisible() && height->minimum() == -100) {
                    height->setValue(-10);
                    simulate->click();
                    profiled = depth->text().contains("mm →") && v.body.active().points != oldHead;
                }
                modal->close();
            });
            chin->click();
            if (!profiled || part->currentIndex() != headNeckZones.indexOf("chin") ||
                v.body.active().points != oldHead)
                return 231;
            auto *planes = head.findChild<QPushButton *>("facialPlanes");
            if (!planes)
                return 232;
            bool switched = false;
            QTimer::singleShot(0, &head, [&] {
                auto *modal = QApplication::activeModalWidget();
                if (!modal)
                    return;
                auto *simulate = modal->findChild<QPushButton *>("simulateVolume");
                auto *slice = modal->findChild<QComboBox *>("facialSlice");
                auto *span = modal->findChild<QLabel *>("facialWidth");
                auto *cheek = modal->findChild<QSpinBox *>("cheekProjection");
                if (simulate && slice && span && cheek && cheek->isVisible() && slice->isVisible()) {
                    simulate->click();
                    auto jawSpan = span->text();
                    auto preview = v.body.active().points;
                    slice->setCurrentIndex(1);
                    switched = jawSpan.contains("mm →") && span->text().contains("mm →") &&
                               jawSpan != span->text() && preview != oldHead &&
                               preview == v.body.active().points;
                    cheek->setValue(-20);
                    switched =
                        switched && v.body.active().points == oldHead && !span->text().contains("→");
                }
                modal->close();
            });
            planes->click();
            if (!switched || v.body.active().points != oldHead)
                return 233;
            auto *layers = head.findChild<QComboBox *>("jawLayers");
            auto *structure = head.findChild<QPushButton *>("volumeInspector");
            if (!layers || !structure || layers->count() != 7)
                return 234;
            layers->setCurrentIndex(1);
            if (v.jawMap != 1 || v.curvatureMap || v.reliefMap)
                return 235;
            const auto composite = grab();
            layers->setCurrentIndex(2);
            if (composite.isNull() || composite == grab())
                return 238;
            layers->setCurrentIndex(0);
            bool previewed = false;
            QTimer::singleShot(0, &head, [&] {
                auto *modal = QApplication::activeModalWidget();
                if (!modal)
                    return;
                auto *simulate = modal->findChild<QPushButton *>("simulateVolume");
                auto *shadow = modal->findChild<QSpinBox *>("jawShadow");
                auto *muscle = modal->findChild<QSpinBox *>("masseter");
                if (simulate && shadow && muscle && muscle->isVisible() && shadow->isVisible()) {
                    shadow->setValue(62);
                    simulate->click();
                    previewed = v.jawShadowPreview == 62 && v.body.active().points != oldHead;
                }
                modal->close();
            });
            structure->click();
            if (!previewed || v.jawShadowPreview != -1 || v.body.active().points != oldHead)
                return 236;
            auto *separate = head.findChild<QPushButton *>("separateJaw");
            if (!separate)
                return 217;
            bool section = false;
            QTimer::singleShot(0, &head, [&] {
                auto *modal = QApplication::activeModalWidget();
                if (!modal)
                    return;
                auto *simulate = modal->findChild<QPushButton *>("simulateVolume");
                auto *field = modal->findChild<QSpinBox *>("sagittalOffset");
                auto *depth = modal->findChild<QLabel *>("submentalDepth");
                auto *throat = modal->findChild<QSpinBox *>("throat");
                if (simulate && field && depth && throat && field->isVisible() && throat->isVisible()) {
                    field->setValue(-5);
                    simulate->click();
                    field->setValue(0);
                    section = depth->text().contains("mm →") && v.body.active().points != oldHead;
                    throat->setValue(50);
                    section =
                        section && !depth->text().contains("→") && v.body.active().points == oldHead;
                }
                modal->close();
            });
            separate->click();
            if (!section)
                return 218;
            v.setSculpt(true);
            if (!v.sculptMode || v.headEars() || v.workspace() != "headNeck" || v.sculptRegion != "jaw")
                return 197;
            v.setSculpt(false);
            v.setWorkspace("torso");
            if (v.headNeck.active || v.sculptRegion != "torso" || v.armTest != 3 ||
                torso.compare(false).images["side"] != movedProfile.images["side"])
                return 198;
            std::cout << "OK Head and neck crops, four views, overlay and independent sculpt mask\n";
            v.setWorkspace("body");
            if (v.torso.active || v.sculptRegion != "all" || v.armTest ||
                s.cam.target != savedCamera.target || s.anatomy.rest != prior.anatomy.rest ||
                changes.cursor != historySize)
                return 186;
            std::cout << "OK Torso workspace, paired plates, independent registration and rest sculpt\n";
        }
        v.setWorkspace("hands");
        LimbPanel hands(v, [&](J command) {
            auto result = execute(s, command);
            hands.report(result, false);
            return true;
        });
        std::unique_ptr<QWidget> reference(hands.reference);
        hands.sync();
        if (v.workspace() != "hands" || !v.bodyMode || v.sculptRegion != "hands" || v.posedBody())
            return 120;
        auto *compareHand = reference->findChild<QPushButton *>("compareHand");
        if (!compareHand || compareHand->isEnabled())
            return 128;
        auto *volume = reference->findChild<QPushButton *>("volumeHand");
        auto *cut = reference->findChild<QSlider *>("handSlice");
        auto *baseline = reference->findChild<QComboBox *>("handBaseline");
        if (!volume || !cut || !baseline)
            return 134;
        volume->click();
        if (!v.hand.volume || v.panes().first().side != "palmTips" || v.hand.slice.lines.empty())
            return 135;
        auto volumeFrame = grab();
        auto originalWidth = v.hand.slice.bounds.width();
        cut->setValue(72);
        if (v.hand.percent != 72 || qFuzzyCompare(v.hand.slice.bounds.width(), originalWidth) ||
            volumeFrame == grab())
            return 136;
        baseline->setCurrentIndex(1);
        v.focusLimb(2);
        if (v.panes().first().side != "fingertips" || volumeFrame == grab())
            return 137;
        v.hand.quad = true;
        if (v.panes().size() != 4 || v.panes()[1].side != "palmLittle")
            return 138;
        v.setLimbVolume(false, 0);
        hands.sync();
        if (!v.hand.geometry.indices.empty() || v.panes().first().side != "dorsal")
            return 139;
        QTemporaryDir temp;
        QImage sheet(320, 180, QImage::Format_ARGB32);
        sheet.fill(Qt::black);
        for (int y = 12; y < 159; ++y)
            for (int x = 0; x < 320; ++x)
                if (x % 80 >= 15 && x % 80 < 65)
                    sheet.setPixelColor(x, y, QColor("#e9b699"));
        if (!QDir(temp.path()).mkdir("referencia") || !sheet.save(temp.filePath("referencia/Manos.png")))
            return 129;
        hands.project(temp.filePath("sample.dgen"));
        hands.sync();
        if (!compareHand->isEnabled())
            return 130;
        compareHand->click();
        auto scored = [&] {
            int count = 0;
            for (auto *b : reference->findChildren<QPushButton *>())
                if (b->text().contains("%"))
                    ++count;
            return count == 4;
        };
        if (!QTest::qWaitFor(scored, 2500))
            return 131;
        auto comparison = hands.compare(false);
        if (comparison.images.size() != 4 || comparison.report["pose"] != "normal")
            return 132;
        volume->click();
        v.hand.reference(3).image = sheet;
        if (v.hand.refs[3].image == sheet || hands.compare(true).images.size() != 4 || v.hand.volume ||
            !compareHand->isChecked())
            return 140;
        v.focusLimb(0);
        auto *handPose = hands.findChild<QComboBox *>("handPose");
        auto *audit = hands.findChild<QPushButton *>("checkHand");
        if (!handPose || !audit)
            return 121;
        auto back = grab();
        v.focusLimb(1);
        if (back == grab())
            return 122;
        if (handPose->count() != handTests.size())
            return 142;
        for (QString name : {"opposition", "pinch"}) {
            handPose->setCurrentIndex(handTests.indexOf(name));
            if (v.armTest != armTests.indexOf(name) || hands.compare(false).report["pose"] != name)
                return 143;
        }
        handPose->setCurrentIndex(2);
        if (v.armTest != armTests.indexOf("grip"))
            return 123;
        if (hands.compare(true).report["pose"] != "grip")
            return 133;
        audit->click();
        v.hand.quad = true;
        if (v.panes().size() != 4 || v.panes()[3].side != "little")
            return 124;
        v.focusLimb(0);
        v.setSculpt(true);
        if (v.armTest || v.workspace() != "hands" || v.sculptRegion != "hands")
            return 125;
        auto middle = v.panes().first().rect.center();
        QTest::mousePress(&v, Qt::LeftButton, {}, middle);
        if (!v.stroke)
            return 126;
        QTest::keyClick(&v, Qt::Key_Escape);
        QTest::mouseRelease(&v, Qt::LeftButton, {}, middle);
        v.setSculpt(false);
        v.setWorkspace("body");
        if (v.hand.active || v.sculptRegion != "all" || s.cam.target != savedCamera.target ||
            s.cam.span != savedCamera.span || s.anatomy.rest != prior.anatomy.rest ||
            changes.cursor != historySize)
            return 127;
        std::cout << "OK Hand workspace, local cameras, tests and masked stroke cancellation\n";
        LimbPanel feet(
            v,
            [&](J command) {
                feet.report(execute(s, command), false);
                return true;
            },
            true);
        std::unique_ptr<QWidget> footGuide(feet.reference);
        feet.project(temp.filePath("sample.dgen"));
        v.setWorkspace("feet");
        feet.sync();
        auto *scoreFoot = footGuide->findChild<QPushButton *>("compareFoot");
        auto *footPose = feet.findChild<QComboBox *>("footPose");
        auto *footZone = feet.findChild<QComboBox *>("footZone");
        auto *volumeFoot = footGuide->findChild<QPushButton *>("volumeFoot");
        auto *footCut = footGuide->findChild<QSlider *>("footSlice");
        if (v.workspace() != "feet" || !v.foot.left || v.hand.active || v.sculptRegion != "feet" ||
            !scoreFoot || scoreFoot->isEnabled() || !footPose || !footZone || !volumeFoot || !footCut)
            return 150;
        if (!sheet.save(temp.filePath("referencia/Pies.png")))
            return 151;
        feet.project(temp.filePath("sample.dgen"));
        feet.sync();
        auto footComparison = feet.compare(true);
        if (!scoreFoot->isEnabled() || footComparison.images.size() != 4 ||
            footComparison.report["side"] != "left")
            return 152;
        QImage five(300, 200, QImage::Format_ARGB32);
        five.fill(Qt::black);
        for (int y = 10; y < 190; ++y)
            for (int x = 0; x < 300; ++x)
                if ((y < 92 && x % 100 >= 10 && x % 100 < 90) ||
                    (y > 101 && x % 150 >= 45 && x % 150 < 105))
                    five.setPixelColor(x, y, Qt::white);
        if (!QFile::remove(temp.filePath("referencia/Pies.png")) ||
            !five.save(temp.filePath("referencia/Pies referencia.png")))
            return 161;
        feet.project(temp.filePath("sample.dgen"));
        feet.sync();
        auto fiveResult = feet.compare(true);
        auto medial = fiveResult.report["views"].toObject()["medial"].toObject();
        if (fiveResult.images.size() != 4 || medial["excludedAboveAnkle"].toInt() <= 0 ||
            medial["fullIou"].toDouble() >= medial["iou"].toDouble() ||
            v.foot.photos[true][2].image.isNull() || v.foot.photos[false][2].image.isNull())
            return 162;
        auto instep = grab();
        v.focusLimb(1);
        if (instep == grab() || v.panes().first().side != "sole")
            return 153;
        footPose->setCurrentIndex(legTests.indexOf("toeCurl"));
        if (footPose->count() != legTests.size() || feet.compare(false).report["pose"] != "toeCurl" ||
            grab() == instep)
            return 173;
        footPose->setCurrentIndex(6);
        if (v.legTest != 6 || feet.compare(false).report["pose"] != "ankleFlex")
            return 154;
        volumeFoot->click();
        footCut->setValue(67);
        if (!v.foot.volume || v.foot.slice.lines.empty() || v.foot.percent != 67 ||
            v.panes().first().side != "outerOblique")
            return 155;
        v.foot.quad = true;
        if (v.panes().size() != 4 || v.panes().last().side != "heelBack")
            return 156;
        v.setLimbVolume(false, 1);
        footZone->setCurrentIndex(3);
        v.setSculpt(true);
        if (v.legTest || v.sculptRegion != "arch" || v.workspace() != "feet")
            return 157;
        QTest::mousePress(&v, Qt::LeftButton, {}, middle);
        if (!v.stroke)
            return 158;
        QTest::keyClick(&v, Qt::Key_Escape);
        QTest::mouseRelease(&v, Qt::LeftButton, {}, middle);
        v.setSculpt(false);
        v.setWorkspace("hands");
        if (v.foot.active || !v.hand.active || v.sculptRegion != "hands" ||
            v.hand.refs[0].image.isNull())
            return 159;
        v.setWorkspace("body");
        if (v.sculptRegion != "all" || s.cam.target != savedCamera.target ||
            s.anatomy.rest != prior.anatomy.rest || changes.cursor != historySize)
            return 160;
        std::cout << "OK Foot workspace, references, cuts, isolated brush and pose reset\n";
        v.setWorkspace("preview");
        if (v.hideHair || v.bodyMode || v.display().meshes.size() != prior.meshes.size() ||
            isolated == grab())
            return 92;
        // A foot sculpt must survive the switch to the complete character.
        const auto cage = s.meshes.first().points;
        execute(s, {{"command", "anatomy.detail"}, {"level", 2}});
        v.setWorkspace("feet");
        auto sole = v.display().active().points;
        auto low = std::min_element(sole.cbegin(), sole.cend(), [](V a, V b) { return a.y() < b.y(); }) -
                   sole.cbegin();
        auto &layer = s.anatomy.detail[1];
        layer.resize(sole.size());
        layer[low] = V(0, -.001f, 0);
        v.refresh();
        auto foot = v.display().active().points;
        if (sole[low] == foot[low])
            return 163;
        v.setWorkspace("preview");
        const auto &full = v.display();
        if (full.meshes.size() != s.meshes.size() || full.meshes.first().points.size() != foot.size() ||
            full.meshes.first().points[low] != foot[low] || full.meshes.first().points == foot ||
            full.anatomy.identity != s.anatomy.identity ||
            full.meshes.last().points != s.meshes.last().points || s.meshes.first().points != cage ||
            !currentMaster(s) || grab().isNull())
            return 164;
        const auto detailed = full.meshes.first().points;
        for (const auto &mode :
             {"face", "expression", "hair", "outfit", "material", "rig", "animation"}) {
            v.setWorkspace(mode);
            const auto &shown = v.display();
            if (v.workspace() != mode || !motionReady(shown) ||
                shown.meshes.first().visible != (mode != QString("hair") && s.meshes.first().visible) ||
                shown.meshes.first().points.constData() != detailed.constData() ||
                shown.meshes.first().points[low] != foot[low] ||
                shown.selection.object != s.selection.object || s.meshes.first().points != cage)
                return 166;
        }
        auto moving = grab();
        int revision = v.geom;
        s.motion.frame = duration(s.motion) / 2;
        v.updatePose();
        if (moving.isNull() || moving == v.grab() || v.geom != revision)
            return 167;
        s.motion.frame = prior.motion.frame;
        s.anatomy.detail[1][low] = {};
        v.refresh();
        if (v.display().meshes.at(0).points.at(low) != sole[low])
            return 168;
        v.setWorkspace("preview");
        execute(s, {{"command", "anatomy.detail"}, {"level", 0}});
        v.refresh();
        if (v.display().meshes.first().points != cage || changes.cursor != historySize)
            return 165;
        std::cout << "OK Sculpted sole across character workspaces, playback and return to base\n";
        std::cout << "OK Workspaces, neutral mesh, linked brush, cancel and undo\n";
    }
    s = {};
    for (auto &key : plateNames)
        s.refs[key].image = plate(key == "side");
    IntelligencePanel multiview(v, [&](J cmd) {
        execute(s, cmd);
        v.refresh();
        return true;
    });
    auto *estimate = multiview.findChild<QPushButton *>("analyze");
    auto *fit = multiview.findChild<QPushButton *>("fit");
    if (!estimate || !fit || !fit->isEnabled())
        return 69;
    estimate->click();
    if (!s.meshes.empty())
        return 70;
    fit->click();
    multiview.sync();
    if (v.panes().size() != 4 || s.meshes.size() != 1 || s.refs.size() != 3)
        return 71;
    execute(s, {{"command", "celestial.apply"}});
    ComparisonPanel comparison(v, [&](J cmd) { return execute(s, cmd); });
    auto overlay = comparison.findChild<QLabel *>("overlay_front");
    if (!overlay || comparison.refresh().isEmpty() || overlay->pixmap().isNull())
        return 77;
    auto bands = comparison.findChild<QComboBox *>("comparisonBand");
    auto preview = comparison.findChild<QPushButton *>("refinePreview");
    auto iterations = comparison.findChild<QSpinBox *>("refineIterations");
    if (!bands || !preview || !iterations || !preview->isEnabled() || bands->count() != 7)
        return 78;
    auto *topImage = comparison.findChild<QLabel *>("overlay_top");
    auto *topScore = comparison.findChild<QLabel *>("score_top");
    if (!topImage || !topScore || !topImage->isHidden())
        return 117;
    s.refs["top"].image = headSheet().copy(420, 440, 420, 440);
    auto four = comparison.refresh();
    if (!four["views"].toObject().contains("top") || topImage->isHidden() ||
        topImage->pixmap().isNull() || !topScore->text().contains("Arriba"))
        return 118;
    auto fullScore = topScore->text();
    bands->setCurrentIndex(3);
    if (topScore->text() != fullScore || topImage->pixmap().isNull())
        return 119;
    s.refs.remove("top");
    comparison.refresh();
    if (!topImage->isHidden() || !topImage->pixmap().isNull() || !topScore->text().isEmpty())
        return 120;
    auto originalRest = s.anatomy.rest;
    iterations->setValue(1);
    preview->click();
    if (s.anatomy.rest != originalRest || overlay->pixmap().isNull() ||
        comparison.findChild<QLabel *>("refineOutcome")->text().isEmpty())
        return 79;
    auto regular = s.refs;
    auto sheet = headSheet();
    s.refs["head_front"].image = sheet.copy(0, 0, 420, 440);
    s.refs["head_back"].image = sheet.copy(420, 0, 420, 440);
    s.refs["head_side"].image = sheet.copy(0, 440, 420, 440);
    comparison.configure(false, true, true);
    if (comparison.refresh()["head"] != true || bands->currentIndex() != 1 || overlay->pixmap().isNull())
        return 83;
    comparison.configure(false, true, false);
    s.refs = regular;
    auto cleanPlate = grab();
    v.comparePlates = true;
    if (cleanPlate.isNull() || cleanPlate == grab())
        return 72;
    std::cout << "OK Intelligence analyzer, fit, four panes and reference overlay\n";
    v.hide();
    {
        LiveWindow live(inst, false);
        live.append(s, "genesis_fit");
        QTest::qWait(200);
        auto *track = live.findChild<QSlider *>("step");
        auto *toggle = live.findChild<QPushButton *>("follow");
        if (!live.isVisible() || !track || !toggle || track->value() != 1)
            return 73;
        toggle->click();
        live.append(s, "celestial.apply");
        QTest::qWait(620);
        if (track->value() != 1 || track->maximum() != 2)
            return 74;
        toggle->click();
        QTest::qWait(700);
        if (track->value() != 2)
            return 75;
        track->setValue(1);
        if (toggle->text() != "Continuar")
            return 76;
        live.hide();
    }
    std::cout << "OK Live preview, pause, resume and seek\n";
    std::cout << "OK Vulkan, picking, Tab, Shift, G, X, confirm, Esc, capture\n";
    return 0;
}
