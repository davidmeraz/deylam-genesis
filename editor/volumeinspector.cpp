#include "torsopanel.h"
#include "volume.h"
#include "anatomy.h"
#include <QtWidgets>

namespace deylam {
namespace {
class SectionPlot : public QWidget {
  public:
    QList<QLineF> before, after;
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#191b24"));
        if (before.empty()) {
            p.drawText(rect(), Qt::AlignCenter, "Sin intersección");
            return;
        }
        double left = 1e9, right = -1e9, front = -1e9, back = 1e9;
        for (auto lines : {&before, &after})
            for (auto l : *lines)
                for (auto q : {l.p1(), l.p2()}) {
                    left = std::min(left, q.x());
                    right = std::max(right, q.x());
                    back = std::min(back, q.y());
                    front = std::max(front, q.y());
                }
        p.setRenderHint(QPainter::Antialiasing);
        double scale = std::min((width() - 32) / std::max(.001, right - left),
                                (height() - 64) / std::max(.001, front - back));
        p.save();
        p.translate(width() / 2., height() / 2.);
        p.scale(scale, -scale);
        p.translate(-(left + right) / 2, -(front + back) / 2);
        for (auto lines : {&before, &after}) {
            QPen pen(QColor(lines == &before ? "#efb06d" : "#45dcca"), lines == &before ? 3 : 1.7);
            pen.setCosmetic(true);
            p.setPen(pen);
            p.drawLines(*lines);
        }
        p.restore();
        p.setPen(QColor("#d5d2e5"));
        p.drawText(rect().adjusted(0, 7, 0, 0), Qt::AlignTop | Qt::AlignHCenter, "Frente");
        p.drawText(rect().adjusted(0, 0, 0, -7), Qt::AlignBottom | Qt::AlignHCenter,
                   QString("Escala · 100 px ≈ %1 mm").arg(100000 / scale, 0, 'f', 1));
    }
};
} // namespace

