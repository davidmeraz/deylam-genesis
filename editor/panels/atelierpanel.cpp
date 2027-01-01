#include "panels/atelierpanel.h"
#include "wardrobe/train.h"
#include "wardrobe/atelier.h"
#include "appearance/identity.h"
#include "animation/motion.h"
#include "ui/section.h"
#include <QtWidgets>
namespace deylam {
namespace {
// Keep the same pages and keyboard navigation when a narrow dock needs two rows.
class OutfitTabs final : public QTabWidget {
    QWidget *compact = new QWidget;
    QButtonGroup *group = new QButtonGroup(this);
  public:
    explicit OutfitTabs(QVBoxLayout *layout) {
        setObjectName("outfitTabs");
        compact->setObjectName("outfitChoices");
        compact->hide();
        layout->addWidget(compact);
        layout->addWidget(this);
    }
    void setupChoices() {
        auto *grid = new QGridLayout(compact);
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setSpacing(3);
        for (int i = 0; i < count(); ++i) {
            auto *choice = new QPushButton(tabText(i));
            choice->setAutoDefault(false);
            choice->setCheckable(true);
            choice->setChecked(i == currentIndex());
            group->addButton(choice, i);
            grid->addWidget(choice, i / 3, i % 3);
        }
        connect(group, &QButtonGroup::idClicked, this, &QTabWidget::setCurrentIndex);
        connect(this, &QTabWidget::currentChanged, this, [this](int i) {
            if (auto *choice = group->button(i))
                choice->setChecked(true);
        });
    }
  protected:
    void resizeEvent(QResizeEvent *event) override {
        const bool wrap = width() < tabBar()->sizeHint().width() + 4;
        tabBar()->setVisible(!wrap);
        compact->setVisible(wrap);
        QTabWidget::resizeEvent(event);
    }
};
} // namespace
AtelierPanel::AtelierPanel(View &v, std::function<bool(J)> fn) : view(v), dispatch(std::move(fn)) {
    setObjectName("atelier");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(5, 5, 5, 5);
    pattern = new QLabel;
    pattern->setObjectName("patternTitle");
    layout->addWidget(pattern);
    status = new QLabel;
    status->setObjectName("fitNote");
    status->setWordWrap(true);
    layout->addWidget(status);
    profile = new QComboBox;
    profile->addItem("Masculino", "male");
    profile->addItem("Femenino", "female");
    layout->addWidget(profile);
    auto *preset = new QHBoxLayout;
    layout->addLayout(preset);
    style = new QComboBox;
    style->setObjectName("pattern");
    style->addItem("Manto de Aurora", "aurora");
    style->addItem("Manto encapuchado", "hooded");
    style->addItem("Astral", "astral");
    style->addItem("Explorador", "ranger");
    style->addItem("Academia", "academy");
    preset->addWidget(style, 1);
    create = new QPushButton;
    create->setObjectName("dress");
    preset->addWidget(create);
    connect(create, &QPushButton::clicked, this, [this] {
        dispatch({{"command", "atelier.create"},
                  {"profile", profile->currentData().toString()},
                  {"style", style->currentData().toString()}});
    });
    tools = new QWidget;
    layout->addWidget(tools);
    auto *box = new QVBoxLayout(tools);
    box->setContentsMargins(0, 0, 0, 0);
    auto *outfitTabs = new OutfitTabs(box);
    tabs = outfitTabs;
    auto tab = [&](QString name) {
        auto *page = new QWidget;
        page->setObjectName("clothTab");
        tabs->addTab(page, name);
        auto *grid = new QGridLayout(page);
        grid->setContentsMargins(4, 8, 4, 8);
        grid->setColumnStretch(1, 1);
        grid->setAlignment(Qt::AlignTop);
        return grid;
    };
    auto *cut = tab("Corte"), *piecesTab = tab("Piezas"), *palette = tab("Color");
    auto *train = tab("Faldón"), *cape = tab("Capa"), *cloth = tab("Tela");
    outfitTabs->setupChoices();
    int row = 0;
    auto control = [&](QGridLayout *grid, Adjustment c) {
        const bool material = grid == cloth;
        auto *slider = new QSlider(Qt::Horizontal);
        slider->setRange(c.min, c.max);
        slider->setMinimumWidth(48);
        slider->setObjectName(c.key);
        auto *spin = new QSpinBox;
        spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
        spin->setFixedWidth(47);
        spin->setAlignment(Qt::AlignCenter);
        spin->setRange(c.min, c.max);
        grid->addWidget(new QLabel(c.label), row, 0);
        grid->addWidget(slider, row, 1);
        grid->addWidget(spin, row++, 2);
        rows[c.key] = {slider, spin};
        if (material) {
            // Recompute the clip once on release, even on long recordings.
            slider->setTracking(false);
            connect(slider, &QSlider::sliderMoved, spin, &QSpinBox::setValue);
        } else
            connect(slider, &QSlider::sliderPressed, this, [this] { before = view.scene; });
        connect(slider, &QSlider::valueChanged, this, [this, c, slider, spin, material](int n) {
            spin->setValue(n);
            J cmd{{"command", "atelier.set"}, {"values", J{{c.key, n}}}};
            if (material || !slider->isSliderDown()) {
                if (!dispatch(cmd))
                    sync();
                return;
            }
            try {
                execute(view.scene, cmd);
                view.refresh();
            } catch (std::exception &e) {
                view.info(e.what());
            }
        });
        if (!material)
            connect(slider, &QSlider::sliderReleased, this, [this, c] {
                if (before.anatomy.outfit != view.scene.anatomy.outfit)
                    view.commit(before, QString("Vestuario · %1").arg(c.label));
                else
                    sync();
                before = {};
            });
        connect(spin, &QSpinBox::editingFinished, this,
                [spin, slider] { slider->setValue(spin->value()); });
    };
    for (auto c : tailoring)
        control(cut, c);
    row = 0;
    tail = new QComboBox;
    tail->setObjectName("tail");
    const QStringList shapes{"De una pieza", "Paneles · En V", "Paneles · Recta", "Paneles · Dos colas"};
    for (int i = 0; i < shapes.size(); ++i)
        tail->addItem(shapes[i], tails[i]);
    train->addWidget(new QLabel("Espalda"), row, 0);
    train->addWidget(tail, row++, 1, 1, 2);
    connect(tail, &QComboBox::activated, this, [this](int i) {
        if (!dispatch(
                {{"command", "atelier.set"}, {"values", J{{"tail", tail->itemData(i).toString()}}}}))
            sync();
    });
    for (auto c : trainSettings)
        control(train, c);
    trainNote = new QLabel;
    trainNote->setObjectName("fitNote");
    trainNote->setWordWrap(true);
    train->addWidget(trainNote, row++, 0, 1, 3);
    row = 0;
    capeEnd = new QComboBox;
    capeEnd->setObjectName("capeEnd");
    const QStringList ends{"Recto", "En punta", "Dos colas"};
    for (int i = 0; i < ends.size(); ++i)
        capeEnd->addItem(ends[i], capeEnds[i]);
    cape->addWidget(new QLabel("Bajo"), row, 0);
    cape->addWidget(capeEnd, row++, 1, 1, 2);
    connect(capeEnd, &QComboBox::activated, this, [this](int i) {
        if (!dispatch({{"command", "atelier.set"},
                       {"values", J{{"capeEnd", capeEnd->itemData(i).toString()}}}}))
            sync();
    });
    for (auto c : capeSettings)
        control(cape, c);
    capeNote = new QLabel;
    capeNote->setObjectName("fitNote");
    capeNote->setWordWrap(true);
    cape->addWidget(capeNote, row++, 0, 1, 3);
    row = 0;
    simulate = new QCheckBox("Simular faldón");
    simulate->setObjectName("simulate");
    cloth->addWidget(simulate, row++, 0, 1, 3);
    connect(simulate, &QCheckBox::clicked, this, [this](bool on) {
        if (!dispatch({{"command", "atelier.set"}, {"values", J{{"simulate", on}}}}))
            sync();
    });
    materials = new QWidget;
    auto *presets = new QHBoxLayout(materials);
    presets->setContentsMargins(0, 0, 0, 0);
    auto fabric = [&](QString label, int weight, int flexibility, int dissipation) {
        auto *button = new QPushButton(label);
        button->setObjectName("cloth" + label);
        presets->addWidget(button);
        button->setCheckable(true);
        const J values{{"weight", weight}, {"flexibility", flexibility}, {"dissipation", dissipation}};
        fabrics[button] = values;
        connect(button, &QPushButton::clicked, this, [this, values](bool checked) {
            if (!checked || !dispatch({{"command", "atelier.set"}, {"values", values}}))
                sync();
        });
    };
    fabric("Seda", 15, 85, 20);
    fabric("Lino", 50, 50, 50);
    fabric("Paño", 90, 20, 85);
    cloth->addWidget(materials, row++, 0, 1, 3);
    for (auto c : fabricSettings)
        control(cloth, c);
    clothNote = new QLabel;
    clothNote->setWordWrap(true);
    clothNote->setObjectName("fitNote");
    cloth->addWidget(clothNote, row++, 0, 1, 3);
    const QStringList labels{"Faldón", "Capa", "Cuello y hombros", "Capucha", "Cinturón", "Brazales", "Botas",
                             "Broche"};
    row = 0;
    for (QString key : pieces) {
        auto *check = new QCheckBox(labels[items.size()]);
        check->setObjectName(key);
        items[key] = check;
        piecesTab->addWidget(check, row++, 0, 1, 2);
        connect(check, &QCheckBox::clicked, this, [this, key](bool on) {
            if (!dispatch({{"command", "atelier.set"}, {"values", J{{key, on}}}}))
                sync();
        });
        if (key != "hood")
            continue;
        hoodDown = new QCheckBox("Capucha hacia atrás");
        hoodDown->setObjectName("hoodDown");
        auto *indent = new QHBoxLayout;
        indent->setContentsMargins(22, 0, 0, 0);
        indent->addWidget(hoodDown);
        piecesTab->addLayout(indent, row++, 0, 1, 2);
        connect(hoodDown, &QCheckBox::clicked, this, [this](bool on) {
            if (!dispatch({{"command", "atelier.set"}, {"values", J{{"hoodDown", on}}}}))
                sync();
        });
    }
    const QStringList names{"Tela", "Forro", "Cuero", "Metal", "Piedra"};
    row = 0;
    for (QString key : dyes) {
        auto *button = new QPushButton;
        palette->addWidget(new QLabel(names[row]), row, 0);
        palette->addWidget(button, row++, 1);
        colors[key] = button;
        connect(button, &QPushButton::clicked, this, [this, key] {
            QColor c = QColorDialog::getColor(QColor(view.scene.anatomy.outfit[key].toString()), this,
                                              "Elegir color");
            if (c.isValid())
                dispatch({{"command", "atelier.set"}, {"values", J{{key, c.name()}}}});
        });
    }
    auto *options = new QHBoxLayout;
    box->addLayout(options);
    for (QString action : {"reset", "clear"}) {
        auto *b = new QPushButton(action == "reset" ? "Restablecer" : "Quitar conjunto");
        options->addWidget(b);
        connect(b, &QPushButton::clicked, this,
                [this, action] { dispatch({{"command", "atelier." + action}}); });
    }
    auto *test = new Section("fitting", "Probar en movimiento");
    box->addWidget(test);
    trial = new QComboBox;
    trial->setObjectName("tryPose");
    trial->addItem("Pose base", "base");
    trial->addItem("Brazos relajados", "down");
    trial->addItem("Brazos elevados", "raised");
    trial->addItem("Flexionar codos", "elbowBend");
    trial->addItem("Agacharse", "squat");
    trial->addItem("Brisa en reposo", "breeze");
    trial->addItem("Caminar", "walk");
    trial->addItem("Correr", "run");
    trial->addItem("Saludar", "wave");
    trial->addItem("Clip del personaje", "current");
    test->content->addWidget(trial);
    fan = new QWidget;
    auto *fanBox = new QHBoxLayout(fan);
    fanBox->setContentsMargins(0, 0, 0, 0);
    fanBox->addWidget(new QLabel("Viento"));
    wind = new QSlider(Qt::Horizontal);
    wind->setRange(0, 100);
    wind->setTracking(false);
    wind->setObjectName("tryWind");
    wind->setToolTip("Solo para esta prueba. El clip guardado conserva su viento.");
    fanBox->addWidget(wind, 1);
    auto *strength = new QLabel("0");
    strength->setMinimumWidth(32);
    strength->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    fanBox->addWidget(strength);
    test->content->addWidget(fan);
    connect(wind, &QSlider::sliderMoved, strength, qOverload<int>(&QLabel::setNum));
    connect(wind, &QSlider::valueChanged, this, [this, strength](int n) {
        strength->setNum(n);
        if (duration(view.fittingMotion) && n != view.fittingMotion.wind) {
            view.fittingMotion.wind = n;
            view.refresh();
        }
    });
    auto *transport = new QHBoxLayout;
    test->content->addLayout(transport);
    play = new QPushButton("Reproducir");
    play->setObjectName("tryPlay");
    play->setCheckable(true);
    progress = new QLabel;
    progress->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    transport->addWidget(play);
    transport->addWidget(progress, 1);
    seek = new QSlider(Qt::Horizontal);
    seek->setObjectName("tryFrame");
    test->content->addWidget(seek);
    auto *note = new QLabel("La prueba no cambia el clip guardado. Usa Ver piel cubierta para localizar "
                            "cruces con la tela.");
    note->setObjectName("fitNote");
    note->setWordWrap(true);
    test->content->addWidget(note);
    timer = new QTimer(this);
    timer->setTimerType(Qt::PreciseTimer);
    connect(timer, &QTimer::timeout, this, [this] {
        const int count = duration(view.fittingMotion);
        if (!count || !view.atelierMode) {
            stopPreview();
            return;
        }
        const double dt = clock.nsecsElapsed() * 1.e-9;
        clock.restart();
        view.fittingFrame = std::fmod(view.fittingFrame + motionFps * dt, count);
        showTime();
        view.requestUpdate();
    });
    connect(play, &QPushButton::toggled, this, [this](bool running) {
        if (running) {
            clock.start();
            timer->start(16);
        } else
            timer->stop();
        play->setText(running ? "Pausar" : "Reproducir");
    });
    connect(seek, &QSlider::sliderPressed, this, [this] { play->setChecked(false); });
    connect(seek, &QSlider::valueChanged, this, [this](int frame) {
        play->setChecked(false);
        view.fittingFrame = frame;
        showTime();
        view.requestUpdate();
    });
    connect(trial, &QComboBox::activated, this, [this](int index) {
        const QString id = trial->itemData(index).toString();
        if (!dispatch({{"command", "atelier.preview"}, {"pose", id}, {"play", true}})) {
            stopPreview();
            view.refresh();
        }
    });
    stopPreview();
    layout->addStretch();
    sync();
}
void AtelierPanel::showTime() {
    const int count = duration(view.fittingMotion);
    QSignalBlocker block(seek);
    seek->setRange(0, qMax(0, count - 1));
    seek->setValue(int(view.fittingFrame));
    fan->setVisible(count > 1 && view.fittingMotion.physics);
    seek->setVisible(count > 1);
    play->setVisible(count > 1);
    progress->setVisible(count > 1);
    progress->setText(QString("%1 / %2").arg(seek->value() + 1).arg(count));
}
void AtelierPanel::stopPreview() {
    play->setChecked(false);
    trial->setCurrentIndex(0);
    view.fittingArm = view.fittingLeg = 0;
    view.fittingMotion = {};
    view.fittingFrame = 0;
    showTime();
}
J AtelierPanel::preview(const J &j) {
    require((!j.contains("pose") || j.value("pose").isString()) &&
                (!j.contains("play") || j.value("play").isBool()),
            "Usa un nombre de pose y un valor booleano para play");
    const auto id = j.value("pose").toString("base");
    const int index = trial->findData(id);
    require(index >= 0, "Prueba de vestimenta desconocida");
    require(motionReady(view.scene) && !view.scene.anatomy.outfit.empty(), "Viste al personaje primero");
    const int arm = armTests.indexOf(id), leg = legTests.indexOf(id);
    Motion motion;
    if (id == "current") {
        motion = view.scene.motion;
        require(duration(motion), "El personaje no tiene un clip activo");
    } else if (id != "base" && arm < 0 && leg < 0) {
        Scene copy = view.scene;
        motionCommand(copy, {{"command", "motion.create"}, {"clip", id == "breeze" ? "idle" : id}});
        motion = copy.motion;
        if (id == "breeze")
            motion.wind = 72;
    }
    if (j.contains("wind")) {
        const int n = j.value("wind").toInt(-1);
        require(duration(motion) && motion.physics && n >= 0 && n <= 100,
                "Usa viento de 0 a 100 en una prueba animada con físicas");
        motion.wind = n;
    }
    const int count = qMax(1, duration(motion));
    const int frame = j.value("frame").toInt(j.contains("frame") ? -1 : 0);
    require(frame >= 0 && frame < count, "Fotograma fuera de la prueba");
    stopPreview();
    trial->setCurrentIndex(index);
    view.fittingMotion = motion;
    wind->setValue(motion.wind);
    if (id == "breeze")
        tabs->setCurrentWidget(simulate->parentWidget());
    sync();
    view.fittingArm = qMax(0, arm);
    view.fittingLeg = qMax(0, leg);
    view.fittingFrame = frame;
    showTime();
    play->setChecked(count > 1 && j.value("play").toBool());
    view.refresh();
    return {{"pose", id}, {"frame", frame}, {"frames", count}};
}
void AtelierPanel::sync() {
    const Scene &s = view.scene;
    const J &p = s.anatomy.outfit;
    bool empty = s.meshes.empty(), ready = nativeBody(s) && currentMaster(s),
         active = ready && !p.isEmpty();
    pattern->setText(active ? QString("Conjunto · %1 piezas").arg(wardrobeEnd(s) - wardrobeStart(s))
                            : "Nuevo conjunto");
    profile->setVisible(empty);
    style->setVisible(ready || empty);
    create->setVisible(ready || empty);
    create->setText(active ? "Reemplazar" : "Vestir");
    tools->setVisible(active);
    status->setVisible(!active);
    status->setText(empty   ? "Elige un cuerpo y un conjunto."
                    : ready ? "Elige un conjunto para este personaje."
                            : "Usa un cuerpo nativo de Anatomy. Si editaste la malla, deshaz el cambio "
                              "para recuperar los controles.");
    if (!active) {
        style->setProperty("worn", {});
        return;
    }
    if (style->property("worn") != p["style"].toString()) {
        style->setProperty("worn", p["style"].toString());
        style->setCurrentIndex(style->findData(p["style"].toString()));
    }
    const bool skirt = p["coat"].toBool();
    const bool mantle = p["cape"].toBool();
    const bool ribbons = !skirt && auroraCut(p) && p["belt"].toBool();
    const bool activeCloth = (skirt || mantle || ribbons) && p["simulate"].toBool();
    simulate->setText(mantle ? "Simular capa" : ribbons ? "Simular tiras de la faja" : "Simular faldón");
    simulate->setEnabled(skirt || mantle || ribbons);
    simulate->setChecked(p["simulate"].toBool());
    materials->setEnabled(activeCloth);
    for (auto [button, preset] : std::as_const(fabrics).asKeyValueRange())
        button->setChecked(std::ranges::all_of(fabricSettings,
                                               [&](auto c) { return p[c.key] == preset.value(c.key); }));
    const auto &clip = view.fittingMotion;
    clothNote->setText(
        !skirt && !mantle && !ribbons ? "Activa Faldón o Capa en Piezas para probar la tela."
        : !activeCloth ? "La tela sigue la pose del personaje."
        : duration(clip) && (!clip.physics || !clip.clothSwing)
            ? "El clip tiene las físicas o el balanceo de tela desactivados."
            : "Prueba Brisa en reposo o Correr y cambia de tejido para comparar la caída.");
    auto syncRow = [&](Adjustment c, bool enable) {
        auto row = rows[c.key];
        QSignalBlocker block(row.slider);
        row.field->setValue(p[c.key].toInt());
        row.slider->setValue(row.field->value());
        row.slider->setEnabled(enable);
        row.field->setEnabled(enable);
    };
    for (auto c : tailoring)
        syncRow(c, QString(c.key) == "jewel"                                 ? p["brooch"].toBool()
                   : QString(c.key) == "folds"                               ? skirt || mantle
                   : QStringList{"length", "flare"}.contains(c.key)          ? skirt
                                                                             : true);
    for (auto c : fabricSettings)
        syncRow(c, activeCloth);
    const bool shaped = skirt && auroraCut(p), panels = panelTrain(p);
    tail->setEnabled(shaped);
    tail->setCurrentIndex(tail->findData(p["tail"].toString()));
    for (auto c : trainSettings)
        syncRow(c, panels);
    trainNote->setText(!skirt    ? "Activa Faldón en Piezas para darle forma."
                       : !shaped ? "Los paneles están disponibles en Aurora y Manto encapuchado."
                       : !panels
                           ? "Elige una espalda con paneles para ajustar puntas, abertura y escalones."
                           : "Cada panel se mueve por separado. Prueba Correr en Tela.");
    capeEnd->setEnabled(mantle);
    capeEnd->setCurrentIndex(capeEnd->findData(p["capeEnd"].toString()));
    for (auto c : capeSettings)
        syncRow(c, mantle);
    capeNote->setText(mantle ? "Los pliegues se ajustan en Corte. Prueba Correr en Tela."
                             : "Activa Capa en Piezas. Ocupa el lugar del faldón.");
    hoodDown->setEnabled(p["hood"].toBool());
    hoodDown->setChecked(p["hoodDown"].toBool());
    for (QString key : pieces)
        items[key]->setChecked(p[key].toBool());
    for (QString key : dyes) {
        QColor c(p[key].toString());
        QPixmap swatch(29, 15);
        swatch.fill(c);
        colors[key]->setIcon(QIcon(swatch));
        colors[key]->setIconSize(swatch.size());
        colors[key]->setText(c.name().toUpper());
    }
}
} // namespace deylam
