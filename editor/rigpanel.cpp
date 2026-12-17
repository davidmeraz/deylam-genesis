#include "rigpanel.h"
#include "motion.h"
#include <QtWidgets>
namespace deylam {
RigPanel::RigPanel(View &v, std::function<bool(J)>) : view(v) {
    auto *box = new QVBoxLayout(this);
    box->setContentsMargins(0, 0, 0, 0);
    toggle = new QCheckBox("Anatomía del rig");
    toggle->setObjectName("anatomicalRig");
    box->addWidget(toggle);
    options = new QWidget;
    box->addWidget(options);
    auto *layout = new QVBoxLayout(options);
    layout->setContentsMargins(0, 0, 0, 0);
    connect(toggle, &QCheckBox::clicked, this, [this](bool on) {
        view.anatomyRig = on;
        if (on)
            view.showBones = true;
        view.changed();
    });
    auto *opacity = new QSlider(Qt::Horizontal);
    opacity->setRange(0, 100);
    opacity->setValue(view.skinOpacity);
    auto *row = new QHBoxLayout;
    auto *label = new QLabel;
    auto update = [this, label](int value) {
        view.skinOpacity = value;
        label->setText(QString("Piel %1 %").arg(value));
        view.requestUpdate();
    };
    update(view.skinOpacity);
    connect(opacity, &QSlider::valueChanged, this, update);
    row->addWidget(label);
    row->addWidget(opacity);
    layout->addLayout(row);
    auto option = [&](QString text, bool &flag) {
        auto *check = new QCheckBox(text);
        check->setChecked(flag);
        layout->addWidget(check);
        connect(check, &QCheckBox::clicked, this, [this, &flag](bool on) {
            flag = on;
            view.refresh(false);
        });
    };
    option("Ejes locales", view.rigAxes);
    option("Pesos del hueso activo", view.weightMap);
}
void RigPanel::sync() {
    toggle->setChecked(view.inspectRig());
    options->setVisible(view.inspectRig());
}
} // namespace deylam
