#pragma once
#include <vulkan/vulkan.h>
#include <QVulkanWindow>
#include <QElapsedTimer>
#include "scene.h"
namespace deylam {
struct Pane {
    QRect rect;
    QMatrix4x4 vp;
    QString label, side;
    V right, up;
    float pixel;
};
class View : public QVulkanWindow {
  public:
    Scene scene, base;
    int revision = 1, geom = 1, frames = 0;
    QString tool;
    int axis = -1;
    QPointF start, last;
    QSet<int> missing;
    std::function<void(QString)> info;
    std::function<void(Scene, QString)> commit;
    std::function<void()> changed;
    QList<Pane> panes() const;
    Pane at(QPointF pos) const;
    QVulkanWindowRenderer *createRenderer() override;
    void refresh(bool mesh = true) {
        revision++;
        geom += mesh;
        requestUpdate();
    }
    void begin(QString op);
    void finish(bool accept);
    void pick(QPointF, bool);
    void keyPressEvent(QKeyEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
};
} // namespace deylam
