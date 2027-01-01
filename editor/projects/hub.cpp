#include "projects/hub.h"
#include <QtWidgets>
namespace deylam {
namespace {
constexpr int columns = 3, places = 6;
constexpr QSize wanted{1500, 1000};
} // namespace
Hub::Hub(QString where, Actions given) : root(std::move(where)), actions(std::move(given)) {
    setObjectName("hub");
    setWindowTitle("Inicio · Deylam Genesis");
    setFixedSize(wanted); // A fixed size also makes tiling desktops float it
    auto *window = new QVBoxLayout(this);
    window->setContentsMargins(0, 0, 0, 0);
    screens = new QStackedWidget;
    window->addWidget(screens);
    auto *home = new QWidget;
    screens->addWidget(home);
    auto *inside = new QWidget;
    screens->addWidget(inside);
    pageBody = new QVBoxLayout(inside);
    pageBody->setContentsMargins(26, 18, 26, 18);
    auto *bar = new QHBoxLayout;
    pageBody->addLayout(bar);
    auto *back = plainButton("←   Volver a Inicio", "hubBack");
    bar->addWidget(back);
    bar->addSpacing(12);
    pageTitle = plainLabel({}, false);
    pageTitle->setObjectName("hubTitle");
    pageTitle->setWordWrap(false);
    bar->addWidget(pageTitle, 1);
    connect(back, &QPushButton::clicked, this, [this] { reject(); });
    auto *page = new QVBoxLayout(home);
    page->setContentsMargins(0, 34, 0, 26);
    page->setSpacing(18);
    const auto row = [&] {
        auto *line = new QHBoxLayout;
        line->setContentsMargins(135, 0, 135, 0);
        page->addLayout(line);
        return line;
    };
    auto *header = row();
    auto *logo = new QLabel;
    logo->setPixmap(QIcon(":/assets/genesis.svg").pixmap(38, 38));
    header->addWidget(logo);
    header->addSpacing(6);
    auto *brand = plainLabel("Deylam Genesis", false);
    brand->setObjectName("hubBrand");
    brand->setWordWrap(false);
    header->addWidget(brand);
    header->addStretch();
    auto *version = plainLabel("VERSIÓN " GENESIS_VERSION, false);
    version->setObjectName("hubCaption");
    version->setWordWrap(false);
    header->addWidget(version);
    header->addSpacing(16);
    auto *folder = plainButton("Genesis Projects   ↗", "hubFolder");
    folder->setToolTip(root);
    auto *close = plainButton("Ir al editor", "hubClose");
    header->addWidget(folder);
    header->addWidget(close);
    auto *heading = row();
    tabs = new QButtonGroup(this);
    auto *names = new QHBoxLayout;
    names->setSpacing(26);
    heading->addLayout(names);
    heading->addStretch();
    tools = new QStackedWidget;
    tools->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    heading->addWidget(tools);
    auto *notice = row();
    message = plainLabel({}, false);
    message->setObjectName("hubMessage");
    message->hide();
    notice->addWidget(message);
    stack = new QStackedWidget;
    page->addWidget(stack, 1);
    auto *browse = plainButton("Abrir archivo…", "hubBrowse");
    auto *newCharacter = plainButton("+   Nuevo personaje", "hubNewCharacter");
    auto *newBase = plainButton("+   Nueva base", "hubNewBase");
    auto *import = plainButton("Importar modelo…", "hubImport");
    auto *newObject = plainButton("+   Nuevo objeto", "hubNewObject");
    pages[int(ProjectKind::Character)].make = [this] { actions.createCharacter({}); };
    pages[int(ProjectKind::Base)].make = [this] { actions.createBase(); };
    pages[int(ProjectKind::Object)].make = [this] { actions.createObject(); };
    addPage(ProjectKind::Character, "Personajes", "hubCharacters", {browse, newCharacter});
    addPage(ProjectKind::Base, "Bases", "hubBases", {newBase});
    addPage(ProjectKind::Object, "Objetos", "hubObjects", {import, newObject});
    for (int i = 0; i < 3; ++i)
        names->addWidget(tabs->button(i));
    connect(tabs, &QButtonGroup::idClicked, this, [this](int id) { showTab(ProjectKind(id)); });
    connect(browse, &QPushButton::clicked, this, [this] { actions.browse(); });
    connect(import, &QPushButton::clicked, this, [this] { actions.importObject(); });
    connect(close, &QPushButton::clicked, this, [this] { actions.leave(); });
    connect(folder, &QPushButton::clicked, this, [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(root)); });
    covers.ready = [this](const QString &scene, const QImage &image) {
        for (auto &p : pages)
            for (auto *card : p.cards)
                card->picture(scene, image);
    };
    showTab(ProjectKind::Character);
}
void Hub::addPage(ProjectKind kind, const QString &name, const char *id, const QList<QPushButton *> &buttons) {
    auto &p = pages[int(kind)];
    auto *tab = plainButton(name, (QString(id) + "Tab").toLatin1());
    tab->setProperty("hubTab", true);
    tab->setCheckable(true);
    tab->setCursor(Qt::PointingHandCursor);
    tabs->addButton(tab, int(kind));
    auto *bar = new QWidget;
    auto *line = new QHBoxLayout(bar);
    line->setContentsMargins(0, 0, 0, 0);
    line->addStretch();
    for (auto *button : buttons)
        line->addWidget(button);
    p.makeText = buttons.last()->text().mid(1).trimmed();
    buttons.last()->setProperty("hubMake", true);
    connect(buttons.last(), &QPushButton::clicked, this, [make = p.make] { make(); });
    tools->addWidget(bar);
    p.scroll = new QScrollArea;
    p.scroll->setObjectName(id);
    p.scroll->setProperty("hubPage", true);
    p.scroll->setWidgetResizable(true);
    p.scroll->setFrameShape(QFrame::NoFrame);
    p.scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *content = new QWidget;
    p.scroll->setWidget(content);
    auto *outer = new QVBoxLayout(content);
    outer->setContentsMargins(135, 4, 135, 10);
    p.grid = new QGridLayout;
    p.grid->setSpacing(28);
    for (int i = 0; i < columns; ++i)
        p.grid->setColumnStretch(i, 1);
    outer->addLayout(p.grid);
    outer->addStretch();
    stack->addWidget(p.scroll);
}
int Hub::run(QDialog &page) {
    require(!current, "Termina primero la página abierta");
    page.setWindowFlags(Qt::Widget);
    page.setAttribute(Qt::WA_Moved); // A dialog centers itself unless it was moved
    pageTitle->setText(page.windowTitle());
    pageBody->addWidget(&page, 1);
    current = &page;
    screens->setCurrentIndex(1);
    page.show();
    QEventLoop loop;
    connect(&page, &QDialog::finished, &loop, &QEventLoop::quit);
    loop.exec();
    current = nullptr;
    pageBody->removeWidget(&page);
    page.hide();
    page.setParent(nullptr);
    screens->setCurrentIndex(0);
    return page.result();
}
void Hub::reject() {
    current ? current->reject() : QDialog::reject();
}
ProjectKind Hub::tab() const {
    return ProjectKind(stack->currentIndex());
}
void Hub::showTab(ProjectKind kind) {
    say({});
    tabs->button(int(kind))->setChecked(true);
    stack->setCurrentIndex(int(kind));
    tools->setCurrentIndex(int(kind));
    // Only what is on the screen is drawn.
    for (auto *card : pages[int(kind)].cards)
        card->picture(card->scene(), covers.get(card->scene(), kind == ProjectKind::Base));
}
void Hub::say(const QString &words) {
    message->setText(words);
    message->setVisible(!words.isEmpty());
}
void Hub::reload(const QString &select) {
    std::array<QList<ProjectEntry>, 3> found;
    auto shown = tab();
    for (const auto &project : listProjects(root))
        found[int(project.kind)] << (project.kind == ProjectKind::Object ? collections(project) : QList{project});
    for (int kind = 0; kind < 3; ++kind) {
        fill(ProjectKind(kind), found[kind], select);
        if (std::ranges::any_of(found[kind], [&](const auto &p) { return p.folder == select; }))
            shown = ProjectKind(kind);
    }
    showTab(shown);
}
void Hub::fill(ProjectKind kind, const QList<ProjectEntry> &projects, const QString &select) {
    auto &p = pages[int(kind)];
    for (auto *widget : std::exchange(p.widgets, {})) {
        p.grid->removeWidget(widget);
        widget->hide();
        widget->deleteLater(); // The change can come from the menu of the card
    }
    p.cards.clear();
    const auto place = [&](QWidget *widget) {
        p.grid->addWidget(widget, int(p.widgets.size()) / columns, int(p.widgets.size()) % columns);
        p.widgets << widget;
    };
    for (const auto &project : projects) {
        auto *card = new ProjectCard(project);
        card->setProperty("current", project.folder == select);
        card->enter = [this, card] { enter(card); };
        card->changed = [this, card, kind] { card->picture(card->scene(), covers.get(card->scene(), kind == ProjectKind::Base)); };
        connect(card->menu, &QMenu::aboutToShow, this, [this, card] { fillMenu(card->menu, card); });
        p.cards << card;
        place(card);
    }
    do {
        auto *empty = plainButton(p.widgets.size() == projects.size() ? "+\n" + p.makeText : QString("+"), "hubEmpty");
        empty->setAccessibleName(p.makeText);
        empty->setToolTip(p.makeText);
        empty->setFixedHeight(ProjectCard::cardHeight);
        empty->setCursor(Qt::PointingHandCursor);
        connect(empty, &QPushButton::clicked, this, [make = p.make] { make(); });
        place(empty);
    } while (p.widgets.size() < places || p.widgets.size() % columns);
}
void Hub::fillMenu(QMenu *menu, const ProjectCard *card) {
    menu->clear();
    const auto p = card->project;
    if (p.kind == ProjectKind::Base)
        menu->addAction("Abrir en el editor", this, [this, scene = card->scene()] { actions.open(scene, ModelingStep); })->setObjectName("hubEdit");
    // A folder with other collections inside keeps its name.
    const auto &all = cards(p.kind);
    if (std::ranges::none_of(all, [&](const auto *other) { return other->project.folder.startsWith(p.folder + "/"); }))
        menu->addAction("Cambiar el nombre…", this, [this, p] {
            if (const auto name = ask("Cambiar el nombre", p.name); !name.isEmpty())
                rename(p, name);
        })->setObjectName("hubRename");
    if (p.kind != ProjectKind::Object) {
        menu->addAction("Duplicar…", this, [this, p] {
            if (const auto name = ask("Duplicar", p.name + " 2"); !name.isEmpty())
                duplicate(p, name);
        })->setObjectName("hubDuplicate");
        const bool base = p.kind == ProjectKind::Base;
        menu->addAction(base ? "Pasar a Personajes" : "Usar como base", this, [this, p, base] {
            attempt([&] {
                setProjectKind(p.folder, base ? ProjectKind::Character : ProjectKind::Base);
                return p.folder;
            });
        })->setObjectName("hubMove");
    }
    menu->addSeparator();
    menu->addAction("Abrir la carpeta", this, [p] { QDesktopServices::openUrl(QUrl::fromLocalFile(p.folder)); });
    if (p.kind == ProjectKind::Character) {
        menu->addSeparator();
        menu->addAction("Eliminar…", this, [this, p] { remove(p); })->setObjectName("hubRemove");
    }
}
void Hub::enter(const ProjectCard *card) {
    const auto scene = card->scene(); // Opening can reload the cards
    const int step = card->step();
    if (card->project.kind == ProjectKind::Base)
        actions.createCharacter(scene);
    else
        actions.open(scene, step);
}
QString Hub::ask(const QString &heading, const QString &name) {
    bool agreed = false;
    const auto text = QInputDialog::getText(this, heading, "Nombre", QLineEdit::Normal, name, &agreed);
    return agreed ? text : QString();
}
void Hub::attempt(const std::function<QString()> &change) {
    try {
        reload(change());
    } catch (const std::exception &e) {
        say(QString::fromUtf8(e.what()));
    }
}
void Hub::rename(const ProjectEntry &project, const QString &name) {
    attempt([&] {
        require(!actions.inUse(project.folder), "Este proyecto está abierto en el editor. Abre otro antes de cambiarle el nombre.");
        return renameProject(project, name);
    });
}
void Hub::duplicate(const ProjectEntry &project, const QString &name) {
    attempt([&] { return duplicateProject(project, name); });
}
void Hub::remove(ProjectEntry project) {
    attempt([&] {
        require(!actions.inUse(project.folder), "Este personaje está abierto en el editor. Abre otro antes de eliminarlo.");
        QMessageBox box(QMessageBox::NoIcon, "Eliminar personaje", QString("¿Eliminar «%1»?").arg(project.name), QMessageBox::Cancel, this);
        box.setObjectName("removeProject");
        box.setTextFormat(Qt::PlainText);
        box.setInformativeText(QString("Toda su carpeta va a la papelera, con %1 y sus dibujos. Puedes recuperarla desde allí.")
                                   .arg(project.scenes.size() == 1 ? QString("su escena") : QString("sus %1 escenas").arg(project.scenes.size())));
        box.button(QMessageBox::Cancel)->setText("Cancelar");
        auto *agree = box.addButton("Mover a la papelera", QMessageBox::DestructiveRole);
        agree->setObjectName("confirmRemove");
        box.setDefaultButton(QMessageBox::Cancel);
        box.setEscapeButton(QMessageBox::Cancel);
        box.exec();
        if (box.clickedButton() == agree) {
            removeProject(project);
            say(QString("«%1» está en la papelera.").arg(project.name));
        }
        return QString();
    });
}
void Hub::showEvent(QShowEvent *event) {
    QDialog::showEvent(event);
    // Wayland tells the real screen only once the window is there.
    QTimer::singleShot(250, this, [this] { setFixedSize(wanted.boundedTo(screen()->availableSize() - QSize(48, 64))); });
}
} // namespace deylam
