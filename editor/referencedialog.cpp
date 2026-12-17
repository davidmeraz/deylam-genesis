#include "referencedialog.h"
#include "identity.h"
#include "intelligence.h"
#include "referenceplate.h"
#include "references.h"
#include "sunburst.h"
#include "keyring.h"
#include <QtWidgets>

namespace deylam {
namespace {
constexpr auto keyringSetting = "references/useOpenAIKeyring";
const QMap<QString, QString> labels{{"front", "Frente"},
                                    {"side", "Perfil izquierdo"},
                                    {"sideRight", "Perfil derecho"},
                                    {"back", "Espalda"},
                                    {"top", "Desde arriba"},
                                    {"sheet", "Cuatro vistas · 2 × 2"},
                                    {"body", "Cuerpo"},
                                    {"hair", "Cabello"},
                                    {"face", "Rostro"},
                                    {"general", "Referencia general"}};

QString promptFor(const QString &target, const QString &view, int guides, const QString &notes) {
    QString prompt = "Referencia de modelado 3D de un personaje anime. Proyección ortográfica, sin "
                     "perspectiva, fondo blanco uniforme, luz suave, contorno preciso, sin texto, "
                     "cotas, sombras proyectadas ni elementos de interfaz. ";
    if (guides)
        prompt += "La primera guía define la identidad. Respeta su anatomía, proporciones, asimetrías, "
                  "rasgos, paleta y diseño. No rediseñes al personaje. ";
    if (guides == 2)
        prompt += "Usa la segunda guía para aclarar detalles y volúmenes sin cambiar la identidad de la "
                  "primera. ";
    if (target == "body")
        prompt += "Cuerpo completo adulto en pose T simétrica, brazos horizontales, piernas ligeramente "
                  "separadas, ropa de entrenamiento ajustada, manos y pies completos. ";
    else if (target == "face")
        prompt += "Retrato de cabeza completa con cuello, expresión neutra, orejas visibles, pelo "
                  "retirado del rostro. ";
    else if (target == "hair")
        prompt += "Primer plano de cabeza y peinado completos. Conserva implantación, mechones, color, "
                  "volumen y puntas. ";
    if (view == "sheet")
        prompt += "Una sola lámina cuadrada de cuatro celdas iguales sin líneas divisorias. Arriba "
                  "izquierda frente, arriba derecha perfil con nariz hacia la izquierda de la imagen, "
                  "abajo izquierda espalda, abajo derecha vista cenital. Misma pose y escala en las "
                  "cuatro celdas, mismas alturas articulares en las tres vistas verticales. Centra cada "
                  "figura en su celda sin cruzar los ejes centrales. ";
    else
        prompt += "Una sola vista centrada. " + labels.value(view) +
                  (view == "side"        ? ", mirando hacia la izquierda de la imagen. "
                   : view == "sideRight" ? ", mirando hacia la derecha de la imagen. "
                                         : ". ");
    return prompt + "Mantén un margen libre alrededor de la silueta. " + notes.trimmed();
}

QLabel *note(QString text = {}) {
    auto *label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    return label;
}

QComboBox *combo(QString id) {
    auto *box = new QComboBox;
    box->setObjectName(id);
    box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    box->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    return box;
}
} // namespace

class GuidePicker : public QWidget {
  public:
    QComboBox *source;
    ReferencePlate *plate = new ReferencePlate;
    GuidePicker(QString id, const Scene &scene, const QDir &root, const QStringList &paths,
                std::function<QImage()> capture) {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(new QLabel(id == "primary" ? "1 · Identidad" : "2 · Detalle opcional"));
        source = combo(id);
        source->addItem("Sin guía");
        if (capture)
            source->addItem("Capturar visor", "capture");
        for (auto it = scene.refs.cbegin(); it != scene.refs.cend(); ++it) {
            if (!it.key().startsWith("mask_") && !it->image.isNull())
                source->addItem("Escena · " + it.key(), "ref:" + it.key());
        }
        for (const auto &path : paths)
            source->addItem(root.relativeFilePath(path), path);
        layout->addWidget(source);
        plate->notice = "Sin imagen";
        plate->setMinimumSize(140, 106);
        layout->addWidget(plate, 1);
        auto *open = new QPushButton("Abrir imagen…");
        layout->addWidget(open);
        connect(open, &QPushButton::clicked, this, [this, root] {
            auto path = QFileDialog::getOpenFileName(this, "Elegir guía", root.path(),
                                                     "Imágenes (*.png *.jpg *.jpeg *.webp)");
            if (!path.isEmpty())
                select(path);
        });
        connect(source, &QComboBox::currentIndexChanged, this, [this, &scene, capture] {
            plate->image = {};
            plate->notice = "Sin imagen";
            auto id = source->currentData().toString();
            source->setToolTip(source->currentText());
            try {
                if (id == "capture")
                    plate->image = capture();
                else if (id.startsWith("ref:"))
                    plate->image = scene.refs.value(id.mid(4)).image;
                else if (!id.isEmpty())
                    plate->image = readPlate(id);
                require(id.isEmpty() || !plate->image.isNull(), "No se pudo capturar el visor");
            } catch (const std::exception &e) {
                plate->notice = QString::fromUtf8(e.what());
            }
            plate->update();
        });
    }
    void select(const QString &path) {
        auto index = source->findData(path);
        if (index < 0) {
            source->addItem(QFileInfo(path).fileName(), path);
            index = source->count() - 1;
        }
        source->setCurrentIndex(index);
    }
    void appendGuide(ImageRequest &request) const {
        if (source->currentIndex() > 0) {
            require(!plate->image.isNull(), "Revisa la guía seleccionada antes de generar");
            request.guides << plate->image;
        }
    }
};

ReferenceDialog::ReferenceDialog(QWidget *parent, const Scene &scene, QString project, QString workspace,
                                 std::function<QImage()> capture, QNetworkAccessManager &manager)
    : QDialog(parent), network(manager) {
    setWindowTitle("Generar referencias · GPT-Image-2.6 Sunburst");
    resize(980, 690);
    auto *outer = new QVBoxLayout(this);
    auto *columns = new QHBoxLayout;
    outer->addLayout(columns, 1);
    options = new QWidget;
    columns->addWidget(options, 5);
    auto *left = new QVBoxLayout(options);
    left->setContentsMargins(0, 0, 0, 0);
    QDir root(project.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) +
                                      "/Deylam Genesis/referencia"
                                : QFileInfo(project).absoluteDir().filePath("referencia"));
    directory = root.filePath("Generadas");
    QStringList paths;
    QDirIterator files(root.path(), {"*.png", "*.jpg", "*.jpeg", "*.webp"},
                       QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (files.hasNext())
        paths << files.next();
    paths.sort(Qt::CaseInsensitive);
    auto *guides = new QHBoxLayout;
    primary = new GuidePicker("primary", scene, root, paths, capture);
    secondary = new GuidePicker("secondary", scene, root, paths, capture);
    guides->addWidget(primary, 1);
    guides->addWidget(secondary, 1);
    left->addLayout(guides, 1);
    auto *form = new QGridLayout;
    left->addLayout(form);
    target = combo("target");
    view = combo("view");
    quality = combo("quality");
    size = combo("size");
    const bool linked = nativeBody(scene) && currentMaster(scene);
    if (linked || scene.meshes.isEmpty())
        target->addItem(labels["body"], "body");
    if (linked) {
        target->addItem(labels["face"], "face");
        target->addItem(labels["hair"], "hair");
    }
    target->addItem(labels["general"], "general");
    if (workspace == "expression" || workspace == "headNeck")
        workspace = "face";
    target->setCurrentIndex(qMax(0, target->findData(workspace)));
    quality->addItem("Borrador", "low");
    quality->addItem("Media", "medium");
    quality->addItem("Alta", "high");
    quality->setCurrentIndex(2);
    size->addItem("Cuadrada · 1024 × 1024", "1024x1024");
    size->addItem("Vertical · 1024 × 1536", "1024x1536");
    size->addItem("Horizontal · 1536 × 1024", "1536x1024");
    form->addWidget(new QLabel("Destino"), 0, 0);
    form->addWidget(new QLabel("Vista"), 0, 1);
    form->addWidget(target, 1, 0);
    form->addWidget(view, 1, 1);
    form->addWidget(new QLabel("Calidad"), 2, 0);
    form->addWidget(new QLabel("Formato"), 2, 1);
    form->addWidget(quality, 3, 0);
    form->addWidget(size, 3, 1);
    connect(target, &QComboBox::currentIndexChanged, this,
            [this] { updateViews(view->currentData().toString()); });
    connect(view, &QComboBox::currentIndexChanged, this, [this] {
        bool sheet = view->currentData() == "sheet";
        size->setEnabled(!sheet);
        if (sheet)
            size->setCurrentIndex(0);
    });
    updateViews(scene.cam.side);
    left->addWidget(new QLabel("Indicaciones para el dibujo"));
    instructions = new QPlainTextEdit;
    instructions->setPlaceholderText(
        "Describe al personaje o qué detalle quieres afinar. Con una guía puedes dejarlo vacío.");
    instructions->setMaximumHeight(92);
    left->addWidget(instructions);
    key = new QLineEdit;
    key->setEchoMode(QLineEdit::Password);
    key->setObjectName("apiKey");
    key->setInputMethodHints(Qt::ImhHiddenText | Qt::ImhSensitiveData | Qt::ImhNoPredictiveText);
    auto *credentials = new QHBoxLayout;
    credentials->addWidget(key, 1);
    saveKey = new QPushButton("Guardar en llavero");
    saveKey->setObjectName("saveKey");
    saveKey->setToolTip(
        "Guarda la clave en el llavero de tu usuario para todos los proyectos de Genesis.");
    forgetKey = new QPushButton("Olvidar");
    forgetKey->setObjectName("forgetKey");
    forgetKey->setToolTip("Elimina la clave local del llavero. La clave sigue activa en OpenAI.");
    credentials->addWidget(saveKey);
    credentials->addWidget(forgetKey);
    left->addLayout(credentials);
    savedKey = keyringSupported() && QSettings().value(keyringSetting, false).toBool();
    updateKeyControls();
    connect(key, &QLineEdit::textChanged, this, &ReferenceDialog::updateKeyControls);
    connect(saveKey, &QPushButton::clicked, this, [this] { changeSavedKey(true); });
    connect(forgetKey, &QPushButton::clicked, this, [this] { changeSavedKey(false); });
    left->addWidget(note("Generar envía a OpenAI el texto, las instrucciones de vista y las guías "
                         "seleccionadas. La API tiene coste independiente de ChatGPT."));
    auto *right = new QVBoxLayout;
    columns->addLayout(right, 6);
    caption = note("Propuesta");
    right->addWidget(caption);
    cuts = new QWidget;
    auto *row = new QHBoxLayout(cuts);
    row->setContentsMargins(0, 0, 0, 0);
    review = combo("review");
    review->addItem("Lámina completa");
    for (const auto &id : sheetViews)
        review->addItem(labels.value(id), id);
    row->addWidget(review, 1);
    auto divider = [&](QString axis) {
        auto *spin = new QSpinBox;
        spin->setObjectName("split" + axis);
        spin->setRange(10, 90);
        spin->setValue(50);
        spin->setPrefix("Corte " + axis + " ");
        spin->setSuffix(" %");
        row->addWidget(spin);
        connect(spin, &QSpinBox::valueChanged, this, &ReferenceDialog::refreshPreview);
        return spin;
    };
    splitX = divider("X");
    splitY = divider("Y");
    connect(review, &QComboBox::currentIndexChanged, this, &ReferenceDialog::refreshPreview);
    cuts->hide();
    right->addWidget(cuts);
    preview = new ReferencePlate;
    preview->notice = "Revisa aquí la imagen antes de aplicarla al proyecto.";
    preview->setMinimumSize(300, 220);
    right->addWidget(preview, 1);
    file = note();
    file->setTextInteractionFlags(Qt::TextSelectableByMouse);
    right->addWidget(file);
    useLocal = new QPushButton("Previsualizar guía 1 sin generar");
    useLocal->setObjectName("useLocal");
    useLocal->setEnabled(false);
    connect(primary->source, &QComboBox::currentIndexChanged, this,
            [this] { useLocal->setEnabled(!primary->plate->image.isNull()); });
    connect(useLocal, &QPushButton::clicked, this,
            [this] { showProposal(primary->plate->image, false); });
    left->addWidget(useLocal);
    auto *actions = new QHBoxLayout;
    message = note("Las imágenes generadas se guardan en " + directory);
    outer->addWidget(message);
    outer->addLayout(actions);
    generate = new QPushButton("Generar · 1 imagen");
    generate->setObjectName("generate");
    actions->addWidget(generate);
    cancel = new QPushButton("Cancelar solicitud");
    actions->addWidget(cancel);
    actions->addStretch();
    apply = new QPushButton("Aplicar a la escena");
    apply->setObjectName("apply");
    actions->addWidget(apply);
    auto *close = new QPushButton("Cerrar");
    actions->addWidget(close);
    for (auto *button : findChildren<QPushButton *>())
        button->setAutoDefault(false);
    connect(generate, &QPushButton::clicked, this, &ReferenceDialog::generateImage);
    connect(cancel, &QPushButton::clicked, this, [this] {
        if (pending)
            pending->abort();
    });
    connect(close, &QPushButton::clicked, this, &ReferenceDialog::reject);
    connect(apply, &QPushButton::clicked, this, &QDialog::accept);
    setBusy(false);
}

void ReferenceDialog::updateViews(QString preferred) {
    view->clear();
    for (const auto &id : referenceViews(target->currentData().toString()))
        view->addItem(labels.value(id), id);
    view->setCurrentIndex(qMax(0, view->findData(preferred)));
}

void ReferenceDialog::setBusy(bool busy) {
    options->setEnabled(!busy);
    cuts->setEnabled(!busy);
    cancel->setVisible(busy && pending);
    apply->setEnabled(!busy && !preview->image.isNull());
    generate->setEnabled(!busy);
}

void ReferenceDialog::refreshPreview() {
    preview->image = proposed.image;
    if (proposed.view == "sheet") {
        proposed.splitX = splitX->value();
        proposed.splitY = splitY->value();
        try {
            const auto cell = referenceCell(
                proposed.image.size(),
                review->currentData().toString().isEmpty() ? "front" : review->currentData().toString(),
                proposed.splitY, proposed.splitX);
            if (review->currentIndex() > 0)
                preview->image = proposed.image.copy(cell);
            else {
                // Draw dividers only on a preview. The saved and applied pixels stay untouched.
                preview->image = proposed.image.convertToFormat(QImage::Format_ARGB32);
                QPainter painter(&preview->image);
                painter.setPen(
                    QPen(QColor("#32cabc"), qMax(1, preview->image.width() / 450), Qt::DashLine));
                painter.drawLine(cell.width(), 0, cell.width(), preview->image.height());
                painter.drawLine(0, cell.height(), preview->image.width(), cell.height());
            }
        } catch (const std::exception &e) {
            preview->image = {};
            preview->notice = QString::fromUtf8(e.what());
        }
    }
    preview->update();
    apply->setEnabled(!pending && !preview->image.isNull());
}

void ReferenceDialog::showProposal(const QImage &image, bool generated) {
    proposed = {target->currentData().toString(), view->currentData().toString(), image};
    cuts->setVisible(proposed.view == "sheet");
    const QSignalBlocker blockReview(review), blockX(splitX), blockY(splitY);
    review->setCurrentIndex(0);
    splitX->setValue(50);
    splitY->setValue(50);
    refreshPreview();
    const auto title = labels[proposed.target] + " · " + labels[proposed.view];
    caption->setText(title + (generated ? " · Sunburst" : " · Local"));
    apply->setText("Aplicar · " + title);

    file->clear();
    message->setText(
        proposed.view == "sheet"
            ? "Se sustituirán cuatro vistas. Arriba van frente y perfil izquierdo. Abajo van espalda y "
              "cenital. Comprueba que coincidan los cuadrantes."
            : "Al aplicar se sustituirá solo la vista indicada. Puedes deshacer el cambio.");
    if (generated) {
        const auto path = saveProposal(directory, proposed.target, proposed.view, image);
        file->setText(path);
        for (auto *picker : {primary, secondary})
            picker->source->addItem("Generadas/" + QFileInfo(path).fileName(), path);
    }
}

void ReferenceDialog::updateKeyControls() {
    saveKey->setVisible(keyringSupported());
    saveKey->setEnabled(validApiKey(key->text()));
    saveKey->setText(savedKey ? "Reemplazar" : "Guardar en llavero");
    forgetKey->setVisible(savedKey);
    key->setPlaceholderText(savedKey ? "Clave guardada en el llavero"
                            : qEnvironmentVariable("OPENAI_API_KEY").trimmed().isEmpty()
                                ? "Clave de API de OpenAI"
                                : "Se usará OPENAI_API_KEY");
}

void ReferenceDialog::changeSavedKey(bool save) {
    if (save && !validApiKey(key->text()))
        return;
    if ((savedKey || !save) &&
        QMessageBox::question(this, "Llavero de Genesis",
                              save ? "¿Reemplazar la clave local para todos los proyectos de Genesis?"
                                   : "¿Quitar la clave del llavero para todos los proyectos de Genesis? "
                                     "Seguirá activa en OpenAI.",
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    setBusy(true);
    message->setText("Accediendo al llavero del sistema…");
    accessKeyring(this, save ? KeyAction::Save : KeyAction::Forget,
                  save ? key->text().trimmed() : QString{}, [this, save](KeyResult result) {
                      setBusy(false);
                      if (!result.error.isEmpty()) {
                          message->setText(result.error);
                          return;
                      }
                      // Persist the opt-in flag only.
                      savedKey = save;
                      QSettings().setValue(keyringSetting, save);
                      key->setText({});
                      updateKeyControls();
                      message->setText(save ? "Clave guardada en el llavero. Se usará al generar en "
                                              "cualquier proyecto de Genesis."
                                            : "Clave eliminada del llavero de Genesis.");
                  });
}

void ReferenceDialog::generateImage() {
    if (pending)
        return;
    try {
        ImageRequest request;
        primary->appendGuide(request);
        secondary->appendGuide(request);
        require(primary->source->currentIndex() || request.guides.isEmpty(),
                "Elige la guía de identidad antes de añadir un detalle");
        require(!request.guides.isEmpty() || !instructions->toPlainText().trimmed().isEmpty(),
                "Elige una guía o describe al personaje");
        request.prompt = promptFor(target->currentData().toString(), view->currentData().toString(),
                                   request.guides.size(), instructions->toPlainText());
        request.quality = quality->currentData().toString();
        request.size = size->currentData().toString();
        if (!key->text().trimmed().isEmpty())
            sendRequest(request, key->text());
        else if (!savedKey)
            sendRequest(request, qEnvironmentVariable("OPENAI_API_KEY"));
        else {
            setBusy(true);
            message->setText("Leyendo la clave del llavero…");
            accessKeyring(this, KeyAction::Load, {}, [this, request](KeyResult result) {
                if (!result.error.isEmpty()) {
                    setBusy(false);
                    message->setText(result.error);
                    return;
                }
                sendRequest(request, result.key);
            });
        }
    } catch (const std::exception &e) {
        message->setText(QString::fromUtf8(e.what()));
    }
}

void ReferenceDialog::sendRequest(const ImageRequest &request, const QString &token) {
    try {
        pending = requestImage(network, token, request);
        setBusy(true);
        message->setText("Generando con Sunburst… La escena se mantiene intacta.");
        connect(pending, &QNetworkReply::finished, this, [this] {
            auto *reply = std::exchange(pending, nullptr);
            reply->deleteLater();
            setBusy(false);
            try {
                showProposal(readImageReply(*reply), true);
            } catch (const std::exception &e) {
                message->setText(QString::fromUtf8(e.what()));
            }
        });
    } catch (const std::exception &e) {
        setBusy(false);
        message->setText(QString::fromUtf8(e.what()));
    }
}

void ReferenceDialog::reject() {
    if (pending)
        pending->abort();
    QDialog::reject();
}
} // namespace deylam
