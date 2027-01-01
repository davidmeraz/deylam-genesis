#include "project/formats.h"
#include "projects/basedialog.h"
#include "anatomy/anatomy.h"
#include "project/cover.h"
#include "project/newcharacter.h"
#include "references/referenceplate.h"
#include "ui/theme.h"
#include <QtWidgets>
namespace deylam {
namespace {
constexpr int plateSize = 640;
// The same window for every body, so a short one looks short.
const CoverFrame measureFrame{{0, 1.08f, 0}, 2.36f};
struct BodyType {
    const char *id, *label;
    J offsets; // Over the measures of the body it starts from
};
const QList<BodyType> &bodyTypes() {
    static const QList<BodyType> list{
        {"original", "Original", {}},
        {"slim", "Slim", {{"shoulders", -6}, {"chest", -8}, {"waist", -8}, {"hips", -4}, {"depth", -6}}},
        {"athletic", "Athletic", {{"shoulders", 8}, {"chest", 8}, {"waist", -4}, {"depth", 2}}},
        {"sturdy", "Sturdy", {{"heads", -.4}, {"shoulders", 10}, {"chest", 14}, {"waist", 16}, {"hips", 10}, {"depth", 14}}},
        {"stylized", "Stylized", {{"heads", .6}, {"legs", 2}, {"shoulders", 2}, {"waist", -8}, {"arms", 3}}}};
    return list;
}
Scene loadBase(const QString &base) {
    return buildCharacter({}, characterBase(base));
}
QLineEdit *nameField(const QString &hint) {
    auto *field = new QLineEdit;
    field->setObjectName("characterName");
    field->setMaxLength(60);
    field->setPlaceholderText(hint);
    return field;
}
} // namespace
// Body with its height and its heads marked at the side.
class BodyPlate final : public QWidget {
  public:
    QImage image;
    float height = 0, heads = 0;
    BodyPlate() { setMinimumSize(420, 420); }

