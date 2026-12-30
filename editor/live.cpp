#include "live.h"
#include "session.h"
#include "identity.h"
#include "motion.h"
#include <QtWidgets>
#include <iostream>
namespace deylam {
namespace {
// This window owns its camera. No editor transforms, picking or brush strokes.
class PreviewView final : public View {
    void mousePressEvent(QMouseEvent *e) override { last = e->position(); }
    void mouseReleaseEvent(QMouseEvent *) override {}
    void keyPressEvent(QKeyEvent *) override {}
    void mouseMoveEvent(QMouseEvent *e) override {
        auto delta = e->position() - last;
        last = e->position();
        if (!(e->buttons() & (Qt::LeftButton | Qt::MiddleButton)))
            return;
        auto &cam = scene.cam;
        if (e->modifiers() & Qt::ShiftModifier) {
            auto pane = at(last);
            cam.target -= (pane.right * delta.x() - pane.up * delta.y()) * pane.pixel;
        } else {
            cam.side = "orbit";
            cam.yaw -= delta.x() * .35;
            cam.pitch = qBound(-89.f, float(cam.pitch + delta.y() * .35), 89.f);
        }
        refresh(false);
    }
};
} // namespace
QString stepName(QString cmd) {
    static const QMap<QString, QString> labels{{"genesis_open", "Proyecto abierto"},
                                               {"genesis_piece", "Pieza de la biblioteca"},
                                               {"genesis_views", "Referencias"},
                                               {"genesis_head_sheet", "Lámina sin cabello"},
                                               {"genesis_refine", "Afinar silueta"},
                                               {"genesis_fit", "Ajuste multivista"},
                                               {"anatomy.create", "Cuerpo base"},
                                               {"anatomy.sculpt", "Escultura corporal"},
                                               {"anatomy.volume", "Anatomía volumétrica"},
                                               {"genesis_volume", "Anatomía volumétrica"},
                                               {"anatomy.polish", "Pulido anatómico"},
                                               {"arms.detail", "Lámina del brazo"},
                                               {"legs.detail", "Lámina de las piernas"},
                                               {"genesis_polish", "Pulido anatómico"},
                                               {"anatomy.detail", "Nivel de detalle"},
                                               {"anatomy.refine", "Refinar anatomía"},
                                               {"anatomy.set", "Proporciones"},
                                               {"identity.create", "Rostro"},
                                               {"identity.set", "Rasgos faciales"},
                                               {"identity.expression", "Expresión"},
                                               {"strands.layer", "Mechones secundarios"},
                                               {"strands.create", "Peinado"},
                                               {"strands.set", "Cabello"},
                                               {"atelier.create", "Vestuario"},
                                               {"atelier.set", "Detalles de vestuario"},
                                               {"celestial.apply", "Iluminación"},
                                               {"celestial.set", "Sombreado"},
                                               {"celestial.material", "Material"},
                                               {"motion.create", "Animación"},
                                               {"motion.store", "Guardar animación"},
                                               {"motion.recall", "Cambiar de animación"},
                                               {"motion.forget", "Quitar animación guardada"},
                                               {"motion.key", "Clave de pose"},
                                               {"motion.ik", "Objetivo IK"},
                                               {"motion.removeIK", "Quitar clave IK"},
                                               {"motion.seek", "Fotograma"},
                                               {"motion.remove", "Eliminar clave"},
                                               {"motion.transfer", "Trasladar claves"},
                                               {"motion.set", "Ajustes de animación"}};
    return labels.value(cmd, cmd);
}
LiveWindow::LiveWindow(QVulkanInstance &instance, bool replay) : view(new PreviewView), demo(replay) {
    setWindowTitle(QString("Deylam Genesis  " GENESIS_VERSION "  ·  ") +
                   (demo ? "Repetición" : "En vivo con Codex"));
    setWindowIcon(QIcon(":/assets/genesis.svg"));
    resize(940, 940);
    view->setVulkanInstance(&instance);
    auto devices = view->availablePhysicalDevices();
    require(!devices.isEmpty(), "Vulkan sin dispositivos");
    for (int i = 0; i < devices.size(); i++)
        if (devices[i].deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
            view->setPhysicalDeviceIndex(i);
            break;
        }
    view->setPreferredColorFormats({VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM});
    auto *panel = new QWidget;
    panel->setObjectName("panel");
    setCentralWidget(panel);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(10, 10, 10, 10);
    auto *top = new QHBoxLayout;
    layout->addLayout(top);
    badge = new QLabel;
    badge->setObjectName("liveBadge");
    top->addWidget(badge);
    label = new QLabel;
    label->setObjectName("brand");
    top->addWidget(label, 1);
    auto button = [&](QHBoxLayout *row, QString text, auto fn) {
        auto *b = new QPushButton(text);
        row->addWidget(b);
        connect(b, &QPushButton::clicked, this, fn);
        return b;
    };
    button(top, "Cuerpo", [this] { frame(false); });
    portrait = button(top, "Rostro", [this] { frame(true); });
    quad = button(top, "4 vistas", [this] {
        view->scene.quad = !view->scene.quad;
        view->comparePlates = view->scene.quad;
        quad->setChecked(view->scene.quad);
        view->refresh(false);
    });
    quad->setCheckable(true);
    auto *canvas = QWidget::createWindowContainer(view);
    canvas->setMinimumSize(400, 330);
    layout->addWidget(canvas, 1);
    auto *bottom = new QHBoxLayout;
    layout->addLayout(bottom);
    button(bottom, "Anterior", [this] {
        follow(false);
        display(shown - 1);
    });
    pause = button(bottom, "Pausar", [this] {
        if (!following && shown == total)
            display(1);
        follow(!following);
    });
    pause->setObjectName("follow");
    track = new QSlider(Qt::Horizontal);
    track->setObjectName("step");
    bottom->addWidget(track, 1);
    connect(track, &QSlider::valueChanged, this, [this](int index) {
        follow(false);
        display(index);
    });
    button(bottom, "Siguiente", [this] {
        follow(false);
        display(shown + 1);
    });
    button(bottom, demo ? "Final" : "En vivo", [this] {
        display(total);
        follow(!demo);
    });
    auto *hint =
        new QLabel("Arrastra para girar   ·   Rueda para acercar   ·   Mayús + arrastre para desplazar");
    hint->setObjectName("sub");
    hint->setAlignment(Qt::AlignCenter);
    layout->addWidget(hint);
    advance.setInterval(demo ? 1450 : 550);
    connect(&advance, &QTimer::timeout, this, [this] {
        if (shown < total)
            display(shown + 1);
        else if (demo)
            follow(false);
        else
            advance.stop();
    });
}
void LiveWindow::frame(bool head) {
    auto &s = view->scene;
    if (head && nativeBody(s) && currentMaster(s))
        execute(s, {{"command", "celestial.frame"}, {"region", "portrait"}});
    else {
        s.frame();
        s.cam.span *= .89f;
        execute(s, {{"command", "camera.set"}, {"view", "front"}});
    }
    s.quad = false;
    view->comparePlates = false;
    quad->setChecked(false);
    view->refresh(false);
}
void LiveWindow::updateControls() {
    badge->setText(!following       ? "PAUSA"
                   : demo           ? "REPETICIÓN"
                   : shown == total ? "EN VIVO"
                                    : "ACTUALIZANDO");
    pause->setText(following ? "Pausar" : shown == total ? "Repetir" : "Continuar");
    QSignalBlocker block(track);
    track->setRange(history.first().number, total);
    track->setValue(shown);
    label->setText(
        QString("%1 / %2   ·   %3").arg(shown).arg(total).arg(label->property("stepName").toString()));
}
void LiveWindow::display(int index) {
    if (history.empty())
        return;
    bool first = !shown;
    shown = qBound(history.first().number, index, total);
    const auto &step = history.at(shown - history.first().number);
    auto camera = view->scene.cam;
    bool four = view->scene.quad;
    view->scene = step.scene;
    auto &s = view->scene;
    s.edit = false;
    s.style = "solid";
    s.grid = s.axes = s.guides = false;
    s.selection = {};
    view->motionMode = duration(s.motion) > 0 && motionReady(s);
    portrait->setEnabled(nativeBody(s) && currentMaster(s));
    if (first)
        frame(false);
    else {
        s.cam = camera;
        s.quad = four;
    }
    label->setProperty("stepName", stepName(step.command));
    updateControls();
    view->refresh();
}
void LiveWindow::follow(bool on) {
    following = on;
    if (on)
        advance.start();
    else
        advance.stop();
    updateControls();
}
void LiveWindow::append(const Scene &s, QString command) {
    if (s.meshes.isEmpty())
        return;
    history.append({s, command, ++total});
    if (history.size() > 32)
        history.removeFirst();
    if (!shown) {
        display(total);
        show();
    } else if (following && !advance.isActive())
        display(total);
    else
        updateControls();
    if (following && !advance.isActive())
        advance.start();
}
int liveSession(QVulkanInstance &instance, QString root, QString replay) {
    bool demo = !replay.isEmpty();
    LiveWindow preview(instance, demo);
    if (demo) {
        QFile f(replay);
        require(f.open(QIODevice::ReadOnly), "No se puede leer la repetición");
        Scene s;
        applyEdits(s, QJsonDocument::fromJson(f.readAll()).array(),
                   [&](const Scene &scene, QString command) { preview.append(scene, command); });
        require(!s.meshes.empty(), "La repetición necesita un cuerpo");
        return qApp->exec();
    }
    // Never block camera navigation on stdin or CPU mesh generation.
    // The worker sends value snapshots to the GUI thread only after validation.
    qApp->setQuitOnLastWindowClosed(false);
    auto handler = mcpSession(root, [&preview](const Scene &s, QString command) {
        QMetaObject::invokeMethod(
            &preview, [&preview, s, command] { preview.append(s, command); }, Qt::QueuedConnection);
    });
    auto reader = std::unique_ptr<QThread>(QThread::create([handler = std::move(handler)] {
        std::string line;
        while (std::getline(std::cin, line)) {
            auto response = handler(QByteArray::fromStdString(line));
            if (!response.isEmpty())
                std::cout << response.toStdString() << std::endl;
        }
    }));
    QObject::connect(reader.get(), &QThread::finished, qApp, &QApplication::quit, Qt::QueuedConnection);
    reader->start();
    auto status = qApp->exec();
    reader->wait();
    return status;
}
} // namespace deylam
