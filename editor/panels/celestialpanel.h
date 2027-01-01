#pragma once
#include "viewport/view.h"
#include <QWidget>
class QToolButton;
namespace deylam {
inline const QStringList finishLabels{"Tela", "Piel", "Cabello", "Metal", "Gema", "Cuero", "Ojo",
                                      "Dibujo", "Cristal", "Elixir", "Esencia", "Aura", "Cabujón", "Metal pulido", "Orbe", "Halo"};
QToolButton *lineMenu(View &, QWidget *, std::function<bool(J)>);
class CelestialPanel : public QWidget {
    View &view;
    bool objects = false;
    std::function<bool(J)> dispatch;
    Scene before;
    QList<std::function<void(const J &, const J &)>> updates;

  public:
    CelestialPanel(View &, std::function<bool(J)>);
    void setObjectMode(bool on) { objects = on; }
    void sync();
};
} // namespace deylam
