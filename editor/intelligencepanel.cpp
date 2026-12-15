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
    auto views = plateNames;
    views << "top";
    for (auto name : views) {
        auto *button = new QToolButton;
        button->setText(name == "front"  ? "Frente"
                        : name == "side" ? "Perfil"
                        : name == "top"  ? "Arriba"
                                         : "Espalda");
        button->setObjectName(name);
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        button->setIconSize({56, 64});
        button->setMinimumWidth(66);
        button->setToolTip(name == "top" ? "Vista superior opcional en pose T"
                                         : "Cargar imagen de cuerpo entero");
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
    folder->setToolTip("Frente, Perfil, Atras y Arriba (opcional), o archivos *_ortho.png");
    settings->addWidget(folder, 0, 0);
    connect(folder, &QPushButton::clicked, this, [this] {
        auto path = QFileDialog::getExistingDirectory(this, "Carpeta de vistas");
        if (path.isEmpty())
            return;
        J j{{"command", "intelligence.load"}};
        const QMap<QString, QStringList> aliases{
            {"front", {"frente", "front", "front_ortho"}},
            {"side", {"perfil", "side", "side_ortho"}},
            {"back", {"atras", "atrás", "espalda", "back", "back_ortho"}},
            {"top", {"arriba", "top", "top_ortho"}}};
        auto files = QDir(path).entryInfoList(QDir::Files | QDir::Readable, QDir::Name);
        for (auto it = aliases.cbegin(); it != aliases.cend(); ++it) {
            for (const auto &file : files) {
                if (it.value().contains(file.completeBaseName().toLower()) &&
                    QStringList{"png", "jpg", "jpeg"}.contains(file.suffix().toLower())) {
                    j[it.key()] = file.absoluteFilePath();
                    break;
                }
            }
            if (!j.contains(it.key()) && it.key() != "top") {
                status->setText("Falta la imagen de " + it.value().first() + " en la carpeta.");
                return;
            }
        }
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
    for (const auto &name : buttons.keys()) {
        auto image = s.refs.value((view.bodyMode ? bodyReferencePrefix(s) : QString{}) + name).image;
        if (name != "top" && !image.isNull())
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
// Rescale from the source whenever the dock or the optional fourth row
// changes size. A hidden dock does not yet know the final label geometry.
class ComparisonImage : public QLabel {
    QImage source;
    void renderImage() {
        if (source.isNull())
            clear();
        else if (!size().isEmpty())
            setPixmap(QPixmap::fromImage(
                source.scaled(size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    }
    void resizeEvent(QResizeEvent *e) override {
        QLabel::resizeEvent(e);
        renderImage();
    }

  public:
    ComparisonImage() {
        setAlignment(Qt::AlignCenter);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    }
    void display(const QImage &image) {
        source = image;
        renderImage();
    }
};
ComparisonPanel::ComparisonPanel(View &v, std::function<J(J)> fn) : view(v), commit(std::move(fn)) {
    auto *box = new QVBoxLayout(this);
    box->setContentsMargins(7, 6, 7, 6);
    auto *options = new QHBoxLayout;
    outfit = new QCheckBox("Vestuario");
    band = new QComboBox;
    band->setObjectName("comparisonBand");
    band->addItems(
        {"Cuerpo entero", "Cabeza", "Hombros y brazos", "Torso", "Muslos", "Pantorrillas", "Pies"});
    band->setToolTip("Franjas de altura aproximadas para una figura de pie en pose T");
    box->addWidget(band);
    auto *update = new QPushButton("Actualizar");
    options->addWidget(outfit);
    pose = new QCheckBox("Pose");
    pose->setChecked(true);
    pose->setToolTip("Usar el fotograma activo de Motion si hay un clip");
    options->addWidget(pose);

    options->addWidget(update);
    box->addLayout(options);
    auto *grid = new QGridLayout;
    box->addLayout(grid, 1);
    for (int i = 0; i < 3; i++) {
        auto *caption = new QLabel(QStringList{"Frente", "Perfil", "Espalda"}[i]);
        caption->setAlignment(Qt::AlignCenter);
        grid->addWidget(caption, 0, i);
        auto *img = pictures[i] = new ComparisonImage;
        img->setMinimumSize(86, 92);
        img->setObjectName("overlay_" + plateNames[i]);
        grid->addWidget(img, 1, i);
        scores[i] = new QLabel;
        scores[i]->setAlignment(Qt::AlignCenter);
        grid->addWidget(scores[i], 2, i);
        grid->setColumnStretch(i, 1);
    }
    grid->setRowStretch(1, 1);
    topScore = new QLabel;
    topScore->setObjectName("score_top");
    topScore->setAlignment(Qt::AlignCenter);
    topScore->setToolTip(
        "Vista completa alineada por envergadura. El frente del personaje apunta hacia abajo.");
    topScore->hide();
    box->addWidget(topScore);
    topImage = new ComparisonImage;
    topImage->setObjectName("overlay_top");
    topImage->setMinimumHeight(64);
    topImage->setMaximumHeight(165);
    topImage->hide();
    box->addWidget(topImage);
    box->setStretchFactor(grid, 4);
    box->setStretchFactor(topImage, 1);
    auto *legend = new QLabel(
        "<font color='#2cd5c1'>■ Solo modelo</font>　<font color='#ff7768'>■ Solo referencia</font>");
    legend->setAlignment(Qt::AlignCenter);
    box->addWidget(legend);
    summary = new QLabel;
    summary->setWordWrap(true);
    summary->setMinimumWidth(240);
    box->addWidget(summary);
    auto *group = new QGroupBox("Afinar silueta");
    box->addWidget(group);
    auto *form = new QGridLayout(group);
    region = new QComboBox;
    region->setObjectName("refineRegion");
    for (auto [label, key] :
         std::initializer_list<std::pair<QString, QString>>{{"Cuerpo", "all"},
                                                            {"Torso", "torso"},
                                                            {"Brazos", "arms"},
                                                            {"Piernas", "legs"},
                                                            {"Cráneo", "head"},
                                                            {"Hombros", "shoulders"}})
        region->addItem(label, key);
    region->setToolTip("Cráneo utiliza la lámina sin cabello. Las demás zonas conservan el rostro.");
    form->addWidget(region, 0, 0);
    overhead = new QCheckBox("Usar arriba");
    overhead->setToolTip(
        "Usa la vista superior al afinar los brazos. La comparación permanece visible.");
    overhead->setChecked(true);
    form->addWidget(overhead, 0, 1);
    passes = new QSpinBox;
    passes->setObjectName("refineIterations");
    passes->setRange(1, 6);
    passes->setValue(3);
    passes->setPrefix("Pasos  ");
    form->addWidget(passes, 1, 0);
    amount = new QSpinBox;
    amount->setRange(1, 100);
    amount->setValue(75);
    amount->setSuffix(" %");
    amount->setToolTip("Intensidad por paso");
    form->addWidget(amount, 1, 1);
    preview = new QPushButton("Simular");
    preview->setObjectName("refinePreview");
    preview->setToolTip("Compara el resultado previsto sin modificar la escena");
    apply = new QPushButton("Aplicar");
    apply->setObjectName("refineApply");
    apply->setToolTip("Afina la base editable en un solo paso de historial");
    form->addWidget(preview, 2, 0);
    form->addWidget(apply, 2, 1);
    outcome = new QLabel;
    outcome->setObjectName("refineOutcome");
    outcome->setWordWrap(true);
    outcome->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    form->addWidget(outcome, 3, 0, 1, 2);
    connect(preview, &QPushButton::clicked, this, [this] { refine(true); });
    connect(apply, &QPushButton::clicked, this, [this] { refine(false); });
    connect(region, &QComboBox::currentIndexChanged, this, [this] {
        if (region->currentData() == "head")
            band->setCurrentIndex(1);
        refresh();
    });
    auto invalidate = [this] {
        if (!previous.empty())
            refresh();
    };
    connect(overhead, &QCheckBox::toggled, this, invalidate);
    connect(passes, &QSpinBox::valueChanged, this, invalidate);
    connect(amount, &QSpinBox::valueChanged, this, invalidate);
    apply->setEnabled(false);
    preview->setEnabled(false);
    delay.setSingleShot(true);
    connect(&delay, &QTimer::timeout, this, [this] {
        if (isVisible())
            refresh();
    });
    connect(update, &QPushButton::clicked, this, [this] { refresh(); });
    connect(pose, &QCheckBox::toggled, this, [this] { refresh(); });
    connect(outfit, &QCheckBox::toggled, this, [this] { refresh(); });
    connect(band, &QComboBox::currentIndexChanged, this, [this] { draw(); });
}
void ComparisonPanel::refine(bool simulate) {
    delay.stop();
    J cmd{{"command", "intelligence.refine"}, {"region", region->currentData().toString()},
          {"iterations", passes->value()},    {"strength", amount->value()},
          {"motion", pose->isChecked()},      {"top", overhead->isEnabled() && overhead->isChecked()}};
    cmd["body"] = body && cmd["region"] != "head";
    QApplication::setOverrideCursor(Qt::WaitCursor);
    try {
        Scene scratch;
        J result;
        if (simulate) {
            scratch = view.scene;
            result = execute(scratch, cmd);
        } else {
            result = commit(cmd);
            delay.stop();
        }
        const auto &source = simulate ? scratch : view.scene;
        cmd["head"] = cmd["region"] == "head";
        data = compareSelection(source, cmd);
        previous = result["before"].toObject();
        auto count = result["steps"].toArray().size();
        outcome->setText(count == 0 ? "Sin mejora segura. Se conserva la base."
                                    : QString("%1 · %2 de %3 pasos")
                                          .arg(simulate ? "Simulación sin aplicar"
                                                        : "Aplicado · Ctrl+Z para deshacer")
                                          .arg(count)
                                          .arg(passes->value()));
        if (count && cmd["region"] == "head")
            outcome->setText(simulate ? "Simulación del cráneo sin aplicar"
                                      : "Cráneo ajustado · Ctrl+Z para deshacer");
        draw();
    } catch (const std::exception &e) {
        refresh();
        outcome->setText(QString::fromUtf8(e.what()));
    }
    QApplication::restoreOverrideCursor();
}
void ComparisonPanel::configure(bool clothes, bool motion, bool head, bool base) {
    body = base;
    QSignalBlocker a(outfit), b(pose), c(region);
    if (head || region->currentData() == "head") {
        region->setCurrentIndex(region->findData(head ? "head" : "all"));
        band->setCurrentIndex(head ? 1 : 0);
    }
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
    previous = {};
    outcome->clear();
    auto area = region->currentData().toString();
    bool head = area == "head";
    bool plain = body && !head;
    outfit->setEnabled(!head && !plain);
    overhead->setEnabled(
        view.scene.refs.contains((plain ? bodyReferencePrefix(view.scene) : QString{}) + "top") &&
        (area == "arms" || area == "all" || area == "shoulders"));
    try {
        data = compareSelection(view.scene, {{"body", plain},
                                             {"head", head},
                                             {"motion", pose->isChecked()},
                                             {"outfit", !plain && outfit->isChecked()}});
        summary->setText((head    ? QString("Sin cabello · ")
                          : plain ? QString("Cuerpo · ")
                                  : QString()) +
                         QString("%1 · Frente y espalda de referencia coinciden un %2 %")
                             .arg(data.report["posed"].toBool() ? "Pose actual" : "Pose base")
                             .arg(data.report["referenceIoU"].toDouble(), 0, 'f', 1));
    } catch (const std::exception &e) {
        data = {};
        summary->setText(QString::fromUtf8(e.what()));
    }
    if (data.report.contains("topWarning")) {
        summary->setText(summary->text() + "\nArriba · " + data.report["topWarning"].toString());
        overhead->setEnabled(false);
    }
    bool ok = !data.report.empty() && nativeBody(view.scene) && currentMaster(view.scene) &&
              (head ? !view.scene.anatomy.identity.empty() : plain || !outfit->isChecked());
    if (!head && !plain && outfit->isChecked())
        outcome->setText("Desmarca Vestuario para afinar el cuerpo.");
    preview->setEnabled(ok);
    apply->setEnabled(ok && bool(commit));
    draw();
    return data.report;
}
void ComparisonPanel::draw() {
    for (int i = 0; i < 3; i++) {
        auto key = plateNames[i];
        auto img = data.images.value(key);
        auto *label = pictures[i];
        if (img.isNull()) {
            label->display({});
            scores[i]->clear();
            continue;
        }
        int index = band->currentIndex() - 1;
        if (index >= 0) {
            int y = bandEdges[index], h = bandEdges[index + 1] - y;
            auto cropped = img.copy(0, y, img.width(), h);
            int left = img.width(), right = -1;
            for (int row = 0; row < h; row++)
                for (int col = 0; col < img.width(); col++) {
                    if (cropped.pixel(col, row) != qRgb(27, 29, 40)) {
                        left = std::min(left, col);
                        right = std::max(right, col);
                    }
                }
            if (right >= left)
                img = cropped.copy(std::max(0, left - 3), 0,
                                   std::min(img.width() - 1, right + 3) - std::max(0, left - 3) + 1, h);
            else
                img = cropped;
        }
        auto percent = [&](const J &report) {
            auto score = report["views"].toObject()[key].toObject();
            return QString::number(
                (index < 0 ? score["iou"] : score["regions"].toObject()[bandNames[index]]).toDouble(),
                'f', 1);
        };
        QString prefix = previous.isEmpty() ? QString() : percent(previous) + " → ";
        scores[i]->setText(prefix + percent(data.report) + " %");
        label->display(img);
    }
    // Height bands only have meaning in the three vertical projections.
    auto top = data.images.value("top");
    topImage->setVisible(!top.isNull());
    topScore->setVisible(!top.isNull());
    topImage->display(top);
    if (top.isNull()) {
        topScore->clear();
        return;
    }
    auto percent = [](const J &report) {
        auto score = report["views"].toObject()["top"].toObject()["iou"];
        return QString::number(score.toDouble(), 'f', 1);
    };
    QString prior =
        previous.value("views").toObject().contains("top") ? percent(previous) + " → " : QString{};
    topScore->setText("Arriba · Cuerpo entero · " + prior + percent(data.report) + " %");
}
} // namespace deylam
