#include "animation/motionpanel.h"
#include "animation/motion.h"
#include "animation/cliptime.h"
#include "animation/locomotion.h"
#include "animation/clipshelf.h"
#include "animation/motiontrack.h"
#include "ui/symbol.h"
#include "animation/curveeditor.h"
#include "animation/layerpanel.h"
#include "animation/qualitydialog.h"
#include "animation/rigpanel.h"
#include <QtWidgets>
namespace deylam {
QFormLayout *MotionPanel::options(QVBoxLayout *layout, const QString &label, const QString &name) {
    auto *button = new QPushButton(label);
    button->setCheckable(true);
    button->setObjectName(name);
    layout->addWidget(button);
    auto *group = new QWidget;
    layout->addWidget(group);
    group->hide();
    connect(button, &QPushButton::toggled, group, &QWidget::setVisible);
    auto *form = new QFormLayout(group);
    form->setContentsMargins(2, 0, 2, 2);
    return form;
}
QSpinBox *MotionPanel::amount(QFormLayout *form, const QString &key, const QString &label,
                              const QString &hint) {
    auto *spin = new QSpinBox;
    spin->setObjectName(key);
    spin->setToolTip(hint);
    spin->setRange(0, 100);
    spin->setSuffix(" %");
    spin->setSingleStep(5);
    spin->setKeyboardTracking(false);
    form->addRow(label, spin);
    connect(spin, &QSpinBox::valueChanged, this, [this, key](int value) {
        play(false);
        if (!dispatch({{"command", "motion.set"}, {"values", J{{key, value}}}}))
            sync();
    });
    amounts.insert(key, spin);
    return spin;
}
namespace {
QString searchKey(QString s) {
    s = s.normalized(QString::NormalizationForm_D).toCaseFolded();
    static const QRegularExpression marks("\\p{M}+");
    return s.remove(marks).replace('_', ' ').replace('-', ' ').replace(QChar(0xb7), ' ').simplified();
}
QString clipGroup(const QString &name, const Motion &motion) {
    const auto words = searchKey(name).split(' ');
    auto has = [&](QStringList terms) {
        return std::ranges::any_of(terms, [&](const QString &term) { return words.contains(term); });
    };
    if (has({"tela", "cloth", "brisa", "viento"}))
        return "Tela";
    if (has({"cast", "magia", "spell", "hechizo", "ataque", "combat", "combate"}))
        return "Magia y combate";
    if (has({"manos", "mano", "hand", "gesto", "gestos", "saludo"}))
        return "Gestos";
    if (motion.clip == "capture")
        return "Capturas";
    if (motion.clip == "walk" || motion.clip == "run" || has({"sprint", "salto", "jump", "vuelo"}))
        return "Movimiento";
    if (motion.clip == "idle" || motion.clip == "rest")
        return "Reposo y poses";
    return "Otros";
}
} // namespace

void MotionPanel::filterLibrary() {
    const auto &s = view.scene;
    const auto needle = searchKey(search->text());
    const bool filtered = category->currentIndex() > 0 || !needle.isEmpty();
    const bool ready = motionReady(s), unsaved = ready && duration(s.motion) && s.clipName.isEmpty();
    const auto seconds = [](const Motion &clip) { return QString::number(double(duration(clip)) / motionFps, 'f', 1) + " s"; };
    QList<ClipShelf::Card> cards;
    if (unsaved && !filtered)
        cards << ClipShelf::Card{"", "Sin guardar", seconds(s.motion), "Pulsa Guardar… para conservar esta animación en el proyecto"};
    bool shown = false;
    for (auto it = s.clips.cbegin(); ready && it != s.clips.cend(); ++it) {
        const auto &name = it.key();
        const auto &clip = name == s.clipName ? s.motion : it.value();
        const auto group = clipGroup(name, clip);
        if (category->currentIndex() > 0 && category->currentText() != group)
            continue;
        if (!searchKey(name + " " + group + " " + clip.clip).contains(needle))
            continue;
        shown |= name == s.clipName;
        cards << ClipShelf::Card{name, name, seconds(clip),
                                 name + " · " + group + " · " + QString::number(duration(clip)) + " fotogramas"};
    }
    shelf->show(cards, s.clipName, filtered ? "Sin coincidencias" : "Aquí aparecen las animaciones del proyecto");
    shelf->setEnabled(ready);
    forget->setEnabled(shown && !s.clipName.isEmpty());
}
void MotionPanel::recall(const QString &name) {
    if (name == view.scene.clipName)
        return;
    play(false);
    if (name.isEmpty() || !keepWork() || !dispatch({{"command", "motion.recall"}, {"name", name}}))
        sync();
}
bool MotionPanel::storeClip() {
    play(false);
    bool ok = false;
    const auto name = QInputDialog::getText(this, "Guardar animación", "Nombre de la animación", QLineEdit::Normal,
                                            view.scene.clipName, &ok);
    return ok && dispatch({{"command", "motion.store"}, {"name", name}});
}
bool MotionPanel::keepWork() {
    const auto &m = view.scene.motion;
    if (!view.scene.clipName.isEmpty() || !duration(m) || (m.keys.empty() && m.ik.empty() && m.clip != "capture" && !m.layer.source))
        return true;
    QMessageBox box(QMessageBox::NoIcon, "Animación sin guardar", "¿Guardar la animación actual en el proyecto?",
                    QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
    box.setObjectName("keepClip");
    box.button(QMessageBox::Save)->setText("Guardar…");
    box.button(QMessageBox::Discard)->setText("Descartar");
    box.button(QMessageBox::Cancel)->setText("Cancelar");
    box.setDefaultButton(QMessageBox::Save);
    const int answer = box.exec();
    return answer == QMessageBox::Discard || (answer == QMessageBox::Save && storeClip());
}
MotionPanel::MotionPanel(View &v, std::function<bool(J)> fn) : view(v), dispatch(std::move(fn)) {
    setObjectName("motion");
    auto *box = new QVBoxLayout(this);
    box->setContentsMargins(6, 6, 6, 6);
    auto *browser = new QWidget;
    browser->setObjectName("clipBrowser");
    box->addWidget(browser);
    auto *clipsLayout = new QVBoxLayout(browser);
    clipsLayout->setContentsMargins(0, 0, 0, 0);
    status = new QLabel;
    status->setWordWrap(true);
    clipsLayout->addWidget(status);
    auto *row = new QHBoxLayout;
    clipsLayout->addLayout(row);
    search = new QLineEdit;
    search->setObjectName("clipSearch");
    search->setPlaceholderText("Buscar animación…");
    search->setClearButtonEnabled(true);
    category = new QComboBox;
    category->setObjectName("clipCategory");
    category->addItems({"Todas las categorías", "Movimiento", "Reposo y poses", "Magia y combate",
                        "Gestos", "Tela", "Capturas", "Otros"});
    clipsLayout->addWidget(search);
    clipsLayout->addWidget(category);
    connect(search, &QLineEdit::textChanged, this, &MotionPanel::filterLibrary);
    connect(category, &QComboBox::currentIndexChanged, this, &MotionPanel::filterLibrary);
    pictures = new ClipPictures;
    pictures->setParent(this);
    shelf = new ClipShelf(*pictures);
    clipsLayout->addWidget(shelf, 1);
    shelf->choose = [this](const QString &name) { recall(name); };
    shelf->remove = [this](const QString &name) { dispatch({{"command", "motion.forget"}, {"name", name}}); };
    pictures->ready = [this](const QString &name) {
        shelf->viewport()->update();
        if (name == view.scene.clipName)
            track->setFilm(pictures->frames(name));
    };
    store = new QPushButton("Guardar…");
    store->setObjectName("storeClip");
    store->setToolTip("Guarda la animación actual con un nombre dentro del proyecto.");
    forget = new QPushButton("Quitar");
    forget->setObjectName("forgetClip");
    forget->setToolTip("Retira de la lista la animación elegida y la deja en pantalla sin nombre. Se puede deshacer.");
    auto *saved = new QHBoxLayout;
    clipsLayout->addLayout(saved);
    saved->addWidget(store);
    saved->addWidget(forget);
    connect(store, &QPushButton::clicked, this, [this] { storeClip(); });
    connect(forget, &QPushButton::clicked, this,
            [this] { dispatch({{"command", "motion.forget"}, {"name", view.scene.clipName}}); });
    create = new QPushButton("Nueva");
    create->setIcon(toolIcon("M12 5V19M5 12H19", "#102037", "#102037"));
    create->setProperty("primary", true);
    create->setObjectName("createClip");
    create->setToolTip("Empieza una animación desde la pose base. Se puede deshacer.");
    connect(create, &QPushButton::clicked, this, [this] {
        play(false);
        if (keepWork())
            dispatch({{"command", "motion.create"}, {"clip", "rest"}});
    });
    importTake = new QPushButton("Importar BVH…");
    importTake->setObjectName("importBvh");
    importTake->setToolTip("Adapta una captura de movimiento al esqueleto del personaje.");
    row->addWidget(create, 1);
    row->addWidget(importTake, 1);
    connect(importTake, &QPushButton::clicked, this, [this] {
        play(false);
        if (!keepWork())
            return;
        auto path = QFileDialog::getOpenFileName(this, "Captura de movimiento", {}, "Biovision (*.bvh *.BVH)");
        if (path.isEmpty())
            return;
        QDialog dialog(this);
        dialog.setWindowTitle("Adaptar captura al esqueleto");
        QFormLayout form(&dialog);
        auto *title = new QLabel(QFileInfo(path).fileName());
        title->setTextFormat(Qt::PlainText);
        form.addRow(title);
        auto *up = new QComboBox;
        up->addItems({"Y", "Z"});
        form.addRow("Eje vertical", up);
        auto *first = new QSpinBox;
        first->setRange(0, 99999);
        auto *last = new QSpinBox;
        last->setRange(-1, 99999);
        last->setSpecialValueText("Hasta el final");
        last->setValue(-1);
        form.addRow("Primer cuadro de origen", first);
        form.addRow("Último cuadro de origen", last);
        auto *stay = new QCheckBox("Mantener en el sitio");
        stay->setChecked(true);
        form.addRow(stay);
        form.addRow(new QLabel("El tramo reemplaza el clip activo. Se puede deshacer.\n"
                                "Hasta 600 cuadros a 30 fps. El primer cuadro es el 0."));
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        form.addRow(buttons);
        if (dialog.exec() != QDialog::Accepted)
            return;
        J op{{"command","motion.import"}, {"path",path}, {"first",first->value()},
             {"up",up->currentText()}, {"inPlace",stay->isChecked()}};
        if (last->value() >= 0)
            op["last"] = last->value();
        dispatch(op);
    });
    inPlace = new QCheckBox("Captura en el sitio");
    inPlace->setObjectName("captureInPlace");
    inPlace->setToolTip("Conserva el movimiento vertical y oculta el recorrido horizontal de la pelvis.");
    clipsLayout->addWidget(inPlace);
    connect(inPlace, &QCheckBox::clicked, this, [this](bool on) {
        if (!dispatch({{"command","motion.set"},{"values",J{{"inPlace",on}}}}))
            sync();
    });
    controls = new QWidget;
    box->addWidget(controls);
    auto *layout = new QVBoxLayout(controls);
    layout->setContentsMargins(0, 0, 0, 0);
    sheet = new QWidget(controls);
    sheet->setObjectName("motionSheet");
    auto *strip = new QVBoxLayout(sheet);
    strip->setContentsMargins(5, 4, 5, 4);
    strip->setSpacing(4);
    auto *transport = new QHBoxLayout;
    strip->addLayout(transport);
    auto transportButton = [&](const QIcon &icon, const QString &name, const QString &label) {
        auto *button = new QPushButton(icon, {});
        button->setObjectName(name);
        button->setAccessibleName(label);
        button->setToolTip(label);
        button->setProperty("transport", true);
        return button;
    };
    auto *home = transportButton(toolIcon("M5 5V19M12 6L6 12L12 18M19 6L13 12L19 18"), "firstFrame", "Primer fotograma");
    auto *finish = transportButton(toolIcon("M19 5V19M12 6L18 12L12 18M5 6L11 12L5 18"), "lastFrame", "Último fotograma");
    playback = transportButton(sheet->style()->standardIcon(QStyle::SP_MediaPlay), "play", "Reproducir");
    playback->setToolTip("Reproducir · Espacio en el visor");
    frame = new QSpinBox;
    frame->setObjectName("frame");
    frame->setKeyboardTracking(false);
    previous = transportButton(sheet->style()->standardIcon(QStyle::SP_MediaSkipBackward), "previousKey", "Clave anterior");
    next = transportButton(sheet->style()->standardIcon(QStyle::SP_MediaSkipForward), "nextKey", "Clave siguiente");
    clock = new QLabel;
    clock->setObjectName("clipClock");
    clock->setToolTip("Tiempo actual y duración");
    speed = new QComboBox;
    speed->setObjectName("playSpeed");
    for (double rate : {.25, .5, 1., 1.5, 2.})
        speed->addItem(QString::number(rate) + "×", rate);
    speed->setCurrentIndex(2);
    speed->setToolTip("Velocidad del visor. La exportación mantiene el tiempo del clip.");
    loop = new QCheckBox("Bucle");
    loop->setObjectName("playLoop");
    loop->setChecked(true);
    allKeys = new QCheckBox("Todos los huesos");
    allKeys->setObjectName("allKeys");
    allKeys->setChecked(true);
    allKeys->setToolTip(
        "Navegar, copiar y mover todas las claves del fotograma o solo las del hueso seleccionado");
    for (auto *button : {home, previous, playback, next, finish})
        transport->addWidget(button);
    transport->addSpacing(8);
    transport->addWidget(frame);
    transport->addWidget(clock);
    transport->addWidget(speed);
    transport->addWidget(loop);
    transport->addWidget(allKeys);
    transport->addStretch();
    curves = new QPushButton("Curvas FK");
    curves->setObjectName("showCurves");
    curves->setCheckable(true);
    zoomOut = transportButton(toolIcon("M5 12H19"), "zoomOut", "Alejar · Ctrl + rueda");
    zoomFit = transportButton(toolIcon("M4 5V19M20 5V19M7 12H17M10 9L7 12L10 15M14 9L17 12L14 15"), "zoomFit", "Ver el clip completo");
    zoomIn = transportButton(toolIcon("M12 5V19M5 12H19"), "zoomIn", "Acercar · Ctrl + rueda");
    for (auto *button : {zoomOut, zoomFit, zoomIn})
        transport->addWidget(button);
    transport->addWidget(curves);
    track = new MotionTrack;
    connect(zoomOut, &QPushButton::clicked, this, [this] { track->zoom(1.5); });
    connect(zoomFit, &QPushButton::clicked, this, [this] { track->zoom(0); });
    connect(zoomIn, &QPushButton::clicked, this, [this] { track->zoom(1 / 1.5); });
    connect(home, &QPushButton::clicked, this, [this] { track->setValue(0); });
    connect(finish, &QPushButton::clicked, this, [this] { track->setValue(track->maximum()); });
    track->pick = [this](int joint) {
        if (view.ikMode || !bone->isEnabled())
            return;
        bone->setCurrentIndex(joint);
        bone->activated(joint);
    };
    strip->addWidget(track, 1);
    graph = new CurveEditor(view.scene.motion, dispatch, [this] { play(false); });
    strip->addWidget(graph, 1);
    graph->hide();
    connect(curves, &QPushButton::clicked, this, [this] {
        play(false);
        refreshTrack();
    });
    track->pause = [this] { play(false); };
    track->transfer = [this](int from, int to, bool all, bool copy) {
        J op{{"command", "motion.transfer"}, {"from", from}, {"to", to}, {"copy", copy}};
        if (!all) {
            op["bone"] = view.ikMode ? boneNames[effectors[view.effector]] : bone->currentText();
            op["layer"] = view.ikMode ? "ik" : "fk";
        }
        if (dispatch(op))
            target->setValue(from);
    };
    connect(previous, &QPushButton::clicked, this,
            [this] { track->setValue(track->adjacent(allKeys->isChecked(), false)); });
    connect(next, &QPushButton::clicked, this,
            [this] { track->setValue(track->adjacent(allKeys->isChecked(), true)); });
    connect(allKeys, &QCheckBox::toggled, this, [this] { updateActions(); });
    connect(speed, &QComboBox::currentIndexChanged, this, [this] {
        if (timer.isActive()) {
            start = view.scene.motion.frame + view.motionFraction;
            elapsed.restart();
        }
    });
    view.togglePlay = [this] { play(!timer.isActive()); };
    connect(playback, &QPushButton::clicked, this, [this] { view.togglePlay(); });
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer, &QTimer::timeout, this, [this] {
        auto &m = view.scene.motion;
        if (!view.motionMode || !duration(m)) {
            play(false);
            return;
        }
        const double pos =
            start + elapsed.nsecsElapsed() * 1e-9 * motionFps * speed->currentData().toDouble();
        const int count = duration(m);
        if (!loop->isChecked() && pos >= count - 1) {
            m.frame = count - 1;
            play(false);
            timeline();
        } else {
            const double cursor = std::fmod(pos, count);
            const int index = int(cursor);
            view.motionFraction = float(cursor - index);
            if (index != m.frame) {
                m.frame = index;
                timeline();
            }
        }
        view.updatePose();
    });
    auto seek = [this](int value) {
        play(false);
        dispatch({{"command", "motion.seek"}, {"frame", value}});
    };
    connect(track, &QSlider::valueChanged, this, seek);
    connect(frame, &QSpinBox::valueChanged, this, seek);
    auto *review = new QPushButton("Revisar animación…");
    review->setObjectName("reviewMotion");
    layout->addWidget(review);
    connect(review, &QPushButton::clicked, this, [this] {
        play(false);
        const auto action = reviewMotion(this, view.scene);
        if (!action.empty())
            dispatch(action);
    });
    auto *timing = new QFormLayout;
    layout->addLayout(timing);
    curve = new QComboBox;
    curve->setObjectName("motionCurve");
    curve->addItem("Suave", "smooth");
    curve->addItem("Fluida", "flow");
    curve->addItem("Lineal", "linear");
    curve->setToolTip(
        "Suave frena en cada clave. Fluida enlaza giros. Lineal mantiene la velocidad entre claves.");
    timing->addRow("Curva", curve);
    connect(curve, &QComboBox::activated, this, [this] {
        if (!dispatch({{"command", "motion.set"},
                       {"values", J{{"interpolation", curve->currentData().toString()}}}}))
            sync();
    });
    length = new QSpinBox;
    length->setObjectName("clipFrames");
    length->setRange(12, 600);
    length->setKeyboardTracking(false);
    timing->addRow("Fotogramas", length);
    connect(length, &QSpinBox::valueChanged, this, [this](int count) {
        if (!dispatch({{"command", "motion.set"}, {"values", J{{"frames", count}}}}))
            sync();
    });
    layers = new LayerPanel(dispatch, [this] { play(false); });
    layout->addWidget(layers);
    gait = new QGroupBox("Apoyos y avance");
    layout->addWidget(gait);
    auto *floor = new QVBoxLayout(gait);
    floor->setContentsMargins(8, 6, 8, 6);
    auto movement = [this, floor](QString text, QString key, QString hint) {
        auto *box = new QCheckBox(text);
        box->setObjectName(key);
        box->setToolTip(hint);
        floor->addWidget(box);
        connect(box, &QCheckBox::toggled, this, [this, key](bool on) {
            if (!dispatch({{"command", "motion.set"}, {"values", J{{key, on}}}}))
                sync();
        });
        return box;
    };
    footLock = movement("Fijar pies con IK", "footLock",
                        "Estabiliza los apoyos sobre el suelo. Las pistas IK manuales tienen prioridad.");
    rootMotion = movement("Exportar avance en GLB", "rootMotion",
                          "El visor sigue al personaje. El GLB avanza por el eje Z durante todo el ciclo.");
    contacts = new QCheckBox("Huellas y deslizamiento");
    contacts->setObjectName("contacts");
    contacts->setToolTip("Activa el contacto con el suelo en Anatomía del rig o fija los pies.");
    floor->addWidget(contacts);
    connect(contacts, &QCheckBox::toggled, this, [this](bool on) {
        view.showContacts = on;
        view.refresh();
    });
    volume = new QCheckBox("Conservar volumen");
    volume->setObjectName("preserveVolume");
    volume->setToolTip("Reparte el giro de hombros, codos, muñecas, rodillas y tobillos. Se guarda en "
                       "el clip y el GLB.");
    layout->addWidget(volume);
    connect(volume, &QCheckBox::clicked, this, [this](bool on) {
        if (!dispatch({{"command", "motion.set"}, {"values", J{{"preserveVolume", on}}}}))
            sync();
    });
    dual = new QSpinBox;
    dual->setObjectName("dualQuaternion");
    dual->setRange(0, 100);
    dual->setKeyboardTracking(false);
    dual->setPrefix("Mezcla dual  ");
    dual->setSuffix(" %");
    dual->setToolTip("0 % lineal. 100 % cuaterniones duales. El GLB estándar usa pesos lineales.");
    layout->addWidget(dual);
    connect(dual, &QSpinBox::valueChanged, this, [this](int amount) {
        if (!dispatch({{"command", "motion.set"}, {"values", J{{"dualQuaternion", amount}}}}))
            sync();
    });
    auto *weightForm = options(layout, "Peso e inercia", "bodyDynamics");
    amount(weightForm, "inertia", "Inercia", "Suaviza la trayectoria de la pelvis y el balanceo del torso.");
    amount(weightForm, "weightShift", "Transferencia", "Desplaza el peso hacia el pie de apoyo con el suelo activo.");
    amount(weightForm, "gazeStability", "Mirada", "Reparte la estabilización entre la cabeza y el cuello.");
    auto *style = options(layout, "Movimiento anime", "motionStyle");
    auto *presets = new QComboBox;
    presets->setObjectName("stylePreset");
    presets->addItem("Elegir intensidad…", -1);
    presets->addItem("Original", 0);
    presets->addItem("Sutil · 30 %", 30);
    presets->addItem("Acción · 60 %", 60);
    presets->addItem("Heroica · 90 %", 90);
    style->addRow(presets);
    connect(presets, &QComboBox::activated, this, [this, presets] {
        const int total = presets->currentData().toInt();
        if (total >= 0)
            amounts["anime"]->setValue(total);
        presets->setCurrentIndex(0);
    });
    amount(style, "anime", "Intensidad", "Cero recupera la interpretación original.");
    amount(style, "silhouette", "Silueta", "Separa los brazos y acentúa la fase libre de la carrera.");
    amount(style, "anticipation", "Anticipación", "El torso y los brazos inician antes el gesto.");
    amount(style, "overlap", "Desfase", "Los antebrazos y las manos siguen al hombro con retraso.");
    auto *shapeForm = options(layout, "Correctores por pose", "showCorrectives");
    constexpr std::array labels{"Hombros", "Codos", "Rodillas", "Caderas", "Dedos del pie"};
    static_assert(labels.size() == correctiveRegions.size());
    for (size_t i = 0; i < labels.size(); ++i)
        amount(shapeForm, correctiveRegions[i], labels[i], "Intensidad del corrector por pose");
    strain = new QCheckBox("Mapa de deformación");
    strain->setObjectName("strainMap");
    strain->setToolTip("Cambio de área por triángulo respecto al reposo. El color se intensifica entre "
                       "el 10 y el 50 %.\nLa tabla estima el porcentaje de triángulos de cada "
                       "zona que cambia de área más del 30 %.");
    layout->addWidget(strain);
    auto *legend = new QLabel("<span style='color:#59caff'>● Compresión</span> · <span "
                              "style='color:#ff9067'>● Estiramiento</span>");
    legend->setObjectName("comparisonLegend");
    legend->setWordWrap(true);
    layout->addWidget(legend);
    legend->setVisible(false);
    connect(strain, &QCheckBox::toggled, legend, &QLabel::setVisible);
    connect(strain, &QCheckBox::toggled, this, [this](bool on) {
        view.showStrain = on;
        view.refresh(false);
    });
    bones = new QCheckBox("Mostrar esqueleto");
    bones->setObjectName("bones");
    bones->setToolTip("Haz clic sobre una articulación para editarla");
    layout->addWidget(bones);
    connect(bones, &QCheckBox::clicked, this, [this](bool show) {
        view.showBones = show;
        view.changed();
    });
    anatomyRig = new RigPanel(view, dispatch);
    layout->addWidget(anatomyRig);
    auto *tabs = new QTabWidget;
    layout->addWidget(tabs);
    auto *pose = new QWidget;
    pose->setObjectName("motionTab");
    tabs->setObjectName("motionTabs");
    tabs->addTab(pose, "FK");
    auto *keybox = new QVBoxLayout(pose);
    keybox->setContentsMargins(4, 6, 4, 6);
    bone = new QComboBox;
    bone->addItems(boneNames);
    for (int first : {0, 5})
        for (int i = 0; i < 3; ++i)
            bone->setItemData(fingerJoint(first, i),
                              QStringList{"CMC · Base del pulgar", "MCP · Nudillo del pulgar",
                                          "IP · Última falange"}[i],
                              Qt::ToolTipRole);
    for (int d = 0; d < 10; d++) {
        for (int k = 0; k < toeSegments(d); k++)
            bone->setItemData(toeJoint(d, k),
                              QString("Pie %1 · dedo %2 · falange %3")
                                  .arg(d < 5 ? "izquierdo" : "derecho")
                                  .arg(d % 5 + 1)
                                  .arg(k + 1),
                              Qt::ToolTipRole);
    }
    bone->setItemData(HeelL, "Talón izquierdo · calcáneo", Qt::ToolTipRole);
    bone->setItemData(HeelR, "Talón derecho · calcáneo", Qt::ToolTipRole);
    bone->setObjectName("joint");
    bone->setCurrentIndex(view.selectedBone);
    keybox->addWidget(bone);
    auto *rings = new QCheckBox("Anillos de giro FK");
    rings->setObjectName("fkRings");
    rings->setToolTip(
        "Arrastra un anillo para guardar el giro local. X rojo, Y verde, Z azul. Esc cancela.");
    keybox->addWidget(rings);
    connect(rings, &QCheckBox::clicked, this, [this](bool on) {
        play(false);
        view.fkHandles = on;
        if (on)
            view.showBones = true;
        view.changed();
    });
    connect(bone, &QComboBox::activated, this, [this](int index) {
        play(false);
        view.selectedBone = index;
        anatomyRig->sync();
        track->setKeys(view.scene.motion, index);
        timeline();
        view.refresh(false);
    });
    for (int i = 0; i < 3; i++) {
        auto *row = new QHBoxLayout;
        keybox->addLayout(row);
        const auto axis = QString("XYZ").mid(i, 1);
        row->addWidget(new QLabel(axis));
        rotation[i] = new QSlider(Qt::Horizontal);
        rotation[i]->setObjectName("rotation" + axis);
        rotation[i]->setRange(-120, 120);
        angle[i] = new QSpinBox;
        angle[i]->setRange(-120, 120);
        angle[i]->setSuffix("°");
        angle[i]->setButtonSymbols(QSpinBox::NoButtons);
        row->addWidget(rotation[i], 1);
        row->addWidget(angle[i]);
        connect(rotation[i], &QSlider::valueChanged, angle[i], &QSpinBox::setValue);
        connect(angle[i], &QSpinBox::valueChanged, this, [this, i](int value) {
            rotation[i]->setValue(value);
            preview();
        });
    }
    cancelPreview = new QPushButton("Descartar vista previa");
    cancelPreview->setObjectName("cancelPosePreview");
    cancelPreview->setEnabled(false);
    keybox->addWidget(cancelPreview);
    connect(cancelPreview, &QPushButton::clicked, this, [this] { timeline(); });
    auto *actions = new QHBoxLayout;
    keybox->addLayout(actions);
    auto *add = new QPushButton("Guardar clave");
    remove = new QPushButton("Quitar");
    actions->addWidget(add);
    actions->addWidget(remove);
    keys = new QLabel;
    keys->setWordWrap(true);
    keybox->addWidget(keys);
    auto *destination = new QHBoxLayout;
    keybox->addLayout(destination);
    destination->addWidget(new QLabel("Destino"));
    target = new QSpinBox;
    target->setObjectName("targetFrame");
    target->setValue(15);
    destination->addWidget(target, 1);
    auto *transfer = new QHBoxLayout;
    keybox->addLayout(transfer);
    for (bool copy : {false, true}) {
        auto *button = new QPushButton(copy ? "Copiar" : "Mover");
        button->setObjectName(copy ? "copyKey" : "moveKey");
        (copy ? copyKey : moveKey) = button;
        transfer->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, copy] {
            track->transfer(frame->value(), target->value(), allKeys->isChecked(), copy);
        });
    }
    connect(target, &QSpinBox::valueChanged, this, [this] { updateActions(); });
    connect(add, &QPushButton::clicked, this, [this] {
        dispatch({{"command", "motion.key"},
                  {"bone", bone->currentText()},
                  {"frame", frame->value()},
                  {"rotation", A{angle[0]->value(), angle[1]->value(), angle[2]->value()}}});
    });
    connect(remove, &QPushButton::clicked, this, [this] {
        dispatch(
            {{"command", "motion.remove"}, {"bone", bone->currentText()}, {"frame", frame->value()}});
    });
    auto *ik = new QWidget;
    ik->setObjectName("motionTab");
    tabs->addTab(ik, "IK");
    auto *ikbox = new QVBoxLayout(ik);
    ikbox->setContentsMargins(4, 6, 4, 6);
    limb = new QComboBox;
    limb->setObjectName("ikLimb");
    limb->addItems({"Mano izquierda", "Mano derecha", "Pie izquierdo", "Pie derecho"});
    ikbox->addWidget(limb);
    auto *influence = new QFormLayout;
    weight = new QSpinBox;
    weight->setObjectName("ikWeight");
    weight->setRange(0, 100);
    weight->setSuffix(" %");
    weight->setToolTip("0 % devuelve el control a las claves FK. 100 % sigue el objetivo.");
    influence->addRow("Influencia IK", weight);
    ikbox->addLayout(influence);
    ikState = new QLabel;
    ikbox->addWidget(ikState);
    auto *apply = new QPushButton("Guardar IK");
    apply->setObjectName("keyIK");
    removeIK = new QPushButton("Quitar IK");
    removeIK->setObjectName("removeIK");
    auto *edit = new QHBoxLayout;
    edit->addWidget(apply);
    edit->addWidget(removeIK);
    ikbox->addLayout(edit);
    auto *snap = new QPushButton("Ajustar a la pose FK");
    snap->setToolTip("Crea una clave IK en la posición FK de este fotograma.");
    ikbox->addWidget(snap);
    auto *hint = new QLabel("Arrastra el círculo para mover la mano o el pie y el rombo para dirigir el "
                            "codo o la rodilla. X, Y o Z fijan el eje. Esc cancela.");
    hint->setWordWrap(true);
    ikbox->addWidget(hint);
    ikbox->addStretch();
    connect(apply, &QPushButton::clicked, this, [this] { saveIK(false); });
    connect(snap, &QPushButton::clicked, this, [this] { saveIK(true); });
    connect(removeIK, &QPushButton::clicked, this, [this] {
        dispatch({{"command", "motion.removeIK"},
                  {"frame", view.scene.motion.frame},
                  {"bone", boneNames[effectors[view.effector]]}});
    });
    connect(limb, &QComboBox::activated, this, [this](int index) {
        play(false);
        view.effector = index;
        view.selectedBone = effectors[index];
        view.showBones = true;
        view.changed();
    });
    view.pauseRig = [this] { play(false); };
    view.keyRig = [this](J op) {
        if (!dispatch(op))
            sync();
    };
    view.fkHandles = false;
    auto gestureTab = [&](bool feet) {
        auto *tab = new QWidget;
        tab->setObjectName("motionTab");
        tabs->addTab(tab, feet ? "Pies" : "Manos");
        auto *form = new QFormLayout(tab);
        form->setContentsMargins(4, 6, 4, 6);
        auto *side = new QComboBox;
        side->setObjectName(feet ? "footGestureSide" : "gestureSide");
        side->addItem(feet ? "Derecho" : "Derecha", "right");
        side->addItem(feet ? "Izquierdo" : "Izquierda", "left");
        side->addItem(feet ? "Ambos" : "Ambas", "both");
        form->addRow(feet ? "Pie" : "Mano", side);
        auto *gesture = new QComboBox;
        gesture->setObjectName(feet ? "footGesture" : "gesture");
        if (feet) {
            for (int i = 1; i < footGestures.size(); i++)
                gesture->addItem(footGestureLabels.at(i), footGestures.at(i));
        } else {
            gesture->addItem("Pinza", "pinch");
            gesture->addItem("Oposición", "opposition");
            gesture->addItem("Agarre", "grip");
            gesture->addItem("Abrir dedos", "spread");
        }
        gesture->addItem("Reposo", "normal");
        form->addRow("Gesto", gesture);
        auto *amount = new QSpinBox;
        amount->setRange(0, 100);
        amount->setSuffix(" %");
        amount->setValue(100);
        form->addRow("Intensidad", amount);
        auto *save = new QPushButton("Guardar gesto en este fotograma");
        save->setObjectName(feet ? "keyFootGesture" : "keyGesture");
        form->addRow(save);
        auto *help = new QLabel(
            feet ? "El talón y los dedos se animan por separado. Reposo restablece ambos y conserva el "
                   "tobillo."
                 : "Reemplaza las claves de los cinco dedos en este fotograma. Conserva la muñeca.");
        help->setWordWrap(true);
        form->addRow(help);
        connect(save, &QPushButton::clicked, this, [this, feet, side, gesture, amount] {
            play(false);
            dispatch({{"command", feet ? "motion.footPose" : "motion.handPose"},
                      {"side", side->currentData().toString()},
                      {"pose", gesture->currentData().toString()},
                      {"strength", amount->value()},
                      {"frame", frame->value()}});
        });
        return save;
    };
    savePose = gestureTab(false);
    saveFoot = gestureTab(true);
    auto *spring = new QWidget;
    spring->setObjectName("motionTab");
    tabs->addTab(spring, "Física");
    auto *form = new QFormLayout(spring);
    physics = new QCheckBox("Cabello y faldón");
    form->addRow(physics);
    connect(physics, &QCheckBox::clicked, this,
            [this](bool on) { dispatch({{"command", "motion.set"}, {"values", J{{"physics", on}}}}); });
    auto number = [&](QString label, QString key) {
        auto *n = new QSpinBox;
        n->setRange(0, 100);
        n->setKeyboardTracking(false);
        form->addRow(label, n);
        connect(n, &QSpinBox::valueChanged, this, [this, key](int value) {
            dispatch({{"command", "motion.set"}, {"values", J{{key, value}}}});
        });
        return n;
    };
    wind = number("Viento", "wind");
    damping = number("Amortiguación", "damping");
    dynamics = new QCheckBox("Usar aceleración del cuerpo");
    dynamics->setObjectName("secondaryDynamics");
    dynamics->setToolTip("Hasta 24 cadenas articuladas responden al movimiento, la gravedad y el viento.");
    form->addRow(dynamics);
    connect(dynamics, &QCheckBox::clicked, this, [this](bool on) {
        if (!dispatch({{"command", "motion.set"}, {"values", J{{"secondaryDynamics", on}}}}))
            sync();
    });
    amount(form, "hairSwing", "Cabello", "Movimiento adicional en las puntas. Cero conserva las claves.");
    amount(form, "clothSwing", "Tela", "Afecta al faldón o a las tiras de la faja en las prendas compatibles.");
    amount(form, "stiffness", "Rigidez", "Con más rigidez el material tarda menos en seguir el cuerpo.");
    auto *fit = new QPushButton("Encuadrar cuerpo");
    layout->addWidget(fit);
    connect(fit, &QPushButton::clicked, this,
            [this] { dispatch({{"command", "celestial.frame"}, {"region", "full"}}); });
    auto *save = new QPushButton("Exportar GLB animado…");
    save->setObjectName("exportMotion");
    layout->addWidget(save);
    connect(save, &QPushButton::clicked, this, [this] {
        play(false);
        const auto &s = view.scene;
        const int count = s.clips.size() + (s.clipName.isEmpty() ? 1 : 0);
        bool all = false;
        if (count > 1) {
            QMessageBox box(QMessageBox::NoIcon, "Exportar GLB animado", "¿Qué animaciones quieres exportar?",
                            QMessageBox::Cancel, this);
            box.setObjectName("exportClips");
            box.setInformativeText("Todas comparten un esqueleto y viajan en un solo archivo.");
            auto *every = box.addButton(QString("Todas (%1)").arg(count), QMessageBox::AcceptRole);
            every->setObjectName("exportAllClips");
            auto *current = box.addButton("Solo la actual", QMessageBox::ActionRole);
            box.button(QMessageBox::Cancel)->setText("Cancelar");
            box.setDefaultButton(every);
            box.exec();
            all = box.clickedButton() == every;
            if (!all && box.clickedButton() != current)
                return;
        }
        auto path = QFileDialog::getSaveFileName(
            this, "Exportar animación", (s.clipName.isEmpty() ? s.motion.clip : s.clipName) + ".glb", "GLB (*.glb)");
        if (path.isEmpty())
            return;
        if (!path.endsWith(".glb", Qt::CaseInsensitive))
            path += ".glb";
        J command{{"command", "motion.export"}, {"path", path}};
        if (all)
            command["allClips"] = true;
        dispatch(command);
    });
    connect(tabs, &QTabWidget::currentChanged, this, [this, tabs, ik, pose, rings] {
        play(false);
        view.ikMode = tabs->currentWidget() == ik;
        view.fkHandles = tabs->currentWidget() == pose && rings->isChecked();
        if (view.ikMode) {
            for (int i = 0; i < 4; ++i)
                if (view.selectedBone >= effectors[i] - 2 && view.selectedBone <= effectors[i])
                    view.effector = i;
            view.selectedBone = effectors[view.effector];
        }
        if (view.ikMode || view.fkHandles)
            view.showBones = true;
        sync();
        view.refresh(false);
    });
    box->addStretch();
    sync();
}
void MotionPanel::saveIK(bool match) {
    play(false);
    auto m = view.scene.motion;
    const int end = effectors[view.effector];
    IKKey goal;
    if (!match && m.ik.contains(end) && controlAt(m, end, m.frame).weight > 0)
        goal = controlAt(m, end, m.frame);
    else {
        m.ik.remove(end);
        const auto r = skeleton(view.display());
        goal = matchIK(r, sampleClip(r, m).at(m.frame), end);
    }
    dispatch({{"command", "motion.ik"},
              {"bone", boneNames[end]},
              {"frame", m.frame},
              {"target", arr(goal.target)},
              {"pole", arr(goal.pole)},
              {"weight", match ? 1. : weight->value() * .01},
              {"radius", 5}});
}
void MotionPanel::refreshTrack() {
    curves->setEnabled(!view.ikMode);
    const bool visible = !view.ikMode && curves->isChecked();
    track->setVisible(!visible);
    graph->setVisible(visible);
    for (auto *button : {zoomOut, zoomFit, zoomIn})
        button->setEnabled(!visible);
    track->setFilm(pictures->frames(view.scene.clipName));
    if (visible)
        graph->sync(view.selectedBone, true);
    track->setKeys(view.scene.motion, view.ikMode ? effectors[view.effector] : view.selectedBone,
                   view.ikMode);
}
void MotionPanel::preview() {
    if (timer.isActive() || !view.motionMode || !motionReady(view.scene) || !duration(view.scene.motion))
        return;
    // Evaluate a temporary key with the same shoulder, spring and foot corrections as export.
    auto draft = view.scene.motion;
    draft.keys[view.selectedBone][draft.frame] =
        V(angle[0]->value(), angle[1]->value(), angle[2]->value());
    auto poses = sampleClip(skeleton(view.display()), draft);
    view.posePreview = std::make_shared<Pose>(poses.at(draft.frame));
    cancelPreview->setEnabled(true);
    view.updatePose();
}
void MotionPanel::play(bool on) {
    timer.stop();
    if (view.posePreview) {
        view.posePreview.reset();
        cancelPreview->setEnabled(false);
        view.updatePose();
        if (view.motionMode && duration(view.scene.motion))
            timeline();
    }
    if (on && view.motionMode && duration(view.scene.motion) && motionReady(view.scene)) {
        auto &m = view.scene.motion;
        if (!loop->isChecked() && m.frame == duration(m) - 1) {
            m.frame = 0;
            timeline();
            view.updatePose();
        }
        start = m.frame;
        elapsed.restart();
        timer.start(8);
    } else if (view.motionFraction != 0) {
        view.motionFraction = 0;
        view.updatePose();
    }
    playback->setIcon(playback->style()->standardIcon(timer.isActive() ? QStyle::SP_MediaPause : QStyle::SP_MediaPlay));
    const QString action = timer.isActive() ? "Pausa" : "Reproducir";
    playback->setAccessibleName(action);
    playback->setToolTip(action + " · Espacio en el visor");
    bone->parentWidget()->setEnabled(!timer.isActive());
    limb->parentWidget()->setEnabled(!timer.isActive());
    savePose->setEnabled(!timer.isActive());
    saveFoot->setEnabled(!timer.isActive());
}
void MotionPanel::timeline() {
    if (view.posePreview) {
        view.posePreview.reset();
        cancelPreview->setEnabled(false);
        view.updatePose();
    }
    const auto &m = view.scene.motion;
    QSignalBlocker a(track), b(frame);
    int end = std::max(0, duration(m) - 1);
    track->setRange(0, end);
    track->setValue(m.frame);
    frame->setRange(0, end);
    frame->setSuffix(QString(" / %1").arg(end));
    frame->setValue(m.frame);
    clock->setText(QString("%1 / %2 s").arg(double(m.frame) / motionFps, 0, 'f', 2).arg(double(duration(m)) / motionFps, 0, 'f', 2));
    if (!graph->isHidden())
        graph->sync(view.selectedBone);
    auto values = m.keys.value(view.selectedBone);
    auto r = keyAngles(m, view.selectedBone);
    for (int i = 0; i < 3; i++) {
        QSignalBlocker c(angle[i]), d(rotation[i]);
        angle[i]->setValue(qRound(r[i]));
        rotation[i]->setValue(angle[i]->value());
    }
    remove->setEnabled(values.contains(m.frame));
    if (view.ikMode) {
        const int end = effectors[view.effector];
        limb->setCurrentIndex(view.effector);
        const auto keys = m.ik.value(end);
        bool keyed = keys.contains(m.frame);
        removeIK->setEnabled(keyed);
        weight->setValue(keys.empty() ? 100 : qRound(100 * controlAt(m, end, m.frame).weight));
        ikState->setText(keys.empty() ? "FK · Sin pista IK" : keyed ? "Clave IK" : "Interpolación");
    }
    updateActions();
}
void MotionPanel::updateActions() {
    const bool all = allKeys->isChecked();
    const auto &m = view.scene.motion;
    const int prev = track->adjacent(all, false), following = track->adjacent(all, true);
    previous->setEnabled(prev >= 0 && prev != m.frame);
    next->setEnabled(following >= 0 && following != m.frame);
    int count = 0;
    bool conflict = false;
    auto countKeys = [&](const auto &tracks, int joint) {
        for (auto it = tracks.cbegin(); it != tracks.cend(); ++it) {
            if ((all || it.key() == joint) && it->contains(m.frame)) {
                ++count;
                conflict |= it->contains(target->value());
            }
        }
    };
    if (all || !view.ikMode)
        countKeys(m.keys, view.selectedBone);
    if (all || view.ikMode)
        countKeys(m.ik, effectors[view.effector]);
    QString scope = all ? "Todos" : bone->currentText();
    keys->setText(scope + (count
                               ? count == 1 ? QString(" · 1 clave") : QString(" · %1 claves").arg(count)
                               : " · Sin clave aquí"));
    for (auto *button : {copyKey, moveKey}) {
        button->setEnabled(count && !conflict);
        button->setToolTip(!count     ? "Elige un fotograma con claves"
                           : conflict ? "Hay claves en el destino. Elige otro fotograma."
                                      : scope);
    }
}
void MotionPanel::sync() {
    play(false);
    if (!view.motionMode)
        return;
    const auto &m = view.scene.motion;
    bool ready = motionReady(view.scene), active = ready && duration(m);
    create->setEnabled(ready);
    const auto &name = view.scene.clipName;
    search->setEnabled(ready && !view.scene.clips.empty());
    category->setEnabled(search->isEnabled());
    if (view.scene.clips.empty()) {
        search->clear();
        category->setCurrentIndex(0);
    }
    filterLibrary();
    pictures->request(view.scene);
    store->setText(name.isEmpty() ? "Guardar…" : "Guardar como…");
    store->setEnabled(active);
    importTake->setEnabled(ready);
    const bool captured = active && m.clip == "capture";
    inPlace->setVisible(captured);
    inPlace->setChecked(m.capture.inPlace);
    if (lastOpen != openTake(m)) {
        lastOpen = openTake(m);
        loop->setChecked(!lastOpen);
    }
    status->setText(
        !ready ? "Necesitas un cuerpo editable para animar."
        : active
            ? QString("%1 · %2 huesos · %3 fps")
                  .arg(!name.isEmpty()                 ? name
                       : m.clip == "rest" ? QString("Pose base")
                                          : "Clip sin guardar: " + m.clip)
                  .arg(JointCount).arg(motionFps)
            : "Crea una animación o importa una captura BVH.");
    status->setTextFormat(Qt::PlainText);
    if (captured)
        status->setText(QString("%1 · %2 pistas BVH · %3 → %4 fps")
                            .arg(m.capture.name).arg(m.capture.rotations.size())
                            .arg(m.capture.sourceFps, 0, 'f', 1).arg(motionFps));
    controls->setVisible(active);
    sheet->setEnabled(active);
    refreshTrack();
    curve->setCurrentIndex(curve->findData(m.interpolation));
    QSignalBlocker blockLength(length);
    length->setValue(duration(m));
    target->setRange(0, std::max(0, duration(m) - 1));
    bone->setCurrentIndex(view.selectedBone);
    layers->sync(m);
    gait->setVisible(isGait(m));
    QSignalBlocker l(footLock), r(rootMotion), c(contacts);
    footLock->setChecked(m.footLock);
    rootMotion->setChecked(m.rootMotion);
    contacts->setEnabled(m.rig.ground);
    contacts->setChecked(view.showContacts);
    QSignalBlocker dq(dual);
    dual->setValue(m.dualQuaternion);
    for (size_t i = 0; i < correctiveRegions.size(); ++i) {
        auto *spin = amounts[correctiveRegions[i]];
        QSignalBlocker block(spin);
        spin->setValue(m.correctives[i]);
    }
    for (const auto &[name, field] : motionAmounts) {
        if (auto *control = amounts.value(name)) {
            QSignalBlocker stop(control);
            control->setValue(m.*field);
        }
    }
    for (auto key : {"silhouette", "anticipation", "overlap"})
        amounts[key]->setEnabled(m.anime > 0);
    amounts["weightShift"]->setEnabled(m.rig.ground);
    volume->setChecked(m.preserveVolume);
    strain->setChecked(view.showStrain);
    bones->setChecked(view.showBones);
    anatomyRig->sync();
    physics->setChecked(m.physics);
    QSignalBlocker a(wind), b(damping);
    wind->setValue(m.wind);
    damping->setValue(m.damping);
    wind->setEnabled(m.physics);
    damping->setEnabled(m.physics);
    dynamics->setChecked(m.secondaryDynamics || captured);
    dynamics->setEnabled(m.physics && !captured);
    for (auto key : {"hairSwing", "clothSwing", "stiffness"})
        amounts[key]->setEnabled(m.physics && dynamics->isChecked());
    timeline();
}
} // namespace deylam
