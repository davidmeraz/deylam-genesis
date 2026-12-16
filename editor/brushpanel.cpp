#include "brushpanel.h"
#include <QtWidgets>
#include <QSvgRenderer>
namespace deylam {
static QIcon brushIcon(QString path) {
    QPixmap image(64, 64);
    image.fill(Qt::transparent);
    QPainter p(&image);
    QSvgRenderer svg(
        QString(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 32 32'><path d='%1' fill='none' "
            "stroke='#d6c7ff' stroke-linecap='round' stroke-linejoin='round' stroke-width='1.8'/></svg>")
            .arg(path)
            .toUtf8());
    svg.render(&p);
    p.end();
    return QIcon(image);
}
BrushPanel::BrushPanel(View &v) : view(v) {
    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(10);
    mask = new QLabel;
    mask->setWordWrap(true);
    layout->addWidget(mask);
    auto *group = new QButtonGroup(this);
    auto *grid = new QGridLayout;
    QStringList names = {"Dibujar",   "Inflar",    "Suavizar",   "Aplanar",
                         "Pellizcar", "Arrastrar", "Volumen SDF"};
    QStringList shapes = {
        "M2 24C10 24 10 14 16 14S22 24 30 24M16 10V2M12 6L16 2 20 6",
        "M16 8A8 8 0 1 0 16.01 8M9 9L4 4M4 8V4H8M23 9L28 4M24 4H28V8M16 26V31",
        "M3 10Q7 3 11 10T19 10T28 10M3 18Q7 14 11 18T19 18T28 18M3 25H28",
        "M2 24L10 16H22L30 24M5 12H27M16 2V9M13 6L16 9 19 6",
        "M3 6C15 10 15 22 3 26M29 6C17 10 17 22 29 26M1 16H8M5 13L8 16 5 19M31 16H24M27 13L24 16 27 19",
        "M3 25C13 25 11 13 19 13S21 25 29 25M11 10L21 3M15 3H21V9",
        "M2 25Q4 19 9 19C9 2 23 2 23 19Q28 19 30 25M16 11V21M11 16H21"};
    for (int i = 0; i < names.size(); i++) {
        auto *b = new QToolButton;
        b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        b->setIcon(brushIcon(shapes[i]));
        b->setIconSize({28, 28});
        b->setText(names[i]);
        b->setCheckable(true);
        b->setChecked(i == int(view.brush));
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        b->setObjectName("brush");
        group->addButton(b, i);
        grid->addWidget(b, i / 3, i % 3);
    }
    connect(group, &QButtonGroup::idClicked, this, [this](int i) {
        view.brush = Brush(i);
        view.requestActivate();
        view.refresh(false);
    });
    layout->addLayout(grid);
    auto control = [&](QString name, QString suffix, int min, int max, int *value) {
        auto *row = new QHBoxLayout;
        auto *slider = new QSlider(Qt::Horizontal);
        auto *box = new QSpinBox;
        slider->setRange(min, max);
        slider->setValue(*value);
        box->setRange(min, max);
        box->setValue(*value);
        box->setSuffix(suffix);
        box->setButtonSymbols(QAbstractSpinBox::NoButtons);
        box->setAlignment(Qt::AlignCenter);
        box->setFixedWidth(66);
        auto *label = new QLabel(name);
        label->setMinimumWidth(75);
        row->addWidget(label);
        row->addWidget(slider);
        row->addWidget(box);
        connect(box, &QSpinBox::valueChanged, slider, &QSlider::setValue);
        connect(slider, &QSlider::valueChanged, this, [this, value, box](int n) {
            *value = n;
            box->setValue(n);
            view.refresh(false);
        });
        layout->addLayout(row);
        return slider;
    };
    radius = control("Radio", " px", 4, 250, &view.radius);
    control("Intensidad", " %", 1, 100, &view.intensity);
    auto *options = new QHBoxLayout;
    symmetry = new QCheckBox("Simetría X");
    auto *invert = new QCheckBox("Invertir");
    options->addWidget(symmetry);
    options->addWidget(invert);
    layout->addLayout(options);
    connect(symmetry, &QCheckBox::clicked, this, [this](bool b) {
        view.scene.sym = b;
        view.requestActivate();
    });
    connect(invert, &QCheckBox::clicked, this, [this](bool b) {
        view.negative = b;
        view.requestActivate();
    });
    clay = new QCheckBox("Iluminación de arcilla");
    clay->setChecked(view.clay);
    layout->addWidget(clay);
    connect(clay, &QCheckBox::clicked, this, [this](bool b) {
        view.clay = b;
        view.refresh(false);
    });
    auto *help = new QLabel("Shift   Suavizar     ·     Ctrl   Invertir\nAlt + clic   Elegir pieza     "
                            "·     Esc   Cancelar");
    help->setObjectName("sub");
    layout->addWidget(help);
    layout->addStretch();
}
void BrushPanel::sync() {
    mask->setVisible(view.bodyMode);
    mask->setText(QString("Nivel %1 · %2")
                      .arg(view.scene.anatomy.detailLevel)
                      .arg(view.sculptRegion == "all" ? "Cuerpo completo"
                                                      : "Máscara regional activa · B para cambiar"));
    clay->setVisible(!view.bodyMode);
    symmetry->setChecked(view.scene.sym);
    radius->setValue(view.radius);
}
} // namespace deylam
