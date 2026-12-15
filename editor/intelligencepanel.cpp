#include "intelligencepanel.h"
#include "intelligence.h"
#include "identity.h"
#include <QtWidgets>
namespace deylam {
IntelligencePanel::IntelligencePanel(View &v, std::function<bool(J)> fn)
    : view(v), dispatch(std::move(fn)) {
    setObjectName("intelligence");
    auto *box = new QHBoxLayout(this);
    box->setContentsMargins(5, 4, 5, 4);
    for (auto name : plateNames) {
        auto *button = new QToolButton;
        button->setText(name == "front" ? "Frente" : name == "side" ? "Perfil" : "Espalda");
        button->setObjectName(name);
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        button->setIconSize({56, 64});
        button->setMinimumWidth(66);
        button->setToolTip("Cargar imagen de cuerpo entero");
        box->addWidget(button);
        buttons[name] = button;
        connect(button, &QToolButton::clicked, this, [this, name] {
            auto path = QFileDialog::getOpenFileName(this, "Seleccionar vista", {},
                                                     "Imagen (*.png *.jpg *.jpeg)");
            if (!path.isEmpty())
                dispatch({{"command", "reference.load"}, {"view", name}, {"path", path}});
        });
    }
    auto *settings = new QGridLayout;
    box->addLayout(settings);
    auto *folder = new QPushButton("Abrir carpeta…");
    folder->setToolTip("front_ortho.png, side_ortho.png y back_ortho.png");
    settings->addWidget(folder, 0, 0);
    connect(folder, &QPushButton::clicked, this, [this] {
        auto path = QFileDialog::getExistingDirectory(this, "Carpeta de vistas");
        if (path.isEmpty())
            return;
        J j{{"command", "intelligence.load"}};
        for (auto &name : plateNames)
            j[name] = QDir(path).filePath(name + "_ortho.png");
        dispatch(j);
    });
    profile = new QComboBox;
    profile->addItem("Masculino", "male");
    profile->addItem("Femenino", "female");
    settings->addWidget(profile, 0, 1);
    height = new QSpinBox;
    height->setRange(130, 220);
    height->setValue(180);
    height->setSuffix(" cm");
    strength = new QSpinBox;
    strength->setRange(0, 100);
    strength->setValue(100);
    strength->setSuffix(" %");
    strength->setToolTip("Intensidad del ajuste");
    settings->addWidget(height, 1, 0);
    settings->addWidget(strength, 1, 1);
    pose = new QCheckBox("Aproximar brazos con Motion");
    pose->setToolTip("Crea un clip de pose si el proyecto aún no tiene uno");
    settings->addWidget(pose, 2, 0, 1, 2);
    auto *actions = new QVBoxLayout;
    box->addLayout(actions);
    analyze = new QPushButton("Analizar");
    fit = new QPushButton("Ajustar base");
    fit->setObjectName("fit");
    analyze->setObjectName("analyze");
    actions->addWidget(analyze);
    actions->addWidget(fit);
    compare = new QPushButton("Comparar");
    compare->setObjectName("compare");
    actions->addWidget(compare);
    connect(compare, &QPushButton::clicked, this,
            [this] { dispatch({{"command", "intelligence.compare"}}); });
    status = new QLabel;
    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    status->setMinimumWidth(165);
    box->addWidget(status, 1);
    auto reset = [this] {
        status->setText(
            "Carga tres vistas de cuerpo entero con fondo uniforme. Analizar conserva la geometría.");
    };
    connect(profile, &QComboBox::activated, this, [this, reset](int idx) {
        height->setValue(idx ? 168 : 180);
        reset();
    });
    connect(analyze, &QPushButton::clicked, this, [this] {
        if (!dispatch(
                {{"command", "intelligence.analyze"}, {"profile", profile->currentData().toString()}}))
            status->setText("Revisa las vistas. Consulta el detalle en Consola.");
    });
    connect(fit, &QPushButton::clicked, this, [this] {
        if (!dispatch({{"command", "intelligence.fit"},
                       {"profile", profile->currentData().toString()},
                       {"height", height->value()},
                       {"strength", strength->value()},
                       {"pose", pose->isChecked()}}))
            status->setText("No se aplicó el ajuste. Consulta Consola.");
    });
    reset();
    sync();
}
void IntelligencePanel::sync() {
    const auto &s = view.scene;
    int count = 0;
    for (auto &name : plateNames) {
        auto image = s.refs.value(name).image;
        if (!image.isNull())
            count++;
        if (images.value(name) == image.cacheKey())
            continue;
        images[name] = image.cacheKey();
        buttons[name]->setIcon(image.isNull()
                                   ? QIcon()
                                   : QIcon(QPixmap::fromImage(image.scaled(56, 64, Qt::KeepAspectRatio,
                                                                           Qt::SmoothTransformation))));
        status->setToolTip({});
        status->setText("Analiza las tres siluetas para obtener una propuesta.");
    }
    bool native = nativeBody(s) && currentMaster(s);
    if (native) {
        profile->setCurrentIndex(s.anatomy.profile == "female" ? 1 : 0);
        height->setValue(qRound(s.anatomy.params["height"].toDouble()));
    } else if (bound)
        height->setValue(profile->currentIndex() ? 168 : 180);
    bound = native;
    profile->setEnabled(!native);
    if (!s.motion.clip.isEmpty())
        pose->setChecked(false);
    pose->setEnabled(s.motion.clip.isEmpty());
    analyze->setEnabled(count == 3);
    compare->setEnabled(count == 3 && !s.meshes.empty());
    fit->setEnabled(count == 3 && (s.meshes.empty() || native));
    if (count < 3)
        status->setText(
            QString("%1 / 3 vistas · Selecciona una imagen por vista o abre una carpeta con las tres.")
                .arg(count));
    else if (!native && !s.meshes.empty())
        status->setText("Para ajustar, usa una escena vacía o una base nativa activa.");
}
void IntelligencePanel::report(const J &result) {
    auto p = result.contains("applied") ? result["applied"].toObject() : result["values"].toObject();
    auto number = [&](QString key) { return QString::number(p[key].toDouble(), 'g', 4); };
    QStringList lines;
    lines << QString("%1 · %2 cabezas · piernas %3 %")
                 .arg(result.contains("applied") ? "Ajustado" : "Propuesta")
                 .arg(p["heads"].toDouble(), 0, 'f', 1)
                 .arg(number("legs"));
    lines << QString("Hombros %1 · tórax %2 · cintura %3")
                 .arg(number("shoulders"))
                 .arg(number("chest"))
                 .arg(number("waist"));
    lines << QString("Cadera %1 · profundidad %2").arg(number("hips")).arg(number("depth"));
    auto warnings = result["warnings"].toArray();
    if (!warnings.empty())
        lines << warnings.first().toString();
    else
        lines << QString("Diferencia máxima entre vistas · %1 %").arg(result["disagreement"].toInt());
    status->setText(lines.join("\n"));
    status->setToolTip(QJsonDocument(result).toJson(QJsonDocument::Indented));
}
ComparisonPanel::ComparisonPanel(View &v) : view(v) {
    auto *box = new QVBoxLayout(this);
    box->setContentsMargins(7, 6, 7, 6);
    auto *options = new QHBoxLayout;
    outfit = new QCheckBox("Vestuario");
    head = new QCheckBox("Cabeza");
    auto *update = new QPushButton("Actualizar");
    options->addWidget(outfit);
    pose = new QCheckBox("Pose");
    pose->setChecked(true);
    pose->setToolTip("Usar el fotograma activo de Motion si hay un clip");
    options->addWidget(pose);
    options->addWidget(head);
    options->addWidget(update);
    box->addLayout(options);
    auto *grid = new QGridLayout;
    box->addLayout(grid, 1);
    for (int i = 0; i < 3; i++) {
        auto *caption = new QLabel(QStringList{"Frente", "Perfil", "Espalda"}[i]);
        caption->setAlignment(Qt::AlignCenter);
        grid->addWidget(caption, 0, i);
        auto *img = pictures[i] = new QLabel;
        img->setAlignment(Qt::AlignCenter);
        img->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        img->setMinimumSize(86, 92);
        img->setObjectName("overlay_" + plateNames[i]);
        grid->addWidget(img, 1, i);
        scores[i] = new QLabel;
        scores[i]->setAlignment(Qt::AlignCenter);
        grid->addWidget(scores[i], 2, i);
        grid->setColumnStretch(i, 1);
    }
    grid->setRowStretch(1, 1);
    auto *legend = new QLabel(
        "<font color='#2cd5c1'>■ Solo modelo</font>　<font color='#ff7768'>■ Solo referencia</font>");
    legend->setAlignment(Qt::AlignCenter);
    box->addWidget(legend);
    summary = new QLabel;
    summary->setWordWrap(true);
    summary->setMinimumWidth(240);
    box->addWidget(summary);
    delay.setSingleShot(true);
    connect(&delay, &QTimer::timeout, this, [this] {
        if (isVisible())
            refresh();
    });
    connect(update, &QPushButton::clicked, this, [this] { refresh(); });
    connect(pose, &QCheckBox::toggled, this, [this] { refresh(); });
    connect(outfit, &QCheckBox::toggled, this, [this] { refresh(); });
    connect(head, &QCheckBox::toggled, this, [this] { draw(); });
}
void ComparisonPanel::configure(bool clothes, bool motion) {
    QSignalBlocker a(outfit), b(pose);
    outfit->setChecked(clothes);
    pose->setChecked(motion);
    schedule();
}
void ComparisonPanel::schedule() {
    if (isVisible())
        delay.start(320);
}
J ComparisonPanel::refresh() {
    delay.stop();
    try {
        data = compareViews(view.scene, outfit->isChecked(), pose->isChecked());
        summary->setText(data.report["posed"].toBool() ? "Solapamiento de siluetas · Pose actual"
                                                       : "Solapamiento de siluetas · Pose base");
    } catch (const std::exception &e) {
        data = {};
        summary->setText(QString::fromUtf8(e.what()));
    }
    draw();
    return data.report;
}
void ComparisonPanel::draw() {
    for (int i = 0; i < 3; i++) {
        auto key = plateNames[i];
        auto img = data.images.value(key);
        auto *label = pictures[i];
        if (img.isNull()) {
            label->clear();
            scores[i]->clear();
            continue;
        }
        if (head->isChecked()) {
            int h = qRound(img.height() * .15);
            int width = std::min(img.width(), 2 * h);
            img = img.copy((img.width() - width) / 2, 0, width, h);
        }
        auto percent = data.report["views"]
                           .toObject()[key]
                           .toObject()[head->isChecked() ? "headIoU" : "iou"]
                           .toDouble();
        scores[i]->setText(QString::number(percent, 'f', 1) + " %");
        label->setPixmap(QPixmap::fromImage(
            img.scaled(label->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    }
}
} // namespace deylam