  private:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHints(QPainter::SmoothPixmapTransform | QPainter::Antialiasing);
        p.fillRect(rect(), palette().base());
        if (image.isNull())
            return;
        const int side = std::min(width(), QWidget::height());
        const QRectF area((width() - side) / 2., (QWidget::height() - side) / 2., side, side);
        p.drawImage(area, image);
        const auto at = [&](float y) { return area.center().y() - (y - measureFrame.center.y()) * side / measureFrame.height; };
        QColor line(themeAccent);
        for (int k = 0; k < int(std::ceil(heads)); ++k) {
            line.setAlpha(k ? 60 : 200);
            p.setPen(QPen(line, 1, k ? Qt::DotLine : Qt::SolidLine));
            const float y = height - k * height / heads;
            p.drawLine(QPointF(area.left() + 12, at(y)), QPointF(area.right() - 12, at(y)));
        }
        line.setAlpha(200);
        p.setPen(line);
        p.drawLine(QPointF(area.left() + 12, at(0)), QPointF(area.right() - 12, at(0)));
        const QLocale english(QLocale::English);
        p.drawText(QRectF(area.left() + 14, at(height) - 24, 260, 20), Qt::AlignVCenter,
                   QString("%1 cm · %2 heads").arg(english.toString(height * 100, 'f', 0), english.toString(heads, 'f', 1)));
    }
};
BaseDialog::BaseDialog(QWidget *parent, QString where, const QString &chosen, CreateProject make)
    : QDialog(parent), root(std::move(where)), create(std::move(make)) {
    setObjectName("baseDialog");
    setWindowTitle("New character · Base");
    resize(1160, 760);
    auto *outer = new QVBoxLayout(this);
    outer->addWidget(plainLabel(journeyText(BaseStep)));
    auto *columns = new QHBoxLayout;
    outer->addLayout(columns, 1);
    bases = new Shelf("bases");
    columns->addWidget(bases, 1);
    auto *side = new QWidget;
    side->setFixedWidth(400);
    columns->addWidget(side);
    auto *right = new QVBoxLayout(side);
    right->setContentsMargins(0, 0, 0, 0);
    plate = new ReferencePlate;
    plate->setMinimumHeight(300);
    right->addWidget(plate, 1);
    right->addWidget(plainLabel("Genesis copies the body, skeleton and animations. The original project stays unchanged."));
    name = nameField("Character name");
    right->addWidget(name);
    next = plainButton("Create and describe", "createBase", true);
    right->addWidget(next);
    auto *other = plainButton("Start from a file…", "otherBase");
    right->addWidget(other);
    message = plainLabel({}, false);
    outer->addWidget(message);
    covers.ready = [this](const QString &scene, const QImage &image) { bases->picture(scene, image); };
    const auto add = [this](const QString &label, const QString &scene, const QString &below) {
        bases->add(label, scene, below);
        bases->picture(scene, covers.get(scene, true));
    };
    const auto projects = listProjects(root);
    for (const auto &p : projects)
        if (p.kind == ProjectKind::Base)
            add(p.name, p.scene, "Your base");
    add("Male", "male", "Default");
    add("Female", "female", "Default");
    // Only the working scene of a character is offered.
    for (const auto &p : projects)
        if (p.kind == ProjectKind::Character && QFileInfo(p.scene).completeBaseName() == p.name)
            add(p.name, p.scene, "Character");
    connect(bases, &QListWidget::currentRowChanged, this, [this](int row) { choose(row); });
    connect(name, &QLineEdit::textChanged, this, [this] { refresh(); });
    connect(name, &QLineEdit::returnPressed, next, &QPushButton::click);
    connect(next, &QPushButton::clicked, this, [this] { createCharacter(); });
    connect(other, &QPushButton::clicked, this, [this, add] {
        const auto path = QFileDialog::getOpenFileName(this, "Choose base body", root, documentFilter());
        if (path.isEmpty())
            return;
        add(QFileInfo(path).completeBaseName(), path, "Other file");
        bases->setCurrentRow(bases->count() - 1);
    });
    int first = 0;
    for (int i = 0; i < bases->count(); ++i)
        if (bases->scene(i) == chosen)
            first = i;
    bases->setCurrentRow(first);
    if (loaded.isEmpty())
        choose(first);
    name->setFocus();
}
void BaseDialog::refresh() {
    next->setEnabled(!loaded.isEmpty() && !projectName(name->text()).isEmpty());
}
void BaseDialog::choose(int row) {
    const auto base = bases->scene(row);
    if (base == loaded)
        return;
    loaded.clear();
    plate->image = {};
    try {
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        auto restore = qScopeGuard([] { QGuiApplication::restoreOverrideCursor(); });
        body = loadBase(base);
        plate->image = coverImage(body, {plateSize, plateSize});
        loaded = base;
        message->clear();
    } catch (const std::exception &e) {
        plate->notice = "This project cannot be used as a base";
        message->setText(QString::fromUtf8(e.what()));
    }
    plate->update();
    refresh();
}
void BaseDialog::createCharacter() {
    if (!next->isEnabled())
        return;
    try {
        const auto folder = freeFolder(root, name->text());
        if (create(body, folder + "/" + QFileInfo(folder).fileName() + ".dgp"))
            accept();
    } catch (const std::exception &e) {
        message->setText(QString::fromUtf8(e.what()));
    }
}
BodyDialog::BodyDialog(QWidget *parent, QString where, CreateProject make)
    : QDialog(parent), root(std::move(where)), create(std::move(make)) {
    setObjectName("bodyDialog");
    setWindowTitle("New base");
    resize(1160, 780);
    auto *outer = new QVBoxLayout(this);
    auto *columns = new QHBoxLayout;
    outer->addLayout(columns, 1);
    plate = new BodyPlate;
    columns->addWidget(plate, 1);
    auto *side = new QWidget;
    side->setFixedWidth(450);
    columns->addWidget(side);
    auto *right = new QVBoxLayout(side);
    right->setContentsMargins(0, 0, 0, 0);
    auto *head = plainLabel("New base", false);
    head->setObjectName("hubTitle");
    right->addWidget(head);
    right->addWidget(plainLabel("Start from"));
    source = new QComboBox;
    source->setObjectName("bodySource");
    source->addItem("Default male", "male");
    source->addItem("Default female", "female");
    const auto projects = listProjects(root);
    for (auto which : {ProjectKind::Base, ProjectKind::Character})
        for (const auto &p : projects)
            if (p.kind == which)
                source->addItem(p.name + (which == ProjectKind::Base ? " · base" : " · character"), p.scene);
    right->addWidget(source);
    measures = new QWidget;
    right->addWidget(measures);
    auto *grid = new QGridLayout(measures);
    grid->setContentsMargins(0, 6, 0, 6);
    auto *types = new QHBoxLayout;
    types->setSpacing(4);
    grid->addLayout(types, 0, 0, 1, 3);
    for (const auto &type : bodyTypes()) {
        auto *button = new QToolButton;
        button->setObjectName(QString("type_") + type.id);
        button->setText(type.label);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        types->addWidget(button);
        connect(button, &QToolButton::clicked, this, [this, offsets = type.offsets] { shape(offsets); });
    }
    int row = 1;
    for (const auto &control : controls) {
        auto *slider = new QSlider(Qt::Horizontal);
        slider->setObjectName(QString("measure_") + control.key);
        slider->setRange(0, int(std::lround((control.max - control.min) / control.step)));
        auto *number = new QLabel;
        number->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        number->setMinimumWidth(56);
        auto label = QString::fromLatin1(control.key);
        label[0] = label[0].toUpper();
        grid->addWidget(new QLabel(label), row, 0);
        grid->addWidget(slider, row, 1);
        grid->addWidget(number, row++, 2);
        sliders[control.key] = slider;
        numbers[control.key] = number;
        connect(slider, &QSlider::valueChanged, this, [this, control](int position) {
            values[control.key] = std::min(control.max, control.min + position * control.step);
            showValues();
            delay.start();
        });
        connect(slider, &QSlider::sliderReleased, this, [this] { delay.start(); });
    }
    right->addStretch();
    right->addWidget(plainLabel("Default bases have a smooth surface. Your own bases retain their sculpt, skeleton and animations."));
    name = nameField("Base name");
    right->addWidget(name);
    keep = plainButton("Save base", "saveBase", true);
    right->addWidget(keep);
    message = plainLabel({}, false);
    outer->addWidget(message);
    delay.setSingleShot(true);
    delay.setInterval(20);
    connect(&delay, &QTimer::timeout, this, [this] {
        // While a slider moves, the sculpt waits.
        rebuild(std::ranges::none_of(sliders, [](auto *slider) { return slider->isSliderDown(); }));
    });
    connect(source, &QComboBox::currentIndexChanged, this, [this] { load(); });
    connect(name, &QLineEdit::textChanged, this, [this] { refresh(); });
    connect(name, &QLineEdit::returnPressed, keep, &QPushButton::click);
    connect(keep, &QPushButton::clicked, this, [this] { createBase(); });
    load();
}
void BodyDialog::load() {
    loaded.clear();
    try {
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        auto restore = qScopeGuard([] { QGuiApplication::restoreOverrideCursor(); });
        const auto base = source->currentData().toString();
        start = loadBase(base);
        values = start.anatomy.params;
        loaded = base;
        message->clear();
        showValues();
        rebuild(true);
    } catch (const std::exception &e) {
        plate->image = {};
        plate->update();
        message->setText(QString::fromUtf8(e.what()));
    }
    measures->setEnabled(!loaded.isEmpty());
    refresh();
}
void BodyDialog::shape(const J &offsets) {
    // The height stays, because it is not part of the type.
    const double height = values["height"].toDouble(); // A copy: Qt gives a reference
    values = start.anatomy.params;
    values["height"] = height;
    for (const auto &control : controls)
        if (offsets.contains(control.key))
            values[control.key] = std::clamp(values[control.key].toDouble() + offsets[control.key].toDouble(), control.min, control.max);
    showValues();
    rebuild(true);
}
void BodyDialog::showValues() {
    const QLocale english(QLocale::English);
    for (const auto &control : controls) {
        const double value = values[control.key].toDouble();
        const QSignalBlocker block(sliders[control.key]);
        sliders[control.key]->setValue(int(std::lround((value - control.min) / control.step)));
        numbers[control.key]->setText(english.toString(value, 'f', control.step < 1 ? 1 : 0) + control.unit);
    }
}
void BodyDialog::rebuild(bool fine) {
    delay.stop();
    if (loaded.isEmpty())
        return;
    try {
        body = start;
        if (values != start.anatomy.params)
            execute(body, {{"command", "anatomy.set"}, {"values", values}});
        auto shown = body;
        if (!fine)
            shown.anatomy.detailLevel = 0;
        const int side = fine ? plateSize : plateSize / 2;
        plate->image = coverImage(shown, {side, side}, measureFrame);
        plate->height = values["height"].toDouble() * .01;
        plate->heads = values["heads"].toDouble();
        message->clear();
    } catch (const std::exception &e) {
        message->setText(QString::fromUtf8(e.what()));
    }
    plate->update();
}
void BodyDialog::refresh() {
    keep->setEnabled(!loaded.isEmpty() && !projectName(name->text()).isEmpty());
}
void BodyDialog::createBase() {
    if (!keep->isEnabled())
        return;
    if (delay.isActive())
        rebuild(true);
    try {
        const auto folder = freeFolder(root, name->text());
        // The camera follows the new measures.
        const auto scene = buildCharacter({}, body);
        if (create(scene, folder + "/" + QFileInfo(folder).fileName() + ".dgp"))
            accept();
    } catch (const std::exception &e) {
        message->setText(QString::fromUtf8(e.what()));
    }
}
} // namespace deylam
