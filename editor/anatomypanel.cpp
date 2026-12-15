#include "anatomypanel.h"
#include "anatomy.h"
#include "intelligence.h"
#include "motion.h"
#include <QtWidgets>
namespace deylam {
void AnatomyPanel::captureBase() {
    QDialog dialog(this);
    dialog.setWindowTitle("Vincular cuerpo maestro");
    QFormLayout layout(&dialog);
    auto *help =
        new QLabel("Incluye todas las piezas de esta escena. Usa un cuerpo en metros, de pie y en pose "
                   "A o T. La forma actual será la referencia de los próximos ajustes.");
    help->setWordWrap(true);
    help->setMinimumWidth(320);
    layout.addRow(help);
    auto *heads = new QDoubleSpinBox;
    heads->setRange(6, 9);
    heads->setSingleStep(.1);
    heads->setValue(8);
    auto *legs = new QDoubleSpinBox;
    legs->setRange(44, 56);
    legs->setSingleStep(.5);
    legs->setSuffix(" %");
    legs->setValue(50);
    layout.addRow("Altura en cabezas", heads);
    layout.addRow("Del suelo a la entrepierna", legs);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout.addRow(buttons);
    if (dialog.exec() == QDialog::Accepted)
        dispatch({{"command", "anatomy.bind"}, {"heads", heads->value()}, {"legs", legs->value()}});
}
AnatomyPanel::AnatomyPanel(View &v, std::function<bool(J)> fn) : view(v), dispatch(std::move(fn)) {
    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(9);
    auto *header = new QLabel("Nuevo cuerpo maestro");
    header->setStyleSheet("font-weight:600;color:#c7afff;");
    layout->addWidget(header);
    auto *choices = new QHBoxLayout;
    for (QString profile : QStringList{"male", "female"}) {
        auto *b = new QPushButton(profile == "male" ? "Masculino" : "Femenino");
        choices->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, profile] {
            if (!view.scene.meshes.empty() || !view.scene.refs.empty()) {
                if (QMessageBox::question(
                        this, "Nuevo cuerpo", "¿Abrir un proyecto nuevo para esta base?",
                        QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
                    return;
                if (!dispatch({{"command", "project.new"}}) || !view.scene.meshes.empty() ||
                    !view.scene.refs.empty())
                    return;
            }
            dispatch({{"command", "anatomy.create"}, {"profile", profile}});
        });
    }
    layout->addLayout(choices);
    bind = new QPushButton("Vincular escena como base");
    layout->addWidget(bind);
    connect(bind, &QPushButton::clicked, this, [this] { captureBase(); });
    status = new QLabel;
    status->setWordWrap(true);
    status->setObjectName("sub");
    layout->addWidget(status);
    workspace = new QWidget;
    auto *actions = new QGridLayout(workspace);
    actions->setContentsMargins(0, 0, 0, 0);
    auto *brush = new QPushButton("Esculpir  ·  B");
    brush->setToolTip("Esculpe la base en reposo. B regresa a Proporciones.");
    auto *compare = new QPushButton("Comparar");
    auto *refs = new QPushButton("Referencias del cuerpo…");
    actions->addWidget(brush, 0, 0);
    actions->addWidget(compare, 0, 1);
    actions->addWidget(refs, 1, 0, 1, 2);
    pose = new QCheckBox("Ver pose del clip");
    overlay = new QCheckBox("Superponer referencia");
    actions->addWidget(pose, 2, 0, 1, 2);
    actions->addWidget(overlay, 3, 0, 1, 2);
    connect(brush, &QPushButton::clicked, this, [this] {
        view.setSculpt(true);
        view.requestActivate();
    });
    connect(refs, &QPushButton::clicked, this, [this] { dispatch({{"command", "intelligence.mode"}}); });
    connect(compare, &QPushButton::clicked, this,
            [this] { dispatch({{"command", "intelligence.compare"}, {"body", true}}); });
    connect(pose, &QCheckBox::clicked, this, [this](bool on) {
        view.bodyPose = on;
        view.refresh();
    });
    connect(overlay, &QCheckBox::clicked, this, [this](bool on) {
        view.bodyOverlay = on;
        view.refresh(false);
    });
    layout->addWidget(workspace);
    form = new QWidget;
    auto *g = new QGridLayout(form);
    g->setContentsMargins(0, 0, 0, 0);
    g->setVerticalSpacing(7);
    g->setColumnStretch(1, 1);
    for (auto c : controls) {
        int i = rows.size();
        auto *slider = new QSlider(Qt::Horizontal);
        slider->setRange(qRound(c.min / c.step), qRound(c.max / c.step));
        slider->setMinimumWidth(64);
        slider->setObjectName(c.key);
        auto *field = new QDoubleSpinBox;
        field->setDecimals(c.step < 1 ? 1 : 0);
        field->setRange(c.min, c.max);
        field->setSuffix(c.unit);
        field->setSingleStep(c.step);
        field->setButtonSymbols(QAbstractSpinBox::NoButtons);
        field->setFixedWidth(72);
        field->setAlignment(Qt::AlignCenter);
        g->addWidget(new QLabel(c.label), i, 0);
        g->addWidget(slider, i, 1);
        g->addWidget(field, i, 2);
        rows.append({slider, field});
        connect(slider, &QSlider::sliderPressed, this, [this] { before = view.scene; });
        connect(slider, &QSlider::valueChanged, this, [this, field, c, slider](int n) {
            double value = n * c.step;
            field->setValue(value);
            J cmd = {{"command", "anatomy.set"}, {"values", J{{c.key, value}}}};
            if (!slider->isSliderDown()) {
                dispatch(cmd);
                return;
            }
            try {
                execute(view.scene, cmd);
                view.refresh();
            } catch (std::exception &e) {
                view.info(e.what());
            }
        });
        connect(slider, &QSlider::sliderReleased, this, [this, c] {
            if (before.anatomy.params != view.scene.anatomy.params)
                view.commit(before, QString("Anatomía · %1").arg(c.label));
            before = {};
        });
        connect(field, &QDoubleSpinBox::editingFinished, this,
                [field, slider, c] { slider->setValue(qRound(field->value() / c.step)); });
    }
    auto *guides = new QCheckBox("Mostrar proporciones");
    guides->setChecked(view.measurements);
    connect(guides, &QCheckBox::clicked, this, [this](bool enabled) {
        view.measurements = enabled;
        view.refresh(false);
    });
    g->addWidget(guides, rows.size(), 0, 1, 3);
    reset = new QPushButton("Restablecer proporciones");
    g->addWidget(reset, rows.size() + 1, 0, 1, 3);
    connect(reset, &QPushButton::clicked, this, [this] { dispatch({{"command", "anatomy.reset"}}); });
    refine = new QPushButton("Restaurar base anatómica");
    refine->setObjectName("refine");
    refine->setToolTip("Reemplaza la forma personalizada por la base de fábrica. Para conservarla, usa "
                       "Comparar → Afinar silueta.");
    g->addWidget(refine, rows.size() + 2, 0, 1, 3);
    connect(refine, &QPushButton::clicked, this, [this] { dispatch({{"command", "anatomy.refine"}}); });
    layout->addWidget(form);
    layout->addStretch();
}
void AnatomyPanel::sync() {
    auto &s = view.scene;
    auto &a = s.anatomy;
    bind->setVisible(!view.bodyMode);
    bind->setEnabled(!s.meshes.empty());
    workspace->setVisible(view.bodyMode && !s.meshes.empty());
    pose->setEnabled(duration(s.motion) > 0);
    pose->setChecked(view.bodyPose && pose->isEnabled());
    overlay->setChecked(view.bodyOverlay);
    bool ready = currentMaster(s);
    refine->setVisible(a.profile != "custom");
    form->setVisible(ready);
    if (!ready) {
        status->setText(a.profile.isEmpty() ? "Crea una base o vincula un personaje de la escena."
                                            : "La geometría cambió. Deshaz la edición o vincula la "
                                              "forma actual antes de ajustar las proporciones.");
        return;
    }
    QString profile = a.profile == "male"     ? "Masculino"
                      : a.profile == "female" ? "Femenino"
                                              : "Personalizado";
    status->setText(QString("%1   ·   %2 %3")
                        .arg(profile)
                        .arg(s.meshes.size())
                        .arg(s.meshes.size() == 1 ? "pieza" : "piezas"));
    if (view.bodyMode) {
        auto prefix = bodyReferencePrefix(s);
        auto source = prefix == "body_"          ? "vistas del cuerpo"
                      : prefix == "head_"        ? "lámina sin pelo"
                      : s.refs.contains("front") ? "vistas generales"
                                                 : "sin referencias";
        status->setText(QString("%1  ·  %2").arg(profile, source));
    }
    int i = 0;
    for (auto c : controls) {
        auto r = rows[i++];
        QSignalBlocker block(r.slider);
        double value = a.params[c.key].toDouble();
        r.slider->setValue(qRound(value / c.step));
        r.field->setValue(value);
    }
}
} // namespace deylam
