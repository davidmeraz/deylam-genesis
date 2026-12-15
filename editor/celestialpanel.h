#pragma once
#include "view.h"
#include <QWidget>
namespace deylam {
class CelestialPanel : public QWidget {
    View &view;
    std::function<bool(J)> dispatch;
    Scene before;
    QList<std::function<void(const J &, const J &)>> updates;

  public:
    CelestialPanel(View &, std::function<bool(J)>);
    void sync();
};
} // namespace deylam
