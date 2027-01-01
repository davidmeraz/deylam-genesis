#include "project/formats.h"
#include "studio/piecelibrary.h"
#include <QtWidgets>
namespace deylam {
namespace {
constexpr int thumbnailSize = 128;
QString fileFor(const QString &folder, const QString &kind, QString name) {
    static const QRegularExpression unsafe(R"([/\\:*?"<>|])");
    return QDir(folder).filePath(kind + " - " + name.trimmed().replace(unsafe, "-") + "." + pieceSuffix(kind));
}
QByteArray thumbnail(const QImage &view) {
    if (view.isNull())
        return {};
    const int side = std::min(view.width(), view.height());
    const auto square = view.copy((view.width() - side) / 2, (view.height() - side) / 2, side, side)
                            .scaled(256, 256, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    square.save(&buffer, "PNG");
    return png;
}
QString kindLabel(const QString &key) {
    for (const auto &kind : pieceKinds)
        if (key == kind.key)
            return kind.label;
    return key;
}
} // namespace
PieceLibrary::PieceLibrary(QWidget *parent, const Scene &s, QString where, std::function<bool(J)> run,
                           std::function<QImage()> grab)
    : QDialog(parent), scene(s), folder(std::move(where)), dispatch(std::move(run)),
      capture(std::move(grab)) {
    setObjectName("pieceLibrary");
    setWindowTitle("Biblioteca de piezas");
    resize(620, 560);
    auto *layout = new QVBoxLayout(this);
    filter = new QComboBox;
    filter->setObjectName("pieceFilter");
    filter->addItem("Todas las piezas", QString());
    layout->addWidget(filter);
    list = new QListWidget;
    list->setObjectName("pieceList");
    list->setViewMode(QListView::IconMode);
    list->setIconSize({thumbnailSize, thumbnailSize});
    list->setGridSize({thumbnailSize + 28, thumbnailSize + 58});
    list->setResizeMode(QListView::Adjust);
    list->setMovement(QListView::Static);
    list->setWordWrap(true);
    layout->addWidget(list, 1);
    note = new QLabel;
    note->setObjectName("sub");
    note->setWordWrap(true);
    layout->addWidget(note);
    auto *actions = new QHBoxLayout;
    layout->addLayout(actions);
    remove = new QPushButton("Eliminar");
    remove->setObjectName("removePiece");
    apply = new QPushButton("Aplicar a la escena");
    apply->setObjectName("applyPiece");
    actions->addWidget(remove);
    actions->addStretch();
    actions->addWidget(apply);
    auto *group = new QGroupBox("Guardar desde la escena actual");
    layout->addWidget(group);
    auto *row = new QHBoxLayout(group);
    kind = new QComboBox;
    kind->setObjectName("pieceKind");
    name = new QLineEdit;
    name->setObjectName("pieceName");
    name->setPlaceholderText("Nombre de la pieza");
    name->setMaxLength(60);
    store = new QPushButton("Guardar pieza");
    store->setObjectName("storePiece");
    store->setToolTip("La miniatura es la vista actual del visor");
    row->addWidget(kind);
    row->addWidget(name, 1);
    row->addWidget(store);
    for (const auto &k : pieceKinds)
        filter->addItem(k.label, QString(k.key));
    for (auto *button : {remove, apply, store})
        button->setAutoDefault(false);
    confirm = [this](QString question) {
        return QMessageBox::question(this, windowTitle(), question) == QMessageBox::Yes;
    };
    connect(filter, &QComboBox::currentIndexChanged, this, [this] { reload(); });
    connect(list, &QListWidget::itemSelectionChanged, this, [this] { updateButtons(); });
    connect(list, &QListWidget::itemDoubleClicked, this, [this] { applySelected(); });
    connect(name, &QLineEdit::textChanged, this, [this] { updateButtons(); });
    connect(name, &QLineEdit::returnPressed, this, [this] { savePiece(); });
    connect(apply, &QPushButton::clicked, this, [this] { applySelected(); });
    connect(remove, &QPushButton::clicked, this, [this] { removeSelected(); });
    connect(store, &QPushButton::clicked, this, [this] { savePiece(); });
    reload();
    sync();
}
QString PieceLibrary::selected() const {
    const auto items = list->selectedItems();
    return items.isEmpty() ? QString() : items.first()->data(Qt::UserRole).toString();
}
void PieceLibrary::updateButtons() {
    apply->setEnabled(!selected().isEmpty());
    remove->setEnabled(!selected().isEmpty());
    store->setEnabled(kind->count() && !name->text().trimmed().isEmpty());
}
void PieceLibrary::showEvent(QShowEvent *event) {
    QDialog::showEvent(event);
    reload();
    sync();
}
void PieceLibrary::reload() {
    const auto wanted = filter->currentData().toString(), kept = selected();
    int damaged = 0;
    list->clear();
    for (const auto &file : QDir(folder).entryInfoList(patterns(pieceSuffixes), QDir::Files, QDir::Name | QDir::IgnoreCase)) {
        try {
            const auto piece = readPiece(file.filePath());
            if (!wanted.isEmpty() && piece.kind != wanted)
                continue;
            QPixmap picture;
            if (!picture.loadFromData(piece.preview, "PNG")) {
                picture = QPixmap(thumbnailSize, thumbnailSize);
                picture.fill(Qt::transparent);
            }
            auto *item = new QListWidgetItem(QIcon(picture), kindLabel(piece.kind) + "\n" + piece.name, list);
            item->setData(Qt::UserRole, file.filePath());
            item->setToolTip(file.fileName());
            item->setSelected(file.filePath() == kept);
        } catch (const std::exception &) {
            ++damaged;
        }
    }
    note->setText(damaged          ? QString("Archivos de pieza que no se pudieron leer: %1").arg(damaged)
                  : list->count() ? QString("Puedes deshacer la aplicación de una pieza.")
                                   : QString("Guarda una pieza de la escena para verla aquí."));
    updateButtons();
}
void PieceLibrary::sync() {
    const auto kept = kind->currentData();
    QSignalBlocker block(kind);
    kind->clear();
    for (const auto &k : pieceKinds)
        if (hasPiece(scene, k.key))
            kind->addItem(QString("%1 (.%2)").arg(k.label, k.suffix), QString(k.key));
    kind->setCurrentIndex(std::max(0, kind->findData(kept)));
    updateButtons();
}
void PieceLibrary::savePiece() {
    if (!store->isEnabled())
        return;
    try {
        auto piece = takePiece(scene, kind->currentData().toString(), name->text());
        const auto path = fileFor(folder, piece.kind, piece.name);
        if (QFileInfo::exists(path) && !confirm(QString("Ya existe «%1». ¿Quieres reemplazarla?").arg(piece.name)))
            return;
        // A piece is useful without its picture.
        try {
            piece.preview = thumbnail(capture());
        } catch (const std::exception &) {
        }
        require(QDir().mkpath(folder), "No se pudo crear la carpeta de piezas");
        writePiece(piece, path);
        name->clear();
        reload();
        note->setText(QString("«%1» guardada en la biblioteca.").arg(piece.name));
    } catch (const std::exception &e) {
        note->setText(e.what());
    }
}
void PieceLibrary::applySelected() {
    if (apply->isEnabled() && dispatch({{"command", "piece.apply"}, {"path", selected()}}))
        note->setText("Pieza aplicada. Se puede deshacer con Ctrl+Z.");
}
void PieceLibrary::removeSelected() {
    const auto path = selected();
    if (path.isEmpty() || !confirm("La pieza irá a la papelera. Los personajes que ya la usan no cambian. ¿Continuar?"))
        return;
    const bool moved = QFile::moveToTrash(path);
    reload();
    if (!moved)
        note->setText("No se pudo mover la pieza a la papelera.");
}
} // namespace deylam
