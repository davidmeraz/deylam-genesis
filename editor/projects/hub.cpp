#include "projects/hub.h"
#include <QtWidgets>
namespace deylam {
namespace {
constexpr QSize wanted{1280, 860};
constexpr int allProjects = 3;
int columns(int width) { return std::clamp(width / 310, 1, 4); }
} // namespace
Hub::Hub(QString where, Actions given) : root(std::move(where)), actions(std::move(given)) {
    setObjectName("hub");
    setWindowTitle("Inicio · Deylam Genesis");
    setMinimumSize(760, 520);
    resize(wanted);
    auto *window = new QVBoxLayout(this);
    window->setContentsMargins(0, 0, 0, 0);
    screens = new QStackedWidget;
    window->addWidget(screens);
    auto *home = new QWidget;
    home->setObjectName("hubHome");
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
    page->setContentsMargins(14, 10, 14, 14);
    page->setSpacing(10);
    auto *header = new QHBoxLayout;
    page->addLayout(header);
    header->setContentsMargins(4, 0, 4, 0);
    header->setSpacing(10);
    auto *logo = new QLabel;
    logo->setPixmap(QIcon(":/assets/hub-genesis.svg").pixmap(QSize(30, 30), devicePixelRatioF()));
    header->addWidget(logo);
    auto *brand = plainLabel("Deylam Genesis", false);
    brand->setObjectName("hubBrand");
    header->addWidget(brand);
    auto *version = plainLabel("v" GENESIS_VERSION, false);
    version->setObjectName("hubCaption");
    header->addWidget(version);
    header->addStretch();
    auto *folder = plainButton("Carpeta de proyectos", "hubFolder");
    folder->setIcon(QIcon(":/assets/hub-folder.svg"));
    folder->setToolTip(root);
    auto *close = plainButton("Ir al editor  →", "hubClose");
    header->addWidget(folder);
    header->addWidget(close);

    auto *surface = new QFrame;
    surface->setObjectName("hubSurface");
    page->addWidget(surface, 1);
    auto *content = new QVBoxLayout(surface);
    content->setContentsMargins(18, 14, 18, 16);
    content->setSpacing(12);
    auto *heading = new QHBoxLayout;
    content->addLayout(heading);
    auto *title = plainLabel("Proyectos", false);
    title->setObjectName("hubTitle");
    heading->addWidget(title);
    count = plainLabel({}, false);
    count->setObjectName("hubCount");
    heading->addWidget(count);
    heading->addStretch();
    tabs = new QButtonGroup(this);
    auto *names = new QHBoxLayout;
    names->setSpacing(4);
    auto *all = plainButton("Todos", "hubAllTab");
    all->setProperty("hubTab", true);
    all->setCheckable(true);
    all->setCursor(Qt::PointingHandCursor);
    tabs->addButton(all, allProjects);
    names->addWidget(all);
    tools = new QStackedWidget;
    tools->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    heading->addWidget(tools);
    auto *filters = new QHBoxLayout;
    content->addLayout(filters);
    filters->addLayout(names);
    filters->addStretch();
    search = new QLineEdit;
    search->setObjectName("hubSearch");
    search->setPlaceholderText("Buscar proyectos…");
    search->setAccessibleName("Buscar proyectos");
    search->setClearButtonEnabled(true);
    search->setMinimumWidth(134);
    search->setMaximumWidth(300);
    filters->addWidget(search, 2);
    sort = new QComboBox;
    sort->setObjectName("hubSort");
    sort->setAccessibleName("Ordenar proyectos");
    sort->addItems({"Más recientes", "Nombre A–Z"});
    filters->addWidget(sort);
    auto *shortcut = new QShortcut(QKeySequence::Find, home);
    shortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(shortcut, &QShortcut::activated, this, [this] {
        search->setFocus();
        search->selectAll();
    });
    message = plainLabel({}, false);
    message->setObjectName("hubMessage");
    message->hide();
    content->addWidget(message);
    stack = new QStackedWidget;
    content->addWidget(stack, 1);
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
    connect(tabs, &QButtonGroup::idClicked, this, [this](int id) {
        showTab(id == allProjects ? std::nullopt : std::optional(ProjectKind(id)));
    });
    connect(browse, &QPushButton::clicked, this, [this] { actions.browse(); });
    connect(import, &QPushButton::clicked, this, [this] { actions.importObject(); });
    connect(close, &QPushButton::clicked, this, [this] { actions.leave(); });
    connect(folder, &QPushButton::clicked, this, [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(root)); });
    covers.ready = [this](const QString &scene, const QImage &image) {
        for (auto &p : pages)
            for (auto *card : p.cards)
                card->picture(scene, image);
    };
    connect(search, &QLineEdit::textChanged, this, &Hub::arrange);
    connect(sort, &QComboBox::currentIndexChanged, this, &Hub::arrange);
    showTab(std::nullopt);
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
    outer->setContentsMargins(0, 1, 2, 4);
    p.grid = new QGridLayout;
    p.grid->setSpacing(16);
    outer->addLayout(p.grid);
    outer->addStretch();
    p.empty = plainButton("+\n" + p.makeText, "hubEmpty");
    p.empty->setAccessibleName(p.makeText);
    p.empty->setCursor(Qt::PointingHandCursor);
    p.empty->setFixedHeight(ProjectCard::cardHeight);
    p.empty->setParent(content);
    connect(p.empty, &QPushButton::clicked, this, [make = p.make] { make(); });
    stack->addWidget(p.scroll);
    p.scroll->installEventFilter(this);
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
std::optional<ProjectKind> Hub::tab() const {
    return tabs->checkedId() == allProjects ? std::nullopt : std::optional(ProjectKind(stack->currentIndex()));
}
void Hub::showTab(std::optional<ProjectKind> kind) {
    say({});
    // The combined view shares the character toolbar and grid. Move the existing cards
    // between pages so each collection keeps its selected scene and cover.
    const int index = int(kind.value_or(ProjectKind::Character));
    tabs->button(kind ? index : allProjects)->setChecked(true);
    for (int i = 1; i < int(pages.size()); ++i) {
        auto &page = pages[i];
        auto *destination = pages[kind ? i : 0].scroll->widget();
        for (auto *card : page.cards) {
            if (card->parentWidget() != destination)
                card->setParent(destination);
        }
    }
    stack->setCurrentIndex(index);
    tools->setCurrentIndex(index);
    arrange();
    for (const auto &page : pages)
        for (auto *card : page.cards)
            if (!kind || card->project.kind == *kind)
                card->picture(card->scene(), covers.get(card->scene(), card->project.kind == ProjectKind::Base));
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
    if (!select.isEmpty())
        search->clear();
    showTab(shown);
}
void Hub::fill(ProjectKind kind, const QList<ProjectEntry> &projects, const QString &select) {
    auto &p = pages[int(kind)];
    for (auto *card : std::exchange(p.cards, {})) {
        auto &owner = card->parentWidget() == p.scroll->widget() ? p : pages[0];
        owner.grid->removeWidget(card);
        card->hide();
        card->deleteLater(); // The change can come from the menu of the card
    }
    for (const auto &project : projects) {
        auto *card = new ProjectCard(project);
        card->setProperty("current", project.folder == select);
        card->enter = [this, card] { enter(card); };
        card->changed = [this, card, kind] { card->picture(card->scene(), covers.get(card->scene(), kind == ProjectKind::Base)); };
        connect(card->menu, &QMenu::aboutToShow, this, [this, card] { fillMenu(card->menu, card); });
        p.cards << card;
        card->setParent(p.scroll->widget());
    }
}
bool Hub::eventFilter(QObject *obj, QEvent *event) {
    if (event->type() == QEvent::Resize && obj == stack->currentWidget()) {
        const auto &p = pages[stack->currentIndex()];
        if (p.columns != columns(p.scroll->width()))
            arrange();
    }
    return QDialog::eventFilter(obj, event);
}
void Hub::arrange() {
    auto &p = pages[stack->currentIndex()];
    const auto query = search->text().trimmed();
    auto ordered = p.cards;
    if (!tab()) {
        for (int i = 1; i < int(pages.size()); ++i)
            ordered.append(pages[i].cards);
    }
    if (sort->currentIndex() == 0)
        std::stable_sort(ordered.begin(), ordered.end(), [](const auto *a, const auto *b) {
            return a->project.modified > b->project.modified;
        });
    else
        std::stable_sort(ordered.begin(), ordered.end(), [](const auto *a, const auto *b) {
            return QString::localeAwareCompare(a->project.name.toCaseFolded(), b->project.name.toCaseFolded()) < 0;
        });
    while (p.grid->count())
        delete p.grid->takeAt(0);
    p.columns = columns(p.scroll->width());
    for (int i = 0; i < 4; ++i)
        p.grid->setColumnStretch(i, i < p.columns ? 1 : 0);
    int n = 0;
    for (auto *card : ordered) {
        const bool visible = card->project.name.contains(query, Qt::CaseInsensitive);
        card->setVisible(visible);
        if (visible) {
            p.grid->addWidget(card, n / p.columns, n % p.columns);
            ++n;
        }
    }
    count->setText(query.isEmpty() ? QString::number(n) : QString("%1 de %2").arg(n).arg(ordered.size()));
    p.empty->setVisible(query.isEmpty() || n == 0);
    if (query.isEmpty() || n == 0) {
        p.empty->setText(query.isEmpty() ? "+\n" + p.makeText : "Sin resultados\n+ " + p.makeText);
        p.grid->addWidget(p.empty, n / p.columns, n % p.columns);
    }
    p.scroll->verticalScrollBar()->setValue(0);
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
    if (!isMaximized())
        resize(size().boundedTo(screen()->availableSize() - QSize(48, 64)));
}
} // namespace deylam
