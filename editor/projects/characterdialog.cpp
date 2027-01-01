#include "project/formats.h"
#include "projects/characterdialog.h"
#include "references/cutout.h"
#include "wardrobe/atelier.h"
#include "project/pieces.h"
#include "references/referenceplate.h"
#include <QtWidgets>
namespace deylam {
namespace {
struct Dye {
    const char *key, *label;
};
constexpr Dye dyeList[] = {{"skinColor", "Skin"}, {"hair", "Hair"}, {"irisColor", "Iris"},
                           {"fabric", "Fabric"},    {"lining", "Lining"}, {"leather", "Leather"},
                           {"metal", "Metal"},    {"stone", "Gem"}};
bool worn(const QString &key) {
    return std::ranges::any_of(deylam::dyes, [&](auto dye) { return key == dye; });
}
QComboBox *combo(const char *id) {
    auto *box = new QComboBox;
    box->setObjectName(id);
    box->setIconSize({20, 20});
    box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    box->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    return box;
}
} // namespace
CharacterDialog::CharacterDialog(QWidget *parent, const Scene &scene, QString pieces, const QList<Drawing> &pictures, Render draw)
    : QDialog(parent), base(scene), library(std::move(pieces)), render(std::move(draw)) {
    setObjectName("characterDialog");
    setWindowTitle("Assemble character");
    resize(1120, 760);
    auto *outer = new QVBoxLayout(this);
    way = new QLabel;
    way->setObjectName("sub");
    way->hide();
    outer->addWidget(way);
    auto *columns = new QHBoxLayout;
    outer->addLayout(columns, 1);
    // Drawings
    auto *left = new QVBoxLayout;
    columns->addLayout(left, 1);
    drawing = new ReferencePlate;
    drawing->setMinimumSize(320, 240);
    drawing->notice = "No drawings yet. Create drawings in the reference studio or choose parts below.";
    drawing->picked = [this](QColor color) { pick(color); };
    left->addWidget(drawing, 1);
    drawings = new QListWidget;
    drawings->setObjectName("drawings");
    drawings->setViewMode(QListView::IconMode);
    drawings->setFlow(QListView::LeftToRight);
    drawings->setWrapping(false);
    drawings->setMovement(QListView::Static);
    drawings->setIconSize({64, 64});
    drawings->setFixedHeight(94);
    drawings->setVisible(pictures.size() > 1);
    left->addWidget(drawings);
    // Parts
    auto *right = new QVBoxLayout;
    columns->addLayout(right, 1);
    model = new ReferencePlate;
    model->setMinimumSize(320, 240);
    right->addWidget(model, 1);
    auto *form = new QGridLayout;
    right->addLayout(form);
    face = combo("face");
    hair = combo("hair");
    outfit = combo("outfit");
    colors = combo("colors");
    clip = combo("clip");
    int cell = 0;
    for (auto [label, box] : {std::pair{"Face", face}, {"Hair", hair}, {"Outfit", outfit}, {"Colors", colors}, {"Animation", clip}}) {
        auto *field = new QVBoxLayout;
        field->setSpacing(2);
        auto *title = new QLabel(label);
        title->setObjectName("sub");
        field->addWidget(title);
        field->addWidget(box);
        form->addLayout(field, cell / 2, cell % 2);
        ++cell;
    }
    auto *hint = new QLabel("Select a color slot, then click the drawing to sample a color.");
    hint->setObjectName("sub");
    right->addWidget(hint);
    auto *swatches = new QGridLayout;
    swatches->setSpacing(4);
    right->addLayout(swatches);
    int place = 0;
    for (const auto &d : dyeList) {
        auto *button = new QToolButton;
        button->setObjectName(QString("dye_") + d.key);
        button->setText(d.label);
        button->setCheckable(true);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        button->setEnabled(!pictures.isEmpty());
        dyes[d.key] = button;
        swatches->addWidget(button, place / 4, place % 4);
        ++place;
        connect(button, &QToolButton::clicked, this, [this, id = QString(d.key)](bool on) {
            dye = on ? id : QString();
            showPalette();
        });
    }
    auto *reset = new QPushButton("Reset sampled colors");
    reset->setObjectName("clearPalette");
    right->addWidget(reset);
    // Actions
    message = new QLabel;
    message->setTextFormat(Qt::PlainText);
    message->setWordWrap(true);
    outer->addWidget(message);
    auto *actions = new QHBoxLayout;
    outer->addLayout(actions);
    actions->addStretch();
    auto *close = new QPushButton("Close");
    apply = new QPushButton("Apply to character");
    apply->setObjectName("applyCharacter");
    apply->setProperty("primary", true);
    apply->setMinimumHeight(38);
    actions->addWidget(close);
    actions->addWidget(apply);
    for (auto *button : findChildren<QPushButton *>())
        button->setAutoDefault(false);
    fillParts();
    connect(drawings, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
        drawing->image = item ? item->data(Qt::UserRole).value<QImage>() : QImage();
        drawing->update();
    });
    for (const auto &picture : pictures) {
        auto *item = new QListWidgetItem(
            QIcon(QPixmap::fromImage(withoutPaper(picture.image).scaled(128, 128, Qt::KeepAspectRatio, Qt::SmoothTransformation))), {});
        item->setData(Qt::UserRole, picture.image);
        item->setToolTip(picture.label);
        drawings->addItem(item);
    }
    drawings->setCurrentRow(0);
    delay.setSingleShot(true);
    delay.setInterval(120);
    connect(&delay, &QTimer::timeout, this, [this] { rebuild(); });
    for (auto *box : {face, hair, outfit, colors, clip})
        connect(box, &QComboBox::currentIndexChanged, this, [this] { delay.start(); });
    connect(reset, &QPushButton::clicked, this, [this] {
        palette = {};
        dye.clear();
        showPalette();
        rebuild();
    });
    connect(close, &QPushButton::clicked, this, [this] { reject(); });
    connect(apply, &QPushButton::clicked, this, [this] {
        if (delay.isActive())
            rebuild();
        if (ready)
            accept();
    });
    showPalette();
    rebuild();
}
void CharacterDialog::guide(const QString &journey) {
    way->setText(journey);
    way->show();
    apply->setText("Save and model");
}
void CharacterDialog::fillParts() {
    for (auto *box : {face, hair, outfit, colors})
        box->addItem("Keep current", QString());
    clip->addItem("Keep existing animations", QString());
    face->addItem("No face", "none");
    face->addItem("Default face", "style:base");
    hair->addItem("No hair", "none");
    outfit->addItem("No outfit", "none");
    for (auto [id, label] : {std::pair{"vivo", "Flowing hair"}, {"short", "Short"}, {"bob", "Bob"}, {"long", "Long"}})
        hair->addItem(label, QString("style:") + id);
    for (auto [id, label] : {std::pair{"aurora", "Aurora cloak"}, {"hooded", "Hooded cloak"}, {"astral", "Astral"},
                             {"ranger", "Ranger"}, {"academy", "Academy"}})
        outfit->addItem(label, QString("style:") + id);
    const QMap<QString, QComboBox *> boxes{{"face", face}, {"hair", hair}, {"outfit", outfit}, {"colors", colors}, {"clip", clip}};
    for (const auto &file : QDir(library).entryInfoList(patterns(pieceSuffixes), QDir::Files, QDir::Name)) {
        try {
            const auto piece = readPiece(file.filePath());
            if (!boxes.contains(piece.kind))
                continue;
            QPixmap picture;
            picture.loadFromData(piece.preview, "PNG");
            boxes[piece.kind]->addItem(QIcon(picture), "Library · " + piece.name, file.filePath());
        } catch (const std::exception &) {
            // The library panel counts the damaged ones.
        }
    }
}
CharacterPlan CharacterDialog::plan() const {
    CharacterPlan p;
    p.face = face->currentData().toString();
    p.hair = hair->currentData().toString();
    p.outfit = outfit->currentData().toString();
    p.colors = colors->currentData().toString();
    if (const auto path = clip->currentData().toString(); !path.isEmpty())
        p.clips << path;
    p.palette = palette;
    return p;
}
void CharacterDialog::rebuild() {
    delay.stop();
    const auto p = plan();
    ready = false;
    model->image = {};
    try {
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        auto restore = qScopeGuard([] { QGuiApplication::restoreOverrideCursor(); });
        built = buildCharacter(p, base);
        ready = true;
        model->notice = "Preview unavailable";
        if (render)
            model->image = render(built);
        message->clear();
    } catch (const std::exception &e) {
        // A character without its picture can still be used.
        if (!ready)
            model->notice = "Could not assemble character";
        message->setText(QString::fromUtf8(e.what()));
    }
    model->update();
    apply->setEnabled(ready);
}
void CharacterDialog::pick(QColor color) {
    if (dye.isEmpty()) {
        message->setText("Select a color slot first.");
        return;
    }
    if (worn(dye)) {
        auto clothes = palette["outfit"].toObject();
        clothes[dye] = color.name();
        palette["outfit"] = clothes;
    } else
        palette[dye] = color.name();
    showPalette();
    rebuild();
}
void CharacterDialog::showPalette() {
    for (auto it = dyes.begin(); it != dyes.end(); ++it) {
        const auto value = worn(it.key()) ? palette.value("outfit").toObject().value(it.key()) : palette.value(it.key());
        QPixmap swatch(14, 14);
        swatch.fill(value.isString() ? QColor(value.toString()) : Qt::transparent);
        it.value()->setIcon(QIcon(swatch));
        it.value()->setChecked(it.key() == dye);
    }
}
} // namespace deylam
