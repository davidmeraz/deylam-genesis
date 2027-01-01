#include "panels/topologypanel.h"
#include "modeling/topology.h"
#include "ui/theme.h"
#include <QtWidgets>
namespace deylam {
TopologyPanel::TopologyPanel(View &v, std::function<bool(J)> command) : view(v) {
    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(7);
    auto section = [layout](QString text) {
        auto *label = new QLabel(text);
        label->setProperty("topologyHeading", true);
        layout->addWidget(label);
    };
    auto row = [layout]() {
        auto *r = new QHBoxLayout;
        layout->addLayout(r);
        return r;
    };
    summary = new QLabel;
    summary->setTextFormat(Qt::PlainText);
    layout->addWidget(summary);
    section("Retopología");
    draw = new QPushButton("Trazar cuadriláteros");
    draw->setCheckable(true);
    layout->addWidget(draw);
    connect(draw, &QPushButton::clicked, this, [this](bool b) {
        view.setTopology(true, b);
        view.requestActivate();
    });
    hint = new QLabel;
    hint->setWordWrap(true);
    hint->setObjectName("sub");
    layout->addWidget(hint);
    select = new QPushButton;
    layout->addWidget(select);
    connect(select, &QPushButton::clicked, this, [this] {
        auto &s = view.scene;
        int idx = retopoIndex(s);
        if (idx < 0) {
            const auto name = s.active().source;
            for (int i = 0; i < s.meshes.size(); i++)
                if (s.meshes.at(i).name == name)
                    idx = i;
        }
        if (idx >= 0) {
            s.selection = {idx, {}};
            s.frame(true);
            view.setTopology(true);
        }
    });
    project = new QPushButton("Ajustar al origen");
    layout->addWidget(project);
    connect(project, &QPushButton::clicked, this,
            [command] { command({{"command", "topology.project"}}); });
    auto *pairRow = row();
    auto *pair = new QPushButton("Unir triángulos");
    auto *angle = new QSpinBox;
    angle->setRange(0, 90);
    angle->setValue(25);
    angle->setSuffix("°");
    angle->setToolTip("Ángulo máximo entre normales");
    pairRow->addWidget(pair, 1);
    pairRow->addWidget(angle);
    connect(pair, &QPushButton::clicked, this,
            [command, angle] { command({{"command", "topology.quads"}, {"angle", angle->value()}}); });
    auto *weld = new QPushButton("Soldar vértices coincidentes");
    layout->addWidget(weld);
    connect(weld, &QPushButton::clicked, this, [command] { command({{"command", "topology.weld"}}); });
    section("Subdivisión");
    auto *method = new QComboBox;
    method->addItems({"Catmull–Clark", "Lineal"});
    levels = new QSpinBox;
    levels->setRange(1, 3);
    levels->setPrefix("Nivel ");
    auto *options = row();
    options->addWidget(method, 1);
    options->addWidget(levels);
    forecast = new QLabel;
    forecast->setObjectName("sub");
    layout->addWidget(forecast);
    subdivide = new QPushButton("Aplicar subdivisión");
    layout->addWidget(subdivide);
    connect(levels, &QSpinBox::valueChanged, this, [this] { predict(); });
    connect(subdivide, &QPushButton::clicked, this, [this, command, method] {
        command({{"command", "topology.subdivide"},
                 {"method", method->currentIndex() ? "linear" : "catmull_clark"},
                 {"levels", levels->value()}});
    });
    layout->addStretch();
}
void TopologyPanel::predict() {
    qint64 n = qint64(next) << (2 * (levels->value() - 1));
    subdivide->setEnabled(n > 0 && n <= 400000);
    forecast->setText(n > 400000 ? "Supera el límite de 400 000 caras"
                                 : QString("Resultado previsto    %L1 caras").arg(n));
}
void TopologyPanel::sync() {
    auto &s = view.scene;
    bool active = s.selection.object >= 0 && s.active().visible;
    setEnabled(active);
    draw->setChecked(view.drawing);
    if (!active) {
        summary->setText("Selecciona una pieza visible");
        hint->clear();
        project->hide();
        select->hide();
        next = 0;
        predict();
        return;
    }
    auto report = topologyStats(s.active());
    next = report["nextFaces"].toInt();
    predict();
    auto count = [&](QString k) { return report[k].toInt(); };
    summary->setText(QString("%1    ·    %L2 caras\n%L3 quads    ·    %L4 triángulos    ·    %L5 "
                             "n-gons\n%L6 aristas abiertas    ·    %L7 conflictos")
                         .arg(s.active().name.left(22))
                         .arg(count("faces"))
                         .arg(count("quads"))
                         .arg(count("triangles"))
                         .arg(count("ngons"))
                         .arg(count("boundary"))
                         .arg(count("nonManifold") + count("orientation")));
    bool result = !s.active().source.isEmpty();
    project->setVisible(result);
    draw->setVisible(!result);
    int target = retopoIndex(s);
    select->setVisible(target >= 0 || !s.active().source.isEmpty());
    if (target >= 0)
        select->setText(
            QString("Seleccionar resultado · %1 caras").arg(s.meshes.at(target).faces.size()));
    else
        select->setText("Volver al origen");
    hint->setText(
        result ? "Vista aislada. Ajusta los vértices al origen tras subdividir."
        : view.drawing
            ? "Cuatro clics en orden sobre la pieza. Usa puntos verdes para compartir esquinas."
            : "Traza una malla nueva sobre la pieza activa.");
}
} // namespace deylam
