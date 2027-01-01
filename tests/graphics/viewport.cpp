#include "ui/theme.h"
#include "ui/uifont.h"
#include <QDialog>
#include <QTimer>
#include <QTabWidget>
#include <QTabBar>
#include <QButtonGroup>
#include <QTableWidget>
#include "studio/live.h"
#include "appearance/identity.h"
#include "panels/comparisonpanel.h"
#include "panels/intelligencepanel.h"
#include "../support/character.h"
#include "../support/display.h"
#include "../support/plates.h"
#include "animation/motion.h"
#include "animation/motionpanel.h"
#include "animation/clipshelf.h"
#include "panels/celestialpanel.h"
#include <QToolButton>
#include <QMenu>
#include "panels/atelierpanel.h"
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QSpinBox>
#include "panels/strandpanel.h"
#include "appearance/strands.h"
#include "panels/identitypanel.h"
#include <QPushButton>
#include "viewport/view.h"
#include "panels/anatomypanel.h"
#include "panels/handpanel.h"
#include "panels/torsopanel.h"
#include <QSlider>
#include <QScrollArea>
#include <QWheelEvent>
#include <QLabel>
#include <QApplication>
#include <QTest>
#include <QTemporaryDir>
#include <iostream>
#include <source_location>
using namespace deylam;
// Exit codes stop at 255 and one number covered several checks. The line names the check.
static int failed(std::source_location where = std::source_location::current()) {
    std::cerr << "Viewport line " << where.line() << '\n';
    return 1;
}
// The desktop moves the focus between windows during the test, and losing it cancels a
// stroke. Typing somewhere can also reach this window. Real keys carry a native code and
// the ones from QTest do not.
struct Desktop : QObject {
    using QObject::QObject;
    bool eventFilter(QObject *, QEvent *e) override {
        switch (e->type()) {
        case QEvent::FocusIn:
        case QEvent::FocusOut:
        case QEvent::Enter:
        case QEvent::Leave:
            return true;
        case QEvent::KeyPress:
        case QEvent::KeyRelease:
            return static_cast<QKeyEvent *>(e)->nativeScanCode() != 0;
        default:
            return false;
        }
    }
};
// Rounding moves a few pixels by one level between equal frames when the GPU
// is shared with another program. A real difference is described.
static bool same(const QImage &a, const QImage &b) {
    if (a.isNull() || a.size() != b.size())
        return false;
    int count = 0, most = 0;
    QRect area;
    for (int y = 0; y < a.height(); ++y)
        for (int x = 0; x < a.width(); ++x) {
            const QRgb p = a.pixel(x, y), q = b.pixel(x, y);
            const int gap = std::max({std::abs(qRed(p) - qRed(q)), std::abs(qGreen(p) - qGreen(q)),
                                      std::abs(qBlue(p) - qBlue(q)), std::abs(qAlpha(p) - qAlpha(q))});
            if (gap <= 2)
                continue;
            ++count;
            most = std::max(most, gap);
            area |= QRect(x, y, 1, 1);
        }
    if (count)
        std::cerr << count << " pixels differ, up to " << most << " levels, from " << area.left() << ','
                  << area.top() << " to " << area.right() << ',' << area.bottom() << '\n';
    return !count;
}
int main(int argc, char **argv) {
    deylam::configureTestDisplay();
    QApplication app(argc, argv);
    app.setFont(interfaceFont());
    QVulkanInstance inst;
    inst.setApiVersion({1, 2, 0});
    if (inst.supportedExtensions().contains("VK_EXT_swapchain_colorspace"))
        inst.setExtensions({"VK_EXT_swapchain_colorspace"});
    if (!inst.create())
        return failed();
    View v;
    auto hideOnExit = qScopeGuard([&] { v.hide(); });
    v.setVulkanInstance(&inst);
    // Keep the compositor from tiling the test between scripted clicks.
    // QTest delivers input directly, so desktop input must not alter the camera.
    v.QWindow::setFlags(Qt::Tool | Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput);
    v.setMinimumSize({720, 640});
    v.setMaximumSize({720, 640});
    v.resize(720, 640);
    Desktop desktop;
    v.installEventFilter(&desktop);
    auto &s = v.scene;
    s.append(primitive("cube"));
    s.frame();
    execute(s, {{"command", "camera.set"}, {"view", "front"}});
    s.selection = {};
    // grab() can return a cached image while Qt rebuilds the swap chain.
    // Only accept a capture completed during this request.
    bool captureFailed = false;
    auto shot = [&] {
        QImage image;
        auto connection = QObject::connect(&v, &QVulkanWindow::frameGrabbed, &v,
                                           [&](const QImage &frame) { image = frame; });
        auto disconnect = qScopeGuard([&] { QObject::disconnect(connection); });
        for (int i = 0; i < 100; ++i) {
            if (v.isExposed() && v.isValid())
                v.grab();
            if (!image.isNull())
                return image;
            QTest::qWait(10);
        }
        captureFailed = true;
        std::cerr << "Vulkan capture timeout on " << app.platformName().toStdString()
                  << ", exposed=" << v.isExposed()
                  << ", valid=" << v.isValid() << ", frames=" << v.frames << '\n';
        return QImage{};
    };
    auto grab = [&] {
        v.refresh();
        QCoreApplication::processEvents();
        return shot();
    };
    int commits = 0;
    v.changed = [&] { v.refresh(); };
    v.info = [](QString) {};
    v.commit = [&](Scene, QString) { commits++; };
    v.show();
    if (!QTest::qWaitForWindowExposed(&v))
        return failed();
    if (!QTest::qWaitFor([&] { return v.isValid() && v.frames > 0; }, 5000))
        return failed();
    auto p = v.panes().first();
    auto center = p.rect.center();
    QTest::mouseClick(&v, Qt::LeftButton, {}, center);
    if (s.selection.object != 0)
        return failed();
    QTest::keyClick(&v, Qt::Key_Tab);
    if (s.edit)
        return failed();
    QTest::keyClick(&v, Qt::Key_Tab, Qt::ControlModifier);
    if (!s.edit)
        return failed();
    auto screen = [&](int i) {
        auto n = p.vp.map(s.active().points[i]);
        return center + QPoint(n.x() * p.rect.width() / 2, -n.y() * p.rect.height() / 2);
    };
    QTest::mouseClick(&v, Qt::LeftButton, {}, screen(6));
    QTest::mouseClick(&v, Qt::LeftButton, Qt::ShiftModifier, screen(7));
    if (s.selection.vertices != QSet<int>{6, 7})
        return failed();
    QTest::keyClick(&v, Qt::Key_G);
    QTest::keyClick(&v, Qt::Key_X);
    auto dest = v.start.toPoint() + QPoint(18, 0);
    QTest::mouseMove(&v, dest);
    QTest::keyClick(&v, Qt::Key_Return);
    if (commits != 1 || s.active().points[6].x() <= .5)
        return failed();
    QTest::keyClick(&v, Qt::Key_R);
    QTest::keyClick(&v, Qt::Key_Escape);
    if (!v.tool.isEmpty() || commits != 1)
        return failed();
    s.quad = true;
    s.style = "edges";
    if (v.panes().size() != 4 || !v.supportsGrab() || grab().isNull())
        return failed();
    // The dye is still visible through the glass when the interior is bare.
    s = Scene{};
    execute(s, {{"command", "potion.create"}});
    const auto filled = grab();
    s.active().visible = false;
    const auto emptyVial = grab();
    if (filled.isNull() || emptyVial.size() != filled.size())
        return failed();
    const QRect liquid(filled.width() / 2 - 12, filled.height() * 2 / 3, 24, 24);
    if (filled.copy(liquid) == emptyVial.copy(liquid) ||
        !same(filled.copy(0, 0, 60, 60), emptyVial.copy(0, 0, 60, 60)))
        return failed();
    s = Scene{};
    s.append(primitive("sculpt_sphere"));
    s.frame();
    execute(s, {{"command", "camera.set"}, {"view", "front"}});
    auto withAxes = grab();
    s.axes = s.grid = false;
    auto withoutAxes = grab();
    // The grid and axes behind the sphere must not be visible through its center.
    QRect patch(withAxes.width() / 2 - 40, withAxes.height() / 2 - 40, 80, 80);
    if (!same(withAxes.copy(patch), withoutAxes.copy(patch))) {
        std::cerr << "Axes visible through sphere\n";
        return failed();
    }
    lightTheme = true;
    const auto dawn = grab();
    lightTheme = false;
    if (dawn.isNull() || qGray(dawn.pixel(8, 8)) < qGray(withoutAxes.pixel(8, 8)) + 80 ||
        !same(dawn.copy(patch), withoutAxes.copy(patch))) {
        std::cerr << "Theme should change the background and preserve the sphere\n";
        return failed();
    }
    auto original = s.active().points;
    QTest::keyClick(&v, Qt::Key_B);
    if (!v.sculptMode)
        return failed();
    QTest::mousePress(&v, Qt::LeftButton, {}, center);
    QTest::mouseMove(&v, center + QPoint(40, 0));
    if (original == s.active().points)
        return failed();
    QTest::keyClick(&v, Qt::Key_Escape);
    QTest::mouseRelease(&v, Qt::LeftButton, {}, center);
    if (commits != 1 || original != s.active().points)
        return failed();
    // Losing the focus in the middle of a stroke cancels it too.
    QTest::mousePress(&v, Qt::LeftButton, {}, center);
    QTest::mouseMove(&v, center + QPoint(40, 0));
    v.removeEventFilter(&desktop);
    QFocusEvent away(QEvent::FocusOut);
    QCoreApplication::sendEvent(&v, &away);
    v.installEventFilter(&desktop);
    QTest::mouseRelease(&v, Qt::LeftButton, {}, center);
    if (v.stroke || commits != 1 || original != s.active().points)
        return failed();
    QTest::mousePress(&v, Qt::LeftButton, {}, center);
    QTest::mouseMove(&v, center + QPoint(36, 0));
    QTest::mouseRelease(&v, Qt::LeftButton, {}, center + QPoint(70, 0));
    if (commits != 2 || original == s.active().points || v.stroke)
        return failed();
    QTest::mousePress(&v, Qt::LeftButton, Qt::ShiftModifier, center);
    if (v.dab.brush != Brush::Smooth)
        return failed();
    QTest::mouseRelease(&v, Qt::LeftButton, Qt::ShiftModifier, center);
    if (commits != 3)
        return failed();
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
            return failed();
        auto before = s;
        v.radius = 23;
        QTest::mousePress(&v, Qt::LeftButton, {}, center);
        QTest::mouseMove(&v, center + QPoint(24, 0));
        QTest::mouseRelease(&v, Qt::LeftButton, {}, center + QPoint(24, 0));
        if (commits != 4 || s.active().points == before.active().points)
            return failed();
        for (int i = 0; i < s.meshes.size(); i++) {
            if (i != s.selection.object && s.meshes[i].points != before.meshes[i].points)
                return failed();
            if (s.meshes[i].faces != before.meshes[i].faces)
                return failed();
        }
        std::cout << "OK local stroke on " << s.active().name.toStdString() << "\n";
    }
    s = Scene{};
    s.append(primitive("cube"));
    s.frame();
    execute(s, {{"command", "camera.set"}, {"view", "front"}});
    QTest::keyClick(&v, Qt::Key_T);
    if (!v.topologyMode || v.sculptMode)
        return failed();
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
        return failed();
    at(2, -50);
    at(50, -50);
    at(50, 50);
    at(2, 50);
    if (commits != baseline + 2 || s.meshes[1].points.size() != 6 || s.meshes[1].faces.size() != 2)
        return failed();
    at(60, 60);
    QTest::keyClick(&v, Qt::Key_Escape);
    if (!v.corners.empty() || !v.drawing)
        return failed();
    QTest::keyClick(&v, Qt::Key_Escape);
    if (v.drawing || !v.topologyMode)
        return failed();
    s = character();
    QTest::keyClick(&v, Qt::Key_A);
    if (!v.anatomyMode || v.topologyMode || v.sculptMode)
        return failed();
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
        return failed();
    auto initial = s.active().points;
    slider->setSliderDown(true);
    slider->setValue(175);
    slider->setValue(170);
    slider->setSliderDown(false);
    if (s.anatomy.params["height"] != 170 || initial == s.active().points || changes.cursor != 1)
        return failed();
    changes.step(s, -1);
    panel.sync();
    if (slider->value() != 180 || s.active().points != initial || changes.cursor != 0)
        return failed();
    QTest::keyClick(&v, Qt::Key_B);
    if (v.anatomyMode || !v.sculptMode)
        return failed();
    std::cout << "OK Anatomy slider, single-step undo, mode switching\n";
    QTest::keyClick(&v, Qt::Key_I);
    if (!v.identityMode || v.sculptMode || v.anatomyMode || v.topologyMode)
        return failed();
    // The character already has a face. The factory body needs one.
    if (s.anatomy.identity.isEmpty())
        execute(s, {{"command", "identity.create"}});
    else
        execute(s, {{"command", "identity.frame"}, {"view", "front"}});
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
        return failed();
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
            return failed();
        for (QString key : {"sideRight", "side", "front"}) {
            auto *button = plates.findChild<QPushButton *>("face_" + key);
            if (!button || button->icon().isNull())
                return failed();
            button->click();
            if (!button->isChecked() || v.panes().first().side != key)
                return failed();
        }
        overlay->click();
        if (!v.faceOverlay)
            return failed();
        overlay->click();
        // Each expression has its drawing, and choosing one shows it.
        s.refs["expression_happy"].image = QImage(12, 16, QImage::Format_ARGB32);
        s.refs["expression_happy"].image.fill(Qt::magenta);
        v.expressionMode = true;
        PortraitReferences feelings(v, [&](J) { return true; }, PortraitReferences::Expression);
        feelings.sync();
        auto *happy = feelings.findChild<QPushButton *>("expression_happy"), *sad = feelings.findChild<QPushButton *>("expression_sad");
        if (!v.expressionReferences() || v.faceReferences() || !happy || !happy->isEnabled() || !sad || sad->isEnabled())
            return failed();
        happy->click();
        if (v.expressionShown != "happy" || !happy->isChecked())
            return failed();
        v.expressionShown = "neutral";
        v.expressionMode = false;
        // The garments have their own panel, with the overlay off until it is asked.
        const auto camera = s.cam;
        s.refs["wear_cape_front"].image = s.refs["wear_cape_back"].image = QImage(12, 16, QImage::Format_ARGB32);
        v.identityMode = false;
        v.atelierMode = true;
        PortraitReferences wardrobe(v, [&](J j) { execute(s, j); return true; }, PortraitReferences::Garment);
        wardrobe.sync();
        auto *cape = wardrobe.findChild<QPushButton *>("wear_cape"), *boots = wardrobe.findChild<QPushButton *>("wear_boots");
        auto *layer = wardrobe.findChild<QCheckBox *>("garmentOverlay");
        if (!v.garmentReferences() || !cape || !cape->isEnabled() || !boots || boots->isEnabled() || !layer || layer->isChecked())
            return failed();
        execute(s, {{"command", "camera.set"}, {"view", "back"}});
        cape->click(); // Keeps looking from behind
        if (v.garmentShown != "cape" || !cape->isChecked() || s.cam.side != "back")
            return failed();
        layer->click();
        if (!v.garmentOverlay || v.faceOverlay)
            return failed();
        v.garmentOverlay = v.atelierMode = false;
        v.garmentShown = "full";
        v.identityMode = true;
        s.cam = camera;
        s.refs = refs;
    }
    auto *link = face.findChild<QCheckBox *>("useSculptedHead");
    if (!link)
        return failed();
    // The factory face shapes its own head. The character keeps the sculpted one.
    auto linked = [&](bool on) {
        return link->isChecked() == on && face.findChild<QSlider *>("skullWidth")->isEnabled() != on &&
               face.findChild<QSlider *>("earLength")->isEnabled() && blink->isEnabled() &&
               (!on || s.meshes.first().points == bodyStudy(s).active().points);
    };
    face.sync();
    const bool sculpted = link->isChecked();
    auto rest = s.anatomy.evaluated;
    if (!linked(sculpted))
        return failed();
    link->click();
    face.sync();
    if (!linked(!sculpted))
        return failed();
    changes.step(s, -1);
    face.sync();
    if (!linked(sculpted) || s.anatomy.evaluated != rest)
        return failed();
    blink->setSliderDown(true);
    blink->setValue(55);
    blink->setValue(100);
    blink->setSliderDown(false);
    if (s.anatomy.identity["blink"] != 100 || changes.cursor != 1 || s.anatomy.evaluated == rest)
        return failed();
    changes.step(s, -1);
    face.sync();
    if (blink->value() != 0 || s.anatomy.evaluated != rest)
        return failed();
    happy->click();
    if (s.anatomy.identity["smile"] != 92 || changes.cursor != 1)
        return failed();
    if (grab().isNull())
        return failed();
    QTest::keyClick(&v, Qt::Key_A);
    if (v.identityMode || !v.anatomyMode || s.cam.span < 1)
        return failed();
    std::cout << "OK Identity live blink, undo, pose and portrait mode\n";
    execute(s, {{"command", "strands.create"}, {"style", "short"}});
    QTest::keyClick(&v, Qt::Key_H);
    if (!v.strandsMode || v.identityMode || v.anatomyMode || selectedLock(s) != 0)
        return failed();
    {
        auto refs = s.refs;
        auto hair = s.anatomy.hair;
        PortraitReferences panel(v, [&](J cmd) {
            execute(s, cmd);
            return true;
        }, PortraitReferences::Hair);
        for (QString k : {"front", "side", "back", "top"}) {
            auto &image = s.refs["hair_" + k].image;
            image = QImage(20, 18, QImage::Format_RGB32);
            image.fill(Qt::yellow);
        }
        panel.sync();
        for (QString k : {"side", "back", "top", "front"}) {
            auto *button = panel.findChild<QPushButton *>("hair_" + k);
            if (!button || button->icon().isNull())
                return failed();
            button->click();
            if (!button->isChecked() || v.panes().first().side != k || s.anatomy.hair != hair)
                return failed();
        }
        auto *overlay = panel.findChild<QCheckBox *>("hairOverlay");
        if (!overlay || !v.hairReferences())
            return failed();
        overlay->click();
        if (!v.hairOverlay || v.faceOverlay)
            return failed();
        auto *scale = panel.findChild<QSpinBox *>("hairScale");
        if (!scale || !scale->isEnabled())
            return failed();
        scale->setValue(106);
        if (qRound(s.refs["hair_front"].scale * 100) != 106 || s.refs["hair_side"].scale != 1)
            return failed();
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
        return failed();
    auto initialHair = s.anatomy.hair;
    {
        auto *button = strands.findChild<QPushButton *>("hairCoverage");
        if (!button)
            return failed();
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
            return failed();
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
            return failed();
        changes.step(s, -1);
        if (changes.cursor != cursor || s.anatomy.hair != initialHair)
            return failed();
    }
    {
        auto *fit = strands.findChild<QPushButton *>("hairIntegration");
        if (!fit || !strands.findChild<QCheckBox *>("protectGuide") ||
            !strands.findChild<QPushButton *>("hairCompare"))
            return failed();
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
            return failed();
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
            return failed();
        changes.step(s, -1);
        if (changes.cursor != cursor || s.refs.contains("mask_hair_front"))
            return failed();
        s.refs = refs;
    }
    auto *solo = strands.findChild<QCheckBox *>("hairOnly");
    if (!solo || solo->isChecked())
        return failed();
    {
        auto *mode = strands.findChild<QComboBox *>("hairXray");
        auto *opacity = strands.findChild<QSlider *>("xrayOpacity");
        if (!mode || !opacity || opacity->isEnabled() || v.inspectingHair())
            return failed();
        auto original = grab();
        mode->setCurrentIndex(mode->findData("character"));
        if (!v.inspectingHair() || !opacity->isEnabled())
            return failed();
        auto ghost = grab();
        opacity->setValue(70);
        auto darker = grab();
        mode->setCurrentIndex(mode->findData("hair"));
        auto translucentHair = grab();
        if (ghost.isNull() || original.isNull() || darker.isNull() || translucentHair.isNull() ||
            original == ghost || ghost == darker || darker == translucentHair ||
            translucentHair == original || ghost.pixelColor(5, 5).alpha() != 255)
            return failed();
        solo->click();
        if (v.inspectingHair() || mode->isEnabled())
            return failed();
        solo->click();
        if (!v.inspectingHair() || !mode->isEnabled())
            return failed();
        mode->setCurrentIndex(mode->findData("off"));
        if (!same(original, grab()) || changes.cursor != cursor || s.anatomy.hair != initialHair)
            return failed();
    }
    {
        const int cap = firstLock(s) - 1;
        s.meshes.last().visible = false;
        auto original = s;
        solo->click();
        if (!v.isolatingHair() || v.display().meshes.at(cap).visible ||
            v.display().meshes.last().visible || changes.cursor != cursor)
            return failed();
        for (int i = 0; i < s.meshes.size(); ++i) {
            if (s.meshes.at(i).visible != original.meshes.at(i).visible ||
                v.display().meshes.at(i).visible != (i > cap && s.meshes.at(i).visible))
                return failed();
        }
        solo->click();
        if (!v.display().meshes.first().visible || !v.display().meshes.at(cap).visible ||
            v.display().meshes.last().visible || s.anatomy.hair != initialHair || changes.cursor != cursor)
            return failed();
        s.meshes.last().visible = true;
        solo->click();
    }
    {
        auto *rear = strands.findChild<QSlider *>("backVolume");
        auto *reset = strands.findChild<QPushButton *>("resetHairZones");
        if (!rear || !reset || rear->value() != 100)
            return failed();
        rear->setSliderDown(true);
        rear->setValue(90);
        rear->setValue(85);
        rear->setSliderDown(false);
        if (changes.cursor != cursor + 1 || s.anatomy.hair.backVolume != 85)
            return failed();
        reset->click();
        if (s.anatomy.hair != initialHair)
            return failed();
        changes.step(s, -1);
        if (s.anatomy.hair.backVolume != 85)
            return failed();
        changes.step(s, -1);
        strands.sync();
        if (changes.cursor != cursor || rear->value() != 100)
            return failed();
    }
    width->setSliderDown(true);
    width->setValue(36);
    width->setValue(40);
    width->setSliderDown(false);
    if (changes.cursor != cursor + 1 || s.anatomy.hair.locks.first().width != 40)
        return failed();
    changes.step(s, -1);
    if (s.anatomy.hair != initialHair)
        return failed();
    auto hairPane = v.panes().first();
    auto tip = hairPane.vp.map(guidePoints(s.anatomy, 0).last());
    QPoint origin(qRound((tip.x() + 1) * v.width() / 2), qRound((1 - tip.y()) * v.height() / 2));
    QPoint destTip = origin + QPoint(14, 5);
    QTest::mousePress(&v, Qt::LeftButton, {}, origin);
    if (v.dragKnot != 4)
        return failed();
    QTest::mouseMove(&v, destTip);
    QTest::keyClick(&v, Qt::Key_Escape);
    QTest::mouseRelease(&v, Qt::LeftButton, {}, destTip);
    if (v.dragKnot != -1 || !v.strandsMode || initialHair != s.anatomy.hair || changes.cursor != cursor)
        return failed();
    QTest::mousePress(&v, Qt::LeftButton, {}, origin);
    QTest::mouseMove(&v, destTip);
    QTest::mouseRelease(&v, Qt::LeftButton, {}, destTip);
    auto moved = hairPane.vp.map(guidePoints(s.anatomy, 0).last());
    if (changes.cursor != cursor + 1 || v.dragKnot != -1 ||
        std::abs((moved.x() - tip.x()) * v.width() / 2 - 14) > .05)
        return failed();
    changes.step(s, -1);
    if (initialHair != s.anatomy.hair || shot().isNull())
        return failed();
    auto *anime = strands.findChild<QPushButton *>("animeProfile");
    auto *copyProfile = strands.findChild<QPushButton *>("copyProfile");
    auto *comb = strands.findChild<QCheckBox *>("combHair");
    if (!anime || !copyProfile || !comb)
        return failed();
    anime->click();
    copyProfile->click();
    if (s.anatomy.hair.locks[1].thickness != 52 || changes.cursor != cursor + 2)
        return failed();
    comb->click();
    QTest::mousePress(&v, Qt::LeftButton, {}, origin);
    QTest::mouseMove(&v, destTip);
    QTest::mouseRelease(&v, Qt::LeftButton, {}, destTip);
    if (changes.cursor != cursor + 3 || !v.combHair ||
        s.anatomy.hair.locks[0].points.first() != initialHair.locks[0].points.first() ||
        s.anatomy.hair.locks[0].points.last() == initialHair.locks[0].points.last())
        return failed();
    comb->click();
    for (int i = 0; i < 3; ++i)
        changes.step(s, -1);
    if (initialHair != s.anatomy.hair)
        return failed();
    QTest::keyClick(&v, Qt::Key_I);
    if (v.strandsMode || !v.identityMode || v.isolatingHair() || !v.display().meshes.first().visible)
        return failed();
    face.sync();
    auto *hide = face.findChild<QCheckBox *>("hideHair");
    if (!hide || !hide->isEnabled())
        return failed();
    auto portraitWithHair = grab();
    hide->click();
    if (!v.hideHair || portraitWithHair == grab() || !s.meshes.last().visible)
        return failed();
    hide->click();
    if (v.hideHair)
        return failed();
    std::cout << "OK Strands guide drag, cancel, undo, inspector and mode switching\n";
    execute(s, {{"command", "atelier.create"}, {"style", "astral"}});
    QTest::keyClick(&v, Qt::Key_V);
    if (!v.atelierMode || v.strandsMode || v.identityMode || s.cam.span < 1)
        return failed();
    AtelierPanel wardrobe(v, [&](J cmd) {
        auto old = s;
        execute(s, cmd);
        v.commit(old, "atelier");
        return true;
    });
    wardrobe.setAttribute(Qt::WA_DontShowOnScreen);
    wardrobe.resize(280, 850);
    wardrobe.show();
    QApplication::processEvents();
    auto *outfitTabs = wardrobe.findChild<QTabWidget *>("outfitTabs");
    auto *choices = wardrobe.findChild<QWidget *>("outfitChoices");
    auto *buttons = outfitTabs ? outfitTabs->findChild<QButtonGroup *>() : nullptr;
    if (!outfitTabs || !choices || !buttons || !choices->isVisible() || outfitTabs->tabBar()->isVisible() ||
        buttons->buttons().size() != 6)
        return failed();
    for (int i = 0; i < 6; ++i) {
        auto *button = buttons->button(i);
        if (!button || !button->isVisible() || !choices->rect().contains(button->geometry()))
            return failed();
        button->click();
        if (outfitTabs->currentIndex() != i)
            return failed();
    }
    wardrobe.resize(580, 850);
    QApplication::processEvents();
    if (choices->isVisible() || !outfitTabs->tabBar()->isVisible() || outfitTabs->currentIndex() != 5)
        return failed();
    outfitTabs->setCurrentIndex(0);
    if (!buttons->button(0)->isChecked())
        return failed();
    wardrobe.hide();
    int step = changes.cursor;
    auto *length = wardrobe.findChild<QSlider *>("length");
    auto *coat = wardrobe.findChild<QCheckBox *>("coat");
    if (!length || !coat || !coat->isChecked() || length->value() != 72)
        return failed();
    length->setSliderDown(true);
    length->setValue(48);
    length->setValue(45);
    length->setSliderDown(false);
    if (s.anatomy.outfit["length"] != 45 || changes.cursor != step + 1)
        return failed();
    changes.step(s, -1);
    wardrobe.sync();
    if (length->value() != 72 || s.anatomy.hair != initialHair)
        return failed();
    coat->click();
    wardrobe.sync();
    if (length->isEnabled() || s.anatomy.outfit["coat"] != false || changes.cursor != step + 1)
        return failed();
    if (grab().isNull())
        return failed();
    QTest::keyClick(&v, Qt::Key_H);
    if (v.atelierMode || !v.strandsMode)
        return failed();
    std::cout << "OK Atelier slider, toggling garments, undo, viewport and mode switching\n";
    QTest::keyClick(&v, Qt::Key_C);
    if (!v.celestialMode || v.strandsMode || !s.celestial.empty())
        return failed();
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
        return failed();
    studio->click();
    lightingPanel.sync();
    auto lit = grab();
    if (lit.isNull() || lit == solid || !s.celestial["enabled"].toBool())
        return failed();
    auto *hairShadow = lightingPanel.findChild<QSlider *>("hairShadow");
    if (!hairShadow || hairShadow->value() != 0)
        return failed();
    hairShadow->setValue(90);
    if (grab() == lit)
        return failed();
    v.hideHair = true;
    auto bare = grab();
    changes.step(s, -1);
    lightingPanel.sync();
    if (hairShadow->value() != 0 || !same(grab(), bare))
        return failed();
    auto *hairInk = lightingPanel.findChild<QSlider *>("hairInk");
    if (!hairInk || hairInk->value() != 0)
        return failed();
    hairInk->setValue(85);
    if (!same(grab(), bare))
        return failed();
    v.hideHair = false;
    if (grab() == lit)
        return failed();
    changes.step(s, -1);
    lightingPanel.sync();
    if (hairInk->value() != 0 || !same(grab(), lit))
        return failed();
    // Folds are drawn on the garments, without touching their mesh.
    auto *folds = lightingPanel.findChild<QSlider *>("clothFolds");
    if (!folds || folds->value() != 80)
        return failed();
    const auto garments = s.meshes;
    folds->setValue(0);
    if (same(grab(), lit) || s.meshes.last().points != garments.last().points)
        return failed();
    changes.step(s, -1);
    lightingPanel.sync();
    if (folds->value() != 80 || !same(grab(), lit))
        return failed();
    // Braids and ink lines are thinner than a pixel at this distance.
    if (v.supportedSampleCounts().contains(4) && v.sampleCountFlagBits() != VK_SAMPLE_COUNT_4_BIT)
        return failed();
    step = changes.cursor;
    inkWidth->setSliderDown(true);
    inkWidth->setValue(20);
    inkWidth->setValue(0);
    inkWidth->setSliderDown(false);
    if (changes.cursor != step + 1 || s.celestial["width"] != 0 || grab() == lit)
        return failed();
    changes.step(s, -1);
    lightingPanel.sync();
    if (inkWidth->value() != 13 || !same(grab(), lit))
        return failed();
    azimuth->setValue(70);
    if (grab() == lit)
        return failed();
    shine->setValue(75);
    if (s.materials["Wear.Doublet"].toObject()["shine"] != 75)
        return failed();
    QTest::keyClick(&v, Qt::Key_Escape);
    if (v.celestialMode || !s.celestial["enabled"].toBool())
        return failed();
    std::cout << "OK Celestial inspector, outline pass, light, undo and mode switching\n";
    QTest::keyClick(&v, Qt::Key_M);
    if (!v.motionMode || v.celestialMode)
        return failed();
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
    const bool advanced = QTest::qWaitFor([&] { return s.motion.frame > 0; }, 5000);
    QTest::keyClick(&v, Qt::Key_Space);
    if (!advanced || v.geom != geometry || shot() == startPose)
        return failed();
    auto *track = playback.findChild<QSlider *>("timeline");
    auto *bones = playback.findChild<QCheckBox *>("bones");
    if (!track || !bones)
        return failed();
    track->setValue(0);
    if (s.motion.frame || !same(shot(), startPose))
        return failed();
    auto *style = playback.findChild<QComboBox *>("stylePreset");
    auto *silhouette = playback.findChild<QSpinBox *>("silhouette");
    if (!style || !silhouette)
        return failed();
    style->setCurrentIndex(style->findData(30));
    style->activated(style->currentIndex());
    if (s.motion.anime != 30 || !silhouette->isEnabled())
        return failed();
    style->setCurrentIndex(style->findData(0));
    style->activated(style->currentIndex());
    if (s.motion.anime != 0 || silhouette->isEnabled())
        return failed();
    auto *addLayer = playback.findChild<QPushButton *>("addLayer");
    auto *layerWeight = playback.findChild<QSpinBox *>("layer_amount");
    auto *clearLayer = playback.findChild<QPushButton *>("clearLayer");
    if (!addLayer || !clearLayer || !layerWeight)
        return failed();
    // Built-in movement clips are not offered by the panels.
    for (auto name : {"layerClip"}) {
        auto *box = playback.findChild<QComboBox *>(name);
        if (!box || box->count() != 1 || box->itemData(0) != "rest")
            return failed();
    }
    // Saved clips: the cards switch between them and removing a name keeps the clip on screen.
    auto *library = playback.findChild<QListWidget *>("savedClips");
    auto *forget = playback.findChild<QPushButton *>("forgetClip");
    auto *store = playback.findChild<QPushButton *>("storeClip");
    if (!library || !forget || !store || library->count() != 1 || forget->isEnabled() || !store->isEnabled())
        return failed();
    const auto saved = motionData(s.motion);
    execute(s, {{"command", "motion.store"}, {"name", "First"}});
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    playback.sync();
    auto card = [&](int i) { return library->item(i)->data(Qt::UserRole).toString(); };
    if (library->count() != 2 || !card(0).isEmpty() || card(1) != "First" || forget->isEnabled())
        return failed();
    library->itemClicked(library->item(1));
    QApplication::processEvents();
    if (s.clipName != "First" || motionData(s.motion) != saved || library->count() != 1 || !forget->isEnabled())
        return failed();
    auto *search = playback.findChild<QLineEdit *>("clipSearch");
    auto *category = playback.findChild<QComboBox *>("clipCategory");
    if (!search || !category)
        return failed();
    search->setText("FÍRST");
    if (library->count() != 1 || card(0) != "First")
        return failed();
    category->setCurrentText("Tela");
    if (library->count() || forget->isEnabled() || s.clipName != "First")
        return failed();
    category->setCurrentIndex(0);
    search->clear();
    {
        // Pictures arrive in the background, follow the clip and are kept while nothing changes.
        ClipPictures pictures;
        int drawn = 0;
        pictures.ready = [&](const QString &name) { drawn += name == "First"; };
        pictures.request(s);
        if (!QTest::qWaitFor([&] { return drawn == 1; }, 20000) || pictures.frames("First").size() != ClipPictures::count)
            return failed();
        auto other = s;
        other.motion.frame = 7;
        pictures.request(other);
        QTest::qWait(500);
        if (drawn != 1)
            return failed();
        other.motion.keys[ArmL][3] = V(0, 0, 40);
        pictures.request(other);
        if (!QTest::qWaitFor([&] { return drawn == 2; }, 20000))
            return failed();
        // Work without a name is not lost when another card is chosen.
        const auto kept = s;
        execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
        execute(s, {{"command", "motion.key"}, {"bone", "Head"}, {"frame", 4}, {"rotation", A{0, 9, 0}}});
        playback.sync();
        bool asked = false;
        QTimer::singleShot(0, &playback, [&] {
            QTimer::singleShot(0, &playback, [&] {
                if (auto *box = playback.findChild<QDialog *>("keepClip")) {
                    asked = true;
                    box->reject();
                }
            });
        });
        library->itemClicked(library->item(1));
        if (!QTest::qWaitFor([&] { return asked; }, 3000) || !s.clipName.isEmpty() || s.motion.keys.empty())
            return failed();
        s = kept;
        playback.sync();
    }
    forget->click();
    if (!s.clips.empty() || !s.clipName.isEmpty() || motionData(s.motion) != saved)
        return failed();
    addLayer->click();
    layerWeight->setValue(35);
    if (!s.motion.layer.source || s.motion.layer.amount != 35)
        return failed();
    clearLayer->click();
    if (s.motion.layer.source)
        return failed();
    auto *curveButton = playback.findChild<QPushButton *>("showCurves");
    auto *graph = playback.findChild<QWidget *>("curveEditor");
    auto *tangent = playback.findChild<QComboBox *>("tangentMode");
    auto *slope = playback.findChild<QDoubleSpinBox *>("tangentOut");
    if (!curveButton || !graph || !tangent || !slope)
        return failed();
    curveButton->click();
    graph->resize(950,240);
    QTest::mouseDClick(graph, Qt::LeftButton, {}, QPoint(500,130));
    const int curveFrame = s.motion.frame;
    const int curveJoint = v.selectedBone;
    if (!track->isHidden() || !s.motion.keys.value(curveJoint).contains(curveFrame))
        return failed();
    tangent->setCurrentIndex(tangent->findData("manual"));
    tangent->activated(tangent->currentIndex());
    slope->setValue(4.5);
    if (s.motion.tangents.value(curveJoint).value(curveFrame)[0].out != 4.5f)
        return failed();
    curveButton->click();
    execute(s, {{"command","motion.remove"},{"bone",boneNames[curveJoint]},{"frame",curveFrame}});
    playback.sync();
    track->setValue(0);
    if (!s.motion.tangents.empty() || !s.motion.keys.empty())
        return failed();
    auto *dual = playback.findChild<QSpinBox *>("dualQuaternion");
    if (!dual || dual->value())
        return failed();
    dual->setValue(100);
    if (s.motion.dualQuaternion != 100 || grab() == startPose)
        return failed();
    dual->setValue(0);
    if (!same(grab(), startPose))
        return failed();
    geometry = v.geom;
    auto *volume = playback.findChild<QCheckBox *>("preserveVolume");
    auto *strain = playback.findChild<QCheckBox *>("strainMap");
    if (!volume || !volume->isChecked() || !strain || strain->isChecked())
        return failed();
    // Accessible toggle actions change the checked state without emitting clicked().
    strain->toggle();
    if (!v.showStrain || shot() == startPose || v.geom != geometry)
        return failed();
    const auto strainRevision = v.revision;
    track->setValue(1);
    if (v.revision == strainRevision || v.geom != geometry)
        return failed();
    track->setValue(0);
    strain->click();
    if (v.showStrain || !same(shot(), startPose))
        return failed();
    volume->click();
    if (s.motion.preserveVolume || grab() == startPose)
        return failed();
    volume->click();
    if (!s.motion.preserveVolume || !same(grab(), startPose))
        return failed();
    geometry = v.geom;
    auto *twist = playback.findChild<QSlider *>("rotationY");
    auto *cancel = playback.findChild<QPushButton *>("cancelPosePreview");
    if (!twist || !cancel || cancel->isEnabled())
        return failed();
    const auto unchanged = motionData(s.motion);
    twist->setValue(40);
    if (!v.posePreview || shot() == startPose || motionData(s.motion) != unchanged || v.geom != geometry)
        return failed();
    cancel->click();
    if (v.posePreview || !same(shot(), startPose) || twist->value() != 0)
        return failed();
    auto *speed = playback.findChild<QComboBox *>("playSpeed");
    auto *loop = playback.findChild<QCheckBox *>("playLoop");
    if (!speed || !loop || !loop->isChecked() || v.motionFraction != 0)
        return failed();
    speed->setCurrentIndex(speed->findData(2.));
    loop->click();
    track->setValue(track->maximum() - 1);
    playback.play(true);
    if (!QTest::qWaitFor([&] { return s.motion.frame == track->maximum() && !v.motionFraction; }, 5000) || v.geom != geometry)
        return failed();
    loop->click();
    track->setValue(0);
    bones->click();
    if (!v.showBones || shot() == startPose)
        return failed();
    auto *anatomical = playback.findChild<QCheckBox *>("anatomicalRig");
    if (!anatomical)
        return failed();
    const auto lines = shot();
    anatomical->click();
    const auto solidRig = grab();
    if (!v.inspectRig() || solidRig == lines)
        return failed();
    v.skinOpacity = 0;
    if (grab() == solidRig)
        return failed();
    v.skinOpacity = 32;
    v.weightMap = true;
    if (grab() == solidRig)
        return failed();
    v.weightMap = false;
    auto *sections = playback.findChild<QCheckBox *>("footSections");
    auto *slice = playback.findChild<QComboBox *>("footSectionPivot");
    auto *adaptive = playback.findChild<QCheckBox *>("adaptiveFeet");
    if (!sections || !slice || slice->count() != 17 || !adaptive || adaptive->isChecked())
        return failed();
    sections->toggle();
    const auto withSection = grab();
    if (!v.footSections || withSection == solidRig)
        return failed();
    slice->setCurrentIndex(0);
    if (v.footSectionIndex != 0 || grab() == withSection)
        return failed();
    sections->toggle();
    slice->setCurrentIndex(16);
    if (v.footSections || !same(grab(), solidRig))
        return failed();
    anatomical->click();
    auto rig = skeleton(s);
    auto pose = sampleClip(rig, s.motion).first();
    auto pane = v.panes().first();
    auto hand = pane.vp.map(pose.skin[HandR].map(rig[HandR]));
    QTest::mouseClick(&v, Qt::LeftButton, {},
                      pane.rect.center() + QPoint(qRound(hand.x() * pane.rect.width() / 2),
                                                  qRound(-hand.y() * pane.rect.height() / 2)));
    if (v.selectedBone != HandR)
        return failed();
    // Drag IK handles without touching FK, cancel a preview, then turn an FK ring.
    const auto preRig = s.motion;
    const auto posHand = pane.rect.center() + QPoint(qRound(hand.x() * pane.rect.width() / 2),
                                                     qRound(-hand.y() * pane.rect.height() / 2));
    auto *rigTabs = playback.findChild<QTabWidget *>("motionTabs");
    auto *rings = playback.findChild<QCheckBox *>("fkRings");
    auto *blend = playback.findChild<QSpinBox *>("ikWeight");
    if (!rigTabs || !rings || !blend)
        return failed();
    rigTabs->setCurrentIndex(1);
    if (!v.ikMode || effectors[v.effector] != HandR || !v.showBones)
        return failed();
    const auto ikOverlay = shot();
    auto goal = posHand + QPoint(7, -13);
    QTest::mousePress(&v, Qt::LeftButton, {}, posHand);
    QTest::mouseMove(&v, goal);
    if (!v.posePreview || !s.motion.ik.empty() || shot() == ikOverlay)
        return failed();
    QTest::keyClick(&v, Qt::Key_Escape);
    QTest::mouseRelease(&v, Qt::LeftButton, {}, goal);
    if (v.posePreview || v.rigDrag || !s.motion.ik.empty())
        return failed();
    QTest::mousePress(&v, Qt::LeftButton, {}, posHand);
    QTest::mouseRelease(&v, Qt::LeftButton, {}, goal);
    if (v.rigDrag || s.motion.ik.value(HandR).size() != 3 || s.motion.keys != preRig.keys)
        return failed();
    auto keyed = s.motion.ik[HandR][0];
    auto projected = pane.vp.map(keyed.target);
    if (std::abs((projected.x() - hand.x()) * pane.rect.width() / 2 - 7) > 1 ||
        std::abs((projected.y() - hand.y()) * pane.rect.height() / 2 - 13) > 1)
        return failed();
    blend->setValue(35);
    playback.findChild<QPushButton *>("keyIK")->click();
    if (s.motion.ik[HandR][0].weight != .35f)
        return failed();
    playback.findChild<QPushButton *>("removeIK")->click();
    if (s.motion.ik[HandR].contains(0))
        return failed();
    s.motion = preRig;
    rigTabs->setCurrentIndex(0);
    rings->click();
    QTest::mousePress(&v, Qt::LeftButton, {}, posHand + QPoint(32, 0));
    QTest::mouseRelease(&v, Qt::LeftButton, {}, posHand + QPoint(0, -32));
    if (std::abs(s.motion.keys[HandR][0].x() - 90) > 3 || !s.motion.ik.empty())
        return failed();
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
            return failed();
        bones->click();
    }
    s.cam = fullCamera;
    v.refresh();
    auto *gesture = playback.findChild<QPushButton *>("keyGesture");
    if (!gesture || !gesture->isEnabled())
        return failed();
    gesture->click();
    if (!s.motion.keys.contains(fingerJoint(5)) || s.motion.keys.contains(fingerJoint(0)))
        return failed();
    auto *footKey = playback.findChild<QPushButton *>("keyFootGesture");
    if (!footKey || !footKey->isEnabled())
        return failed();
    footKey->click();
    if (!s.motion.keys.contains(toeJoint(9, 2)) || s.motion.keys.contains(toeJoint(0)) ||
        !s.motion.keys.contains(fingerJoint(5)))
        return failed();
    auto *footGesture = playback.findChild<QComboBox *>("footGesture");
    if (!footGesture || footGesture->findData("heelOut") < 0)
        return failed();
    footGesture->setCurrentIndex(footGesture->findData("heelOut"));
    footKey->click();
    if (!s.motion.keys.contains(HeelR) || s.motion.keys.contains(HeelL) ||
        !s.motion.keys.contains(toeJoint(9, 2)))
        return failed();
    auto *copyKey = playback.findChild<QPushButton *>("copyKey");
    auto *nextKey = playback.findChild<QPushButton *>("nextKey");
    auto *target = playback.findChild<QSpinBox *>("targetFrame");
    auto *allKeys = playback.findChild<QCheckBox *>("allKeys");
    if (!copyKey || !nextKey || !target || !allKeys || !copyKey->isEnabled())
        return failed();
    target->setValue(25);
    copyKey->click();
    if (s.motion.frame != 25 || !s.motion.keys[HeelR].contains(25) || copyKey->isEnabled())
        return failed();
    nextKey->click();
    if (s.motion.frame != 0)
        return failed();
    allKeys->click();
    if (copyKey->isEnabled() || nextKey->isEnabled())
        return failed();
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
        return failed();
    drag(32, 42, Qt::ControlModifier);
    if (s.motion.frame != 42 || !s.motion.keys[HeelR].contains(32) || !s.motion.keys[HeelR].contains(42))
        return failed();
    {
        // Closer, the same place is another frame. The whole clip comes back with one click.
        auto press = [&](int x) { QTest::mouseClick(track, Qt::LeftButton, {}, QPoint(x, 5)); };
        press(120 + 350);
        const int middle = s.motion.frame;
        playback.findChild<QPushButton *>("zoomIn")->click();
        press(120 + 700);
        const int close = s.motion.frame;
        playback.findChild<QPushButton *>("zoomFit")->click();
        press(120 + 700);
        if (middle != 35 || close <= middle || close >= 70 || s.motion.frame != 70)
            return failed();
        playback.findChild<QPushButton *>("firstFrame")->click();
        if (s.motion.frame)
            return failed();
        playback.findChild<QPushButton *>("lastFrame")->click();
        if (s.motion.frame != track->maximum())
            return failed();
        track->setValue(42);
    }
    {
        const auto previousMotion = s.motion;
        execute(s, {{"command", "motion.create"}, {"clip", "run"}});
        playback.sync();
        auto *review = playback.findChild<QPushButton *>("reviewMotion");
        auto *hip = playback.findChild<QSpinBox *>("hipShape");
        auto *toe = playback.findChild<QSpinBox *>("toeShape");
        if (!review || !hip || !toe || toe->value() != 0)
            return failed();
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
                return failed();
        }
        if (!s.motion.footLock || hip->value() != 100 || motionData(s.motion)["keys"] != initial["keys"])
            return failed();
        track->setValue(5);
        auto corrected = grab();
        hip->setValue(0);
        if (s.motion.correctives[3] || corrected.isNull() || corrected == grab())
            return failed();
        track->setValue(6);
        if (toe->value() != 100 || s.motion.correctives[4] != 100)
            return failed();
        toe->setValue(0);
        if (s.motion.correctives[4] || motionData(s.motion)["keys"] != initial["keys"] || grab().isNull())
            return failed();
        s.motion = previousMotion;
        playback.sync();
        v.refresh();
        std::cout << "OK Motion review, cancel, sorted seek, preview, apply and hip skinning\n";
    }
    QTest::keyClick(&v, Qt::Key_Escape);
    if (v.motionMode || s.meshes.at(0).points != originalBody)
        return failed();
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
                return failed();
            if (mode == "face" && !v.hideHair)
                return failed();
        }
        if (v.display().meshes.size() != 1 || v.display().active().name != "Body" ||
            !v.display().anatomy.identity.isEmpty() || !v.display().anatomy.hair.locks.isEmpty())
            return failed();
        v.measurements = false;
        auto isolated = grab();
        if (isolated.isNull())
            return failed();
        auto camera = s.cam;
        auto frames = v.turntable();
        if (frames.size() != 8 || frames[0].pixelColor(5, 5).alpha() != 255 || frames[0] == frames[2] ||
            s.cam.yaw != camera.yaw || s.cam.side != camera.side || s.cam.pitch != camera.pitch)
            return failed();
        v.reliefMap = true;
        auto heat = grab();
        v.reliefMap = false;
        if (heat.isNull() || heat == isolated)
            return failed();
        panel.sync();
        auto *test = panel.findChild<QComboBox *>("armTest");
        if (!test || test->count() != armTests.size())
            return failed();
        auto visibleBody = [](const QImage &frame) {
            return frame.copy(0, 50, frame.width(), frame.height() - 50);
        };
        QImage previous;
        for (int i = 1; i < test->count(); ++i) {
            test->setCurrentIndex(i);
            auto current = visibleBody(grab());
            if (current.isNull() || current == previous || v.armTest != i)
                return failed();
            previous = current;
        }
        auto *legs = panel.findChild<QComboBox *>("legTest");
        if (!legs || legs->count() != legTests.size())
            return failed();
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
                return failed();
            previous = current;
        }
        s.cam = camera;
        legs->setCurrentIndex(0);
        if (visibleBody(grab()) != visibleBody(isolated) ||
            motionData(s.motion) != motionData(prior.motion) || changes.cursor != historySize)
            return failed();
        auto originalCamera = s.cam;
        execute(s, {{"command", "celestial.frame"}, {"region", "handLeft"}});
        v.followLimb("handLeft");
        auto target = s.cam.target;
        test->setCurrentIndex(3);
        if (s.cam.target.distanceToPoint(target) < .12f || v.trackedBone != HandL)
            return failed();
        test->setCurrentIndex(0);
        if (s.cam.target.distanceToPoint(target) > .0001f)
            return failed();
        s.cam = originalCamera;
        v.refresh();
        if (v.trackedBone != -1)
            return failed();
        auto *region = panel.findChild<QComboBox *>("bodyRegion");
        if (!region)
            return failed();
        auto *neck = panel.findChild<QPushButton *>("frameNeckBase");
        region->setCurrentText("Base del cuello");
        if (!neck || neck->isHidden() || v.sculptRegion != "neckBase")
            return failed();
        region->setCurrentIndex(10);
        if (!neck->isHidden())
            return failed();
        if (v.sculptRegion != "feet")
            return failed();
        region->setCurrentIndex(0);
        legs->setCurrentIndex(1);
        test->setCurrentIndex(4);
        if (v.legTest || legs->currentIndex())
            return failed();
        legs->setCurrentIndex(5);
        v.setSculpt(true);
        if (v.armTest || v.legTest)
            return failed();
        v.brush = Brush::Inflate;
        v.radius = 24;
        v.intensity = 12;
        auto pane = v.panes().first();
        auto n = pane.vp.map(V(0, s.anatomy.params["height"].toDouble() * .0065, 0));
        auto chest =
            pane.rect.center() + QPoint(n.x() * pane.rect.width() / 2, -n.y() * pane.rect.height() / 2);
        QTest::mousePress(&v, Qt::LeftButton, {}, chest);
        if (!v.stroke || !v.bodyMode || !currentMaster(s))
            return failed();
        QTest::keyClick(&v, Qt::Key_Escape);
        QTest::mouseRelease(&v, Qt::LeftButton, {}, chest);
        if (s.anatomy.rest != prior.anatomy.rest || changes.cursor != historySize)
            return failed();
        QTest::mouseClick(&v, Qt::LeftButton, {}, chest);
        if (!currentMaster(s) || s.anatomy.rest.first() == prior.anatomy.rest.first() ||
            changes.cursor != historySize + 1)
            return failed();
        changes.step(s, -1);
        QTest::keyClick(&v, Qt::Key_B);
        if (!v.anatomyMode || !v.bodyMode || s.anatomy.rest != prior.anatomy.rest)
            return failed();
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
                return failed();
            TorsoPanel torso(v, [](J) { return false; });
            std::unique_ptr<QWidget> guide(torso.reference);
            torso.project(folder.filePath("test.dgen"));
            v.setWorkspace("torso");
            torso.sync();
            if (v.workspace() != "torso" || v.sculptRegion != "torso" || v.armTest != 3 ||
                v.panes().first().side != "front" || v.torso.refs[0].image == v.torso.refs[1].image)
                return failed();
            auto front = grab();
            v.torso.overlay = true;
            if (front.isNull() || grab() == front)
                return failed();
            auto result = torso.compare(true);
            if (result.images.size() != 2 || result.report["pose"] != "horizontal" ||
                result.report["views"].toObject()["front"].toObject()["iou"].toDouble() <= 0)
                return failed();
            v.torso.refs[0].x += .16;
            auto moved = torso.compare(false);
            if (moved.images["front"] == result.images["front"] ||
                moved.images["back"] != result.images["back"])
                return failed();
            v.torso.quad = true;
            if (v.panes().size() != 4 || v.panes()[1].side != "back" ||
                v.panes()[3].side != "sideRight" || v.panes()[2].subset.isEmpty() ||
                !v.panes()[0].subset.isEmpty())
                return failed();
            QImage sides(320, 240, QImage::Format_ARGB32);
            sides.fill(Qt::black);
            for (int y = 12; y < 228; ++y)
                for (int x = 0; x < 320; ++x)
                    if (std::abs(x % 160 - 80) < (y < 80 ? 28 : y < 100 ? 17 : 33))
                        sides.setPixelColor(x, y, x < 160 ? QColor("#f7cead") : QColor("#ffba97"));
            if (!sides.save(folder.filePath("referencia/Anatomia del torso de perfil.png")))
                return failed();
            torso.project(folder.filePath("test.dgen"));
            v.focusLimb(2);
            torso.sync();
            auto profiles = torso.compare(true);
            if (profiles.images.size() != 4 || profiles.images["side"].isNull() ||
                profiles.images["sideRight"] == profiles.images["side"] ||
                profiles.images["front"] != result.images["front"])
                return failed();
            auto side = grab();
            v.torso.overlay = true;
            if (side.isNull() || grab() == side)
                return failed();
            v.torso.refs[2].x += .1;
            auto movedProfile = torso.compare(false);
            if (movedProfile.images["side"] == profiles.images["side"] ||
                movedProfile.images["sideRight"] != profiles.images["sideRight"])
                return failed();
            v.focusLimb(4);
            if (v.panes().first().side != "oblique" || grab().isNull())
                return failed();
            v.focusLimb(1);
            auto *zone = torso.findChild<QComboBox *>("torsoZone");
            auto *pose = torso.findChild<QComboBox *>("torsoPose");
            if (!zone || !pose)
                return failed();
            zone->setCurrentIndex(torsoZones.indexOf("neckBase"));
            auto *heat = torso.findChild<QCheckBox *>("curvatureMap");
            auto *inspect = torso.findChild<QPushButton *>("volumeInspector");
            if (!heat || !inspect)
                return failed();
            auto neutral = grab();
            heat->click();
            if (!v.curvatureMap || grab() == neutral)
                return failed();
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
                return failed();
            pose->setCurrentIndex(4);
            if (v.sculptRegion != "neckBase" || v.armTest != 4)
                return failed();
            v.setSculpt(true);
            if (v.armTest || v.workspace() != "torso" || !v.sculptMode || v.sculptRegion != "neckBase")
                return failed();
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
                return failed();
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
                    return failed();
                auto drawn = grab();
                execute(s, {{"command", "celestial.set"}, {"values", J{{"lineOpacity", 0}}}});
                if (drawn.isNull() || drawn == grab())
                    return failed();
                execute(s, {{"command", "celestial.set"},
                            {"values", J{{"lineOpacity", 90}, {"lineMode", "anime"}}}});
                const auto clean = grab();
                execute(s, {{"command", "celestial.set"}, {"values", J{{"jawShadow", 90}}}});
                const auto shaded = grab();
                execute(s, {{"command", "celestial.set"}, {"values", J{{"jawShadow", 0}}}});
                if (shaded.isNull() || shaded == clean || !same(grab(), clean))
                    return failed();
                auto pt = v.panes().first().rect.center();
                auto pencil = Qt::ControlModifier | Qt::ShiftModifier;
                auto dest = pt + QPoint(19, 3);
                QTest::mousePress(&v, Qt::LeftButton, pencil, pt);
                QTest::mouseRelease(&v, Qt::LeftButton, pencil, dest);
                if (s.celestial["lineStrokes"].toArray().empty() || v.body.active().points != original ||
                    clean == grab())
                    return failed();
                auto strokes = s.celestial;
                QTest::mousePress(&v, Qt::LeftButton, pencil, pt);
                QTest::keyClick(&v, Qt::Key_Escape);
                QTest::mouseRelease(&v, Qt::LeftButton, pencil, dest);
                if (s.celestial != strokes)
                    return failed();
                changes.step(s, -1);
                if (!s.celestial["lineStrokes"].toArray().empty() || !same(grab(), clean))
                    return failed();
                changes = history;
                s.celestial = saved;
                v.refresh();
                std::cout << "OK Anatomical lines, Vulkan coverage, brush cancel and undo\n";
            }
            auto heads = head.compare(true);
            if (heads.images.size() != 4 || heads.report["pose"] != "normal" ||
                heads.images["front"] == result.images["front"])
                return failed();
            auto regional = heads.report["views"].toObject();
            if (!regional["front"].toObject().contains("jawIoU") ||
                regional["front"].toObject().contains("chinIoU") ||
                regional["back"].toObject().contains("jawIoU") ||
                !regional["sideRight"].toObject().contains("chinIoU") ||
                regional["side"].toObject()["jawRect"].toArray().size() != 4)
                return failed();
            auto *ears = headGuide->findChild<QCheckBox *>("headNeckEars");
            if (!ears || !ears->isChecked() || !v.headEars() || heads.report["ears"] != true)
                return failed();
            auto withEars = grab();
            ears->click();
            auto bare = head.compare(false);
            if (v.headEars() || bare.report["ears"] != false || withEars == grab() ||
                heads.images["front"] == bare.images["front"] || v.body.meshes.size() != 1)
                return failed();
            ears->click();
            if (head.compare(false).images["front"] != heads.images["front"])
                return failed();
            v.headNeck.quad = true;
            if (v.panes().size() != 4 || !v.panes()[2].subset.isEmpty() || grab().isNull())
                return failed();
            v.focusLimb(2);
            auto skull = grab();
            v.headNeck.overlay = true;
            if (skull == grab() || v.panes()[0].side != "side")
                return failed();
            // The jaw sheet is a visual guide with a separate registration, not a full skull mask.
            QImage triptych(450, 125, QImage::Format_ARGB32);
            triptych.fill(Qt::black);
            for (int k = 0; k < 3; ++k)
                for (int y = 10; y < 110; ++y)
                    for (int x = 15; x < 130 - 10 * k; ++x)
                        triptych.setPixelColor(k * 150 + x, y, QColor(220, 140 + k * 20, 120));
            auto jawFile = folder.filePath("referencia/mandibula.png");
            if (!triptych.save(jawFile))
                return failed();
            head.project(folder.filePath("test.dgen"));
            head.sync();
            auto *jawTab = headGuide->findChild<QPushButton *>("jawReference");
            auto *toggle = headGuide->findChild<QCheckBox *>("plateOverlay");
            if (!jawTab || !toggle || !jawTab->isChecked() || !v.jawReference || v.headNeck.angle != 2 ||
                v.jawOverlay || v.jawRefs[2].image.width() != 105 || !v.jawRefs[1].image.isNull() ||
                v.headNeck.refs[0].image != crop)
                return failed();
            for (int k = 0; k < 3; ++k) {
                auto *button = headGuide->findChild<QPushButton *>("jawView" + QString::number(k));
                if (!button)
                    return failed();
                button->click();
                if (v.headNeck.angle != jawAngles[k] || !toggle->isEnabled() ||
                    v.jawRefs[jawAngles[k]].image.width() != 115 - k * 10)
                    return failed();
            }
            auto lowAngle = grab();
            toggle->click();
            if (!v.jawOverlay || v.headNeck.overlay ||
                !v.panes().first().label.contains("Contrapicado") || lowAngle.isNull() ||
                grab() == lowAngle)
                return failed();
            v.jawRefs[4].scale = 1.35;
            if (head.compare(true).images["front"] != heads.images["front"] || v.jawReference ||
                toggle->isEnabled())
                return failed();
            jawTab->click();
            if (!v.jawReference || !toggle->isChecked() || v.jawRefs[4].scale != 1.35f)
                return failed();
            if (!QFile::remove(jawFile))
                return failed();
            head.project(folder.filePath("test.dgen"));
            head.sync();
            if (v.jawReference || !v.jawRefs[4].image.isNull() || v.jawOverlay)
                return failed();
            v.focusLimb(2);
            v.headNeck.overlay = true;
            auto *part = head.findChild<QComboBox *>("headNeckZone");
            if (!part)
                return failed();
            auto *jaw = head.findChild<QPushButton *>("defineJaw");
            if (!jaw)
                return failed();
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
                return failed();
            auto *chin = head.findChild<QPushButton *>("refineChin");
            if (!chin)
                return failed();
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
                return failed();
            auto *planes = head.findChild<QPushButton *>("facialPlanes");
            if (!planes)
                return failed();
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
                return failed();
            auto *layers = head.findChild<QComboBox *>("jawLayers");
            auto *structure = head.findChild<QPushButton *>("volumeInspector");
            if (!layers || !structure || layers->count() != 7)
                return failed();
            layers->setCurrentIndex(1);
            if (v.jawMap != 1 || v.curvatureMap || v.reliefMap)
                return failed();
            const auto composite = grab();
            layers->setCurrentIndex(2);
            if (composite.isNull() || composite == grab())
                return failed();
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
                return failed();
            auto *separate = head.findChild<QPushButton *>("separateJaw");
            if (!separate)
                return failed();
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
                return failed();
            v.setSculpt(true);
            if (!v.sculptMode || v.headEars() || v.workspace() != "headNeck" || v.sculptRegion != "jaw")
                return failed();
            v.setSculpt(false);
            v.setWorkspace("torso");
            if (v.headNeck.active || v.sculptRegion != "torso" || v.armTest != 3 ||
                torso.compare(false).images["side"] != movedProfile.images["side"])
                return failed();
            std::cout << "OK Head and neck crops, four views, overlay and independent sculpt mask\n";
            v.setWorkspace("body");
            if (v.torso.active || v.sculptRegion != "all" || v.armTest ||
                s.cam.target != savedCamera.target || s.anatomy.rest != prior.anatomy.rest ||
                changes.cursor != historySize)
                return failed();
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
            return failed();
        auto *compareHand = reference->findChild<QPushButton *>("compareHand");
        if (!compareHand || compareHand->isEnabled())
            return failed();
        auto *volume = reference->findChild<QPushButton *>("volumeHand");
        auto *cut = reference->findChild<QSlider *>("handSlice");
        auto *baseline = reference->findChild<QComboBox *>("handBaseline");
        if (!volume || !cut || !baseline)
            return failed();
        volume->click();
        if (!v.hand.volume || v.panes().first().side != "palmTips" || v.hand.slice.lines.empty())
            return failed();
        auto volumeFrame = grab();
        auto originalWidth = v.hand.slice.bounds.width();
        cut->setValue(72);
        if (v.hand.percent != 72 || qFuzzyCompare(v.hand.slice.bounds.width(), originalWidth) ||
            volumeFrame == grab())
            return failed();
        baseline->setCurrentIndex(1);
        v.focusLimb(2);
        if (v.panes().first().side != "fingertips" || volumeFrame == grab())
            return failed();
        v.hand.quad = true;
        if (v.panes().size() != 4 || v.panes()[1].side != "palmLittle")
            return failed();
        v.setLimbVolume(false, 0);
        hands.sync();
        if (!v.hand.geometry.indices.empty() || v.panes().first().side != "dorsal")
            return failed();
        QTemporaryDir temp;
        QImage sheet(320, 180, QImage::Format_ARGB32);
        sheet.fill(Qt::black);
        for (int y = 12; y < 159; ++y)
            for (int x = 0; x < 320; ++x)
                if (x % 80 >= 15 && x % 80 < 65)
                    sheet.setPixelColor(x, y, QColor("#e9b699"));
        if (!QDir(temp.path()).mkdir("referencia") || !sheet.save(temp.filePath("referencia/Manos.png")))
            return failed();
        hands.project(temp.filePath("sample.dgen"));
        hands.sync();
        if (!compareHand->isEnabled())
            return failed();
        compareHand->click();
        auto scored = [&] {
            int count = 0;
            for (auto *b : reference->findChildren<QPushButton *>())
                if (b->text().contains("%"))
                    ++count;
            return count == 4;
        };
        if (!QTest::qWaitFor(scored, 2500))
            return failed();
        auto comparison = hands.compare(false);
        if (comparison.images.size() != 4 || comparison.report["pose"] != "normal")
            return failed();
        volume->click();
        v.hand.reference(3).image = sheet;
        if (v.hand.refs[3].image == sheet || hands.compare(true).images.size() != 4 || v.hand.volume ||
            !compareHand->isChecked())
            return failed();
        v.focusLimb(0);
        auto *handPose = hands.findChild<QComboBox *>("handPose");
        auto *audit = hands.findChild<QPushButton *>("checkHand");
        if (!handPose || !audit)
            return failed();
        auto back = grab();
        v.focusLimb(1);
        if (back == grab())
            return failed();
        if (handPose->count() != handTests.size())
            return failed();
        for (QString name : {"opposition", "pinch"}) {
            handPose->setCurrentIndex(handTests.indexOf(name));
            if (v.armTest != armTests.indexOf(name) || hands.compare(false).report["pose"] != name)
                return failed();
        }
        handPose->setCurrentIndex(2);
        if (v.armTest != armTests.indexOf("grip"))
            return failed();
        if (hands.compare(true).report["pose"] != "grip")
            return failed();
        audit->click();
        v.hand.quad = true;
        if (v.panes().size() != 4 || v.panes()[3].side != "little")
            return failed();
        v.focusLimb(0);
        v.setSculpt(true);
        if (v.armTest || v.workspace() != "hands" || v.sculptRegion != "hands")
            return failed();
        auto middle = v.panes().first().rect.center();
        QTest::mousePress(&v, Qt::LeftButton, {}, middle);
        if (!v.stroke)
            return failed();
        QTest::keyClick(&v, Qt::Key_Escape);
        QTest::mouseRelease(&v, Qt::LeftButton, {}, middle);
        v.setSculpt(false);
        v.setWorkspace("body");
        if (v.hand.active || v.sculptRegion != "all" || s.cam.target != savedCamera.target ||
            s.cam.span != savedCamera.span || s.anatomy.rest != prior.anatomy.rest ||
            changes.cursor != historySize)
            return failed();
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
            return failed();
        if (!sheet.save(temp.filePath("referencia/Pies.png")))
            return failed();
        feet.project(temp.filePath("sample.dgen"));
        feet.sync();
        auto footComparison = feet.compare(true);
        if (!scoreFoot->isEnabled() || footComparison.images.size() != 4 ||
            footComparison.report["side"] != "left")
            return failed();
        QImage five(300, 200, QImage::Format_ARGB32);
        five.fill(Qt::black);
        for (int y = 10; y < 190; ++y)
            for (int x = 0; x < 300; ++x)
                if ((y < 92 && x % 100 >= 10 && x % 100 < 90) ||
                    (y > 101 && x % 150 >= 45 && x % 150 < 105))
                    five.setPixelColor(x, y, Qt::white);
        if (!QFile::remove(temp.filePath("referencia/Pies.png")) ||
            !five.save(temp.filePath("referencia/Pies referencia.png")))
            return failed();
        feet.project(temp.filePath("sample.dgen"));
        feet.sync();
        auto fiveResult = feet.compare(true);
        auto medial = fiveResult.report["views"].toObject()["medial"].toObject();
        if (fiveResult.images.size() != 4 || medial["excludedAboveAnkle"].toInt() <= 0 ||
            medial["fullIou"].toDouble() >= medial["iou"].toDouble() ||
            v.foot.photos[true][2].image.isNull() || v.foot.photos[false][2].image.isNull())
            return failed();
        auto instep = grab();
        v.focusLimb(1);
        if (instep == grab() || v.panes().first().side != "sole")
            return failed();
        footPose->setCurrentIndex(legTests.indexOf("toeCurl"));
        if (footPose->count() != legTests.size() || feet.compare(false).report["pose"] != "toeCurl" ||
            grab() == instep)
            return failed();
        footPose->setCurrentIndex(6);
        if (v.legTest != 6 || feet.compare(false).report["pose"] != "ankleFlex")
            return failed();
        volumeFoot->click();
        footCut->setValue(67);
        if (!v.foot.volume || v.foot.slice.lines.empty() || v.foot.percent != 67 ||
            v.panes().first().side != "outerOblique")
            return failed();
        v.foot.quad = true;
        if (v.panes().size() != 4 || v.panes().last().side != "heelBack")
            return failed();
        v.setLimbVolume(false, 1);
        footZone->setCurrentIndex(3);
        v.setSculpt(true);
        if (v.legTest || v.sculptRegion != "arch" || v.workspace() != "feet")
            return failed();
        QTest::mousePress(&v, Qt::LeftButton, {}, middle);
        if (!v.stroke)
            return failed();
        QTest::keyClick(&v, Qt::Key_Escape);
        QTest::mouseRelease(&v, Qt::LeftButton, {}, middle);
        v.setSculpt(false);
        v.setWorkspace("hands");
        if (v.foot.active || !v.hand.active || v.sculptRegion != "hands" ||
            v.hand.refs[0].image.isNull())
            return failed();
        v.setWorkspace("body");
        if (v.sculptRegion != "all" || s.cam.target != savedCamera.target ||
            s.anatomy.rest != prior.anatomy.rest || changes.cursor != historySize)
            return failed();
        std::cout << "OK Foot workspace, references, cuts, isolated brush and pose reset\n";
        v.setWorkspace("preview");
        if (v.hideHair || v.bodyMode || v.display().meshes.size() != prior.meshes.size() ||
            isolated == grab())
            return failed();
        // A foot sculpt must survive the switch to the complete character.
        const auto cage = s.meshes.first().points;
        execute(s, {{"command", "anatomy.detail"}, {"level", 2}});
        v.setWorkspace("feet");
        auto sole = v.display().active().points;
        auto low = std::min_element(sole.cbegin(), sole.cend(), [](V a, V b) { return a.y() < b.y(); }) -
                   sole.cbegin();
        auto &layer = s.anatomy.detail[1];
        layer.resize(sole.size());
        const V carved = layer[low];
        layer[low] = carved + V(0, -.001f, 0);
        v.refresh();
        auto foot = v.display().active().points;
        if (sole[low] == foot[low])
            return failed();
        v.setWorkspace("preview");
        const auto &full = v.display();
        // Only a sculpted head leaves the body of the complete character as it was sculpted.
        if (full.meshes.size() != s.meshes.size() || full.meshes.first().points.size() != foot.size() ||
            full.meshes.first().points[low] != foot[low] ||
            (full.meshes.first().points == foot) != s.anatomy.identity["useSculptedHead"].toBool() ||
            full.anatomy.identity != s.anatomy.identity ||
            full.meshes.last().points != s.meshes.last().points || s.meshes.first().points != cage ||
            !currentMaster(s) || grab().isNull())
            return failed();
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
                return failed();
        }
        auto moving = grab();
        int revision = v.geom;
        s.motion.frame = duration(s.motion) / 2;
        v.updatePose();
        if (moving.isNull() || moving == shot() || v.geom != revision)
            return failed();
        s.motion.frame = prior.motion.frame;
        s.anatomy.detail[1][low] = carved;
        v.refresh();
        if (v.display().meshes.at(0).points.at(low) != sole[low])
            return failed();
        v.setWorkspace("preview");
        execute(s, {{"command", "anatomy.detail"}, {"level", 0}});
        v.refresh();
        if (v.display().meshes.first().points != cage || changes.cursor != historySize)
            return failed();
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
        return failed();
    estimate->click();
    if (!s.meshes.empty())
        return failed();
    fit->click();
    multiview.sync();
    if (v.panes().size() != 4 || s.meshes.size() != 1 || s.refs.size() != 3)
        return failed();
    execute(s, {{"command", "celestial.apply"}});
    ComparisonPanel comparison(v, [&](J cmd) { return execute(s, cmd); });
    comparison.resize(580, 850);
    auto *canvas = comparison.findChild<QWidget *>("comparisonCanvas");
    auto *caption = comparison.findChild<QLabel *>("comparisonCaption");
    auto thumb = [&](const QString &key) { return comparison.findChild<QToolButton *>("view_" + key); };
    auto zone = [&](const QString &key) { return comparison.findChild<QPushButton *>("zone_" + key); };
    auto picture = [&] { return canvas->grab().toImage(); };
    if (!canvas || !caption || !thumb("front") || !thumb("back") || comparison.refresh().isEmpty() ||
        !thumb("front")->isChecked() || thumb("front")->icon().isNull() ||
        !thumb("back")->text().contains("%"))
        return failed();
    auto preview = comparison.findChild<QPushButton *>("refinePreview");
    auto iterations = comparison.findChild<QSpinBox *>("refineIterations");
    if (!preview || !iterations || !preview->isEnabled() || !zone("all") || !zone("all")->isChecked())
        return failed();
    for (const auto &key : bandNames)
        if (!zone(key) || !zone(key)->isEnabled() || !zone(key)->text().contains("mm"))
            return failed();
    // A zone fills the picture and the whole figure returns unchanged.
    const auto whole = picture();
    zone("torso")->click();
    if (picture() == whole || !caption->text().contains("Torso"))
        return failed();
    zone("all")->click();
    if (picture() != whole)
        return failed();
    // Zoom and position survive a new comparison. A double click frames again.
    const auto middle = canvas->rect().center();
    QWheelEvent wheel(middle, canvas->mapToGlobal(middle), {}, {0, 480}, Qt::NoButton, Qt::NoModifier,
                      Qt::NoScrollPhase, false);
    QApplication::sendEvent(canvas, &wheel);
    const auto closer = picture();
    QTest::mousePress(canvas, Qt::LeftButton, {}, middle);
    QTest::mouseMove(canvas, middle + QPoint(40, 30));
    QTest::mouseRelease(canvas, Qt::LeftButton, {}, middle + QPoint(40, 30));
    const auto panned = picture();
    comparison.refresh();
    if (closer == whole || panned == closer || picture() != panned)
        return failed();
    QTest::mouseDClick(canvas, Qt::LeftButton, {}, middle);
    if (picture() != whole)
        return failed();
    auto *superpose = comparison.findChild<QToolButton *>("comparisonBlend");
    auto *difference = comparison.findChild<QToolButton *>("comparisonDifference");
    auto *mix = comparison.findChild<QSlider *>("comparisonMix");
    if (!superpose || !difference || !mix || mix->isEnabled())
        return failed();
    superpose->click();
    mix->setValue(0);
    const auto drawn = picture();
    mix->setValue(100);
    if (!mix->isEnabled() || drawn == whole || picture() == drawn)
        return failed();
    difference->click();
    if (picture() != whole)
        return failed();
    // Height bands do not exist seen from above.
    if (!thumb("top") || !thumb("top")->isHidden())
        return failed();
    s.refs["top"].image = headSheet().copy(420, 440, 420, 440);
    auto four = comparison.refresh();
    if (!four["views"].toObject().contains("top") || thumb("top")->isHidden() ||
        thumb("top")->icon().isNull())
        return failed();
    thumb("top")->click();
    if (!caption->text().contains("Arriba") || zone("torso")->isEnabled() || picture() == whole)
        return failed();
    s.refs.remove("top");
    comparison.refresh();
    if (!thumb("top")->isHidden() || !thumb("front")->isChecked() || !zone("torso")->isEnabled() ||
        picture() != whole)
        return failed();
    auto originalRest = s.anatomy.rest;
    iterations->setValue(1);
    preview->click();
    auto *outcome = comparison.findChild<QLabel *>("refineOutcome");
    if (s.anatomy.rest != originalRest || !thumb("front")->text().contains("→") || outcome->text().isEmpty())
        return failed();
    auto regular = s.refs;
    // Drawings of this body with level arms select the T pose by themselves.
    auto *stance = comparison.findChild<QComboBox *>("comparisonPose");
    auto *notice = comparison.findChild<QLabel *>("comparisonNotice");
    if (!stance || !notice || stance->currentData() == "tpose" || !notice->isHidden())
        return failed();
    const auto level = compareSelection(s, {{"tpose", true}});
    QTemporaryDir folder;
    for (int i = 0; i < plateNames.size(); ++i) {
        const auto figure = closeup(level, bodyViews[i]).model;
        QImage drawing(figure.size() + QSize(40, 40), QImage::Format_RGB32);
        drawing.fill(Qt::white);
        for (int y = 0; y < figure.height(); ++y)
            for (int x = 0; x < figure.width(); ++x)
                if (qAlpha(figure.pixel(x, y)))
                    drawing.setPixel(x + 20, y + 20, qRgb(60, 60, 60));
        drawing.save(folder.filePath(bodyViewFiles[i] + ".png"));
    }
    auto matched = [&](const J &report) {
        return report["views"].toObject()["front"].toObject()["iou"].toDouble();
    };
    comparison.loadFolder(folder.path());
    if (stance->currentData() != "tpose" || matched(comparison.refresh()) < 97)
        return failed();
    stance->setCurrentIndex(stance->findData("rest"));
    const auto relaxed = comparison.refresh();
    if (relaxed.contains("tpose") || matched(relaxed) > 90 || notice->isHidden() || notice->text().isEmpty())
        return failed();
    // A folder without the required views explains itself and changes nothing.
    QTemporaryDir unusable;
    const auto kept = s.refs.keys();
    comparison.loadFolder(unusable.path());
    if (s.refs.keys() != kept || notice->isHidden() || !notice->text().contains("01_Frente"))
        return failed();
    comparison.configure(false);
    if (!comparison.refresh()["tpose"].toBool() || !notice->isHidden())
        return failed();
    // The refinement works on the base level of the body and says so.
    execute(s, {{"command", "anatomy.detail"}, {"level", 1}});
    comparison.configure(false, {}, false, true);
    if (!comparison.refresh()["body"].toBool() || preview->isEnabled() || outcome->text().isEmpty())
        return failed();
    execute(s, {{"command", "anatomy.detail"}, {"level", 0}});
    if (!comparison.refresh()["body"].toBool() || !preview->isEnabled())
        return failed();
    auto sheet = headSheet();
    s.refs["head_front"].image = sheet.copy(0, 0, 420, 440);
    s.refs["head_back"].image = sheet.copy(420, 0, 420, 440);
    s.refs["head_side"].image = sheet.copy(0, 440, 420, 440);
    comparison.configure(false, "frame", true);
    if (comparison.refresh()["head"] != true || !zone("head")->isChecked() || picture() == whole)
        return failed();
    comparison.configure(false);
    s.refs = regular;
    auto cleanPlate = grab();
    v.comparePlates = true;
    if (cleanPlate.isNull() || cleanPlate == grab())
        return failed();
    std::cout << "OK Intelligence analyzer, fit, four panes and reference overlay\n";
    if (captureFailed)
        return failed();
    v.hide();
    {
        LiveWindow live(inst, false);
        live.append(s, "genesis_fit");
        QCoreApplication::processEvents();
        auto *track = live.findChild<QSlider *>("step");
        auto *toggle = live.findChild<QPushButton *>("follow");
        if (!live.isVisible() || !track || !toggle || track->value() != 1)
            return failed();
        toggle->click();
        live.append(s, "celestial.apply");
        QTest::qWait(620);
        if (track->value() != 1 || track->maximum() != 2)
            return failed();
        toggle->click();
        if (!QTest::qWaitFor([&] { return track->value() == 2; }, 5000))
            return failed();
        track->setValue(1);
        if (toggle->text() != "Continuar")
            return failed();
        live.hide();
    }
    std::cout << "OK Live preview, pause, resume and seek\n";
    std::cout << "OK Vulkan, picking, Ctrl+Tab, Shift, G, X, confirm, Esc, capture\n";
    return 0;
}