void TorsoPanel::volumeInspector() {
    if (view.body.meshes.empty() || view.stroke)
        return;
    QDialog dialog(this);
    dialog.setWindowTitle("Anatomía volumétrica");
    auto *layout = new QVBoxLayout(&dialog);
    auto *region = new QComboBox;
    region->addItem("Garganta · fusión con el pecho", "neckBase");
    region->addItem("Suavizar · " + zone->currentText(), view.sculptRegion);
    if (view.sculptRegion != "neckBase" && view.sculptRegion != "headNeck" &&
        view.sculptRegion != "torso")
        region->setCurrentIndex(1);
    if (headMode) {
        region->addItem("Mandíbula · definir contorno", "jaw");
        if (view.sculptRegion == "jaw" || view.sculptRegion == "chin")
            region->setCurrentIndex(2);
    }
    auto jawMode = [&] { return region->currentIndex() == 2; };
    layout->addWidget(region);
    auto *form = new QFormLayout;
    layout->addLayout(form);
    auto field = [&](QString label, int max, int initial) {
        auto *box = new QSpinBox;
        box->setRange(1, max);
        box->setValue(initial);
        form->addRow(label, box);
        return box;
    };
    auto *amount = field("Intensidad", 100, 45);
    amount->setSuffix(" %");
    auto *passes = field("Pasadas Taubin", 8, 3);
    QList<QSpinBox *> controls;
    auto jawField = [&](QString name, QString label) {
        auto *box = field(label, 100, 100);
        box->setObjectName(name);
        box->setMinimum(0);
        box->setSuffix(" %");
        controls << box;
    };
    if (headMode) {
        jawField("jawEdge", "Borde mandibular");
        jawField("jawAngle", "Ángulo bajo la oreja");
        jawField("chinTaper", "Afinar mentón");
        jawField("underChin", "Elevar bajo el mentón");
    }
    const Scene original = view.body;
    const auto &a = original.anatomy;
    auto *height = field("Corte en reposo", qRound(a.params["height"].toDouble() * 10) - 1,
                         qRound((bodyLandmark(a, {0, 1520, 0}).y() - a.origin.y()) * 1000));
    height->setSuffix(" mm");
    auto *slider = new QSlider(Qt::Horizontal);
    slider->setRange(1, height->maximum());
    slider->setValue(height->value());
    slider->setTracking(false);
    layout->addWidget(slider);
    auto *plot = new SectionPlot;
    plot->setMinimumSize(370, 245);
    layout->addWidget(plot);
    auto *key =
        new QLabel("<font color='#efb06d'>● Antes</font>　<font color='#45dcca'>● Después</font>");
    key->setAlignment(Qt::AlignCenter);
    layout->addWidget(key);
    auto *status = new QLabel("Simula para comparar el corte y la superficie.");
    status->setWordWrap(true);
    status->setMinimumHeight(66);
    layout->addWidget(status);
    auto *actions = new QHBoxLayout;
    layout->addLayout(actions);
    auto button = [&](QString label) {
        auto *b = new QPushButton(label);
        actions->addWidget(b);
        return b;
    };
    auto *simulate = button("Simular"), *toggle = button("Ver antes"), *apply = button("Aplicar"),
         *cancel = button("Cerrar");
    simulate->setObjectName("simulateVolume");
    toggle->setObjectName("toggleVolume");
    toggle->setEnabled(false);
    apply->setEnabled(false);
    Scene proposal;
    J command;
    auto redraw = [&] {
        auto y = a.origin.y() + height->value() * .001f;
        plot->before = sectionXZ(original.meshes.first(), y);
        plot->after = proposal.meshes.empty() ? QList<QLineF>{} : sectionXZ(proposal.active(), y);
        plot->update();
    };
    auto display = [&](bool preview) {
        view.body = preview ? proposal : original;
        ++view.geom;
        view.refresh(false);
        toggle->setText(preview ? "Ver antes" : "Ver después");
    };
    auto invalidate = [&] {
        if (!proposal.meshes.empty())
            display(false);
        proposal = {};
        toggle->setEnabled(false);
        apply->setEnabled(false);
        status->setText("Simula para comparar el corte y la superficie.");
        redraw();
    };
    connect(height, &QSpinBox::valueChanged, &dialog, [&](int h) {
        slider->setValue(h);
        redraw();
    });
    connect(slider, &QSlider::valueChanged, height, &QSpinBox::setValue);
    auto changeGuide = [&] {
        for (auto *box : controls)
            form->setRowVisible(box, jawMode());
        int level = jawMode() ? 1594 : 1520;
        height->setValue(qRound((bodyLandmark(a, {0, float(level), 0}).y() - a.origin.y()) * 1000));
        invalidate();
    };
    connect(region, &QComboBox::currentIndexChanged, &dialog, changeGuide);
    for (auto *box : controls)
        connect(box, &QSpinBox::valueChanged, &dialog, invalidate);
    changeGuide();
    for (auto *v : {amount, passes})
        connect(v, &QSpinBox::valueChanged, &dialog, invalidate);
    connect(simulate, &QPushButton::clicked, &dialog, [&] {
        invalidate();
        command = {{"command", "anatomy.volume"},         {"region", region->currentData().toString()},
                   {"fuse", region->currentIndex() != 1}, {"strength", amount->value()},
                   {"iterations", passes->value()},       {"preview", true}};
        if (jawMode())
            for (auto *box : controls)
                command[box->objectName()] = box->value();
        try {
            auto result = volumeBody(view.scene, command, &proposal);
            auto before = result["before"].toObject(), after = result["after"].toObject();
            bool ok = result["accepted"].toBool();
            status->setText(
                QString("Irregularidad local · %1 → %2 mm\nGuía %3 ml · Deriva al suavizar %4 ml\n%5")
                    .arg(before["rmsMm"].toDouble(), 0, 'f', 3)
                    .arg(after["rmsMm"].toDouble(), 0, 'f', 3)
                    .arg(result["fusionMl"].toDouble(), 0, 'f', 2)
                    .arg(result["driftMl"].toDouble(), 0, 'f', 4)
                    .arg(ok ? "Simulación lista" : result["reason"].toString()));
            auto poses = after["neckPoses"].toArray();
            if (!poses.empty()) {
                int clean = 0;
                for (auto pose : poses)
                    clean += pose.toObject()["atRisk"] == 0;
                status->setText(
                    status->text() +
                    QString("\nCuello · %1 de %2 poses sin alertas").arg(clean).arg(poses.size()));
            }
            toggle->setEnabled(true);
            apply->setEnabled(ok);
            redraw();
            display(true);
        } catch (const std::exception &e) {
            status->setText(e.what());
        }
    });
    connect(toggle, &QPushButton::clicked, &dialog,
            [&] { display(view.body.active().points != proposal.active().points); });
    connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(apply, &QPushButton::clicked, &dialog, &QDialog::accept);
    redraw();
    bool commit = dialog.exec() == QDialog::Accepted;
    if (!proposal.meshes.empty())
        display(false);
    if (commit && apply->isEnabled()) {
        command["preview"] = false;
        dispatch(command);
    }
}
} // namespace deylam
