#include "view.h"
#include <QApplication>
#include <QTest>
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
    QTest::qWait(200);
    if (!v.isValid() || !v.frames)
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
    std::cout << "OK Vulkan, picking, Tab, Shift, G, X, confirm, Esc, capture\n";
    return 0;
}
