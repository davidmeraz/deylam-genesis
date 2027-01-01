#include "projects/hub.h"
#include "animation/sequence.h"
#include <QtWidgets>
namespace deylam {
namespace {
constexpr QSize wanted{1080, 698};
int columns(int width) { return std::clamp(width / 300, 1, 3); }
} // namespace
Hub::Hub(QString where, Actions given) : root(std::move(where)), actions(std::move(given)) {
    setObjectName("hub");
    setWindowTitle("Deylam Genesis Hub");
    center(wanted);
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
    auto *back = plainButton("←   Back to projects", "hubBack");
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
    logo->setPixmap(QIcon(":/assets/genesis.svg").pixmap(QSize(30, 30), devicePixelRatioF()));
    header->addWidget(logo);
    auto *brand = plainLabel("Deylam Genesis", false);
    brand->setObjectName("hubBrand");
    header->addWidget(brand);
    auto *version = plainLabel("v" GENESIS_VERSION, false);
    version->setObjectName("hubCaption");
    header->addWidget(version);
    header->addStretch();
    auto *folder = plainButton({}, "hubFolder");
    folder->setIcon(QIcon(":/assets/hub-folder.svg"));
    folder->setAccessibleName("Projects folder");
    folder->setToolTip("Projects folder · " + root);
    auto *close = plainButton("Open editor  →", "hubClose");
    header->addWidget(folder);
    header->addWidget(close);

    auto *surface = new QFrame;
    surface->setObjectName("hubSurface");
    page->addWidget(surface, 1);
    auto *content = new QVBoxLayout(surface);
    content->setContentsMargins(16, 14, 16, 14);
    content->setSpacing(10);
    auto *heading = new QHBoxLayout;
    content->addLayout(heading);
    auto *title = plainLabel("Projects", false);
    title->setObjectName("hubTitle");
    heading->addWidget(title);
    count = plainLabel({}, false);
    count->setObjectName("hubCount");
    heading->addWidget(count);
    heading->addStretch();
    tabs = new QButtonGroup(this);
    auto *names = new QHBoxLayout;
    names->setSpacing(4);
    tools = new QStackedWidget;
    tools->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    heading->addWidget(tools);
    auto *filters = new QHBoxLayout;
    content->addLayout(filters);
    filters->addLayout(names);
    filters->addStretch();
    search = new QLineEdit;
    search->setObjectName("hubSearch");
    search->setPlaceholderText("Search projects…");
    search->setAccessibleName("Search projects");
    search->setClearButtonEnabled(true);
    search->setMinimumWidth(110);
    search->setMaximumWidth(232);
    filters->addWidget(search, 2);
    sort = new QComboBox;
    sort->setObjectName("hubSort");
    sort->setAccessibleName("Sort projects");
    sort->addItems({"Most recent", "Name A–Z"});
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
    auto *browse = plainButton("Open file…", "hubBrowse");
    auto *newCharacter = plainButton("+   New character", "hubNewCharacter");
    auto *newBase = plainButton("+   New base", "hubNewBase");
    auto *import = plainButton("Import model…", "hubImport");
    auto *newObject = plainButton("+   New object", "hubNewObject");
    pages[int(ProjectKind::Character)].make = [this] { actions.createCharacter({}); };
    pages[int(ProjectKind::Base)].make = [this] { actions.createBase(); };
    pages[int(ProjectKind::Object)].make = [this] { actions.createObject(); };
    addPage(ProjectKind::Character, "Characters", "hubCharacters", {browse, newCharacter});
    addPage(ProjectKind::Base, "Bases", "hubBases", {newBase});
    addPage(ProjectKind::Object, "Objects", "hubObjects", {import, newObject});
    auto *browseAnimation = plainButton("Open file…", "hubBrowseAnimation");
    auto *createAnimation = plainButton("+   New project", "hubNewAnimation");
    pages[int(ProjectKind::Animation)].make = [this] { newAnimation(); };
    addPage(ProjectKind::Animation, "Studio Animations", "hubAnimations", {browseAnimation, createAnimation});
    connect(browseAnimation, &QPushButton::clicked, this, [this] {
        const auto file = QFileDialog::getOpenFileName(this, "Open animation project", animationFolder(root),
                                                       "Genesis sequence (*.dgseq)");
        if (!file.isEmpty())
            openAnimation(file);
    });
    for (int i = 0; i < int(pages.size()); ++i)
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
    connect(search, &QLineEdit::textChanged, this, &Hub::arrange);
    connect(sort, &QComboBox::currentIndexChanged, this, &Hub::arrange);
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
    outer->setContentsMargins(0, 1, 8, 0);
    p.grid = new QGridLayout;
    p.grid->setSpacing(14);
    outer->addLayout(p.grid);
    outer->addStretch();
    p.empty = plainButton("+\n" + p.makeText, "hubEmpty");
    p.empty->setAccessibleName(p.makeText);
    p.empty->setCursor(Qt::PointingHandCursor);
    p.empty->setFixedHeight(ProjectCard::cardHeight);
    p.empty->setParent(content);
    connect(p.empty, &QPushButton::clicked, this, [this, make = p.make] {
        if (search->text().trimmed().isEmpty())
            make();
        else
            search->clear();
    });
    stack->addWidget(p.scroll);
    p.scroll->installEventFilter(this);
}
int Hub::run(QDialog &page) {
    require(!current, "Finish the current step first");
    page.setWindowFlags(Qt::Widget);
    page.setAttribute(Qt::WA_Moved); // A dialog centers itself unless it was moved
    pageTitle->setText(page.windowTitle());
    pageBody->addWidget(&page, 1);
    current = &page;
    center({1160, 780});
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
    center(wanted);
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
    const int index = int(kind);
    tabs->button(index)->setChecked(true);
    tabs->button(index)->setFocus(Qt::OtherFocusReason);
    stack->setCurrentIndex(index);
    tools->setCurrentIndex(index);
    arrange();
    if (kind == ProjectKind::Animation)
        return;
    for (auto *card : pages[index].cards)
        card->picture(card->scene(), covers.get(card->scene(), kind == ProjectKind::Base));
}
void Hub::say(const QString &words) {
    message->setText(words);
    message->setVisible(!words.isEmpty());
}
void Hub::reload(const QString &select) {
    std::array<QList<ProjectEntry>, 4> found;
    found[int(ProjectKind::Animation)] = animationProjects(root);
    auto shown = tab();
    for (const auto &project : listProjects(root))
        found[int(project.kind)] << (project.kind == ProjectKind::Object ? collections(project) : QList{project});
    for (int kind = 0; kind < int(pages.size()); ++kind) {
        fill(ProjectKind(kind), found[kind], select);
        if (std::ranges::any_of(found[kind], [&](const auto &p) {
                return (p.kind == ProjectKind::Animation ? p.scene : p.folder) == select;
            }))
            shown = ProjectKind(kind);
    }
    if (!select.isEmpty())
        search->clear();
    showTab(shown);
}
void Hub::fill(ProjectKind kind, const QList<ProjectEntry> &projects, const QString &select) {
    auto &p = pages[int(kind)];
    for (auto *card : std::exchange(p.cards, {})) {
        p.grid->removeWidget(card);
        card->hide();
        card->deleteLater(); // The change can come from the menu of the card
    }
    for (const auto &project : projects) {
        auto *card = new ProjectCard(project);
        card->setProperty("current", (kind == ProjectKind::Animation ? project.scene : project.folder) == select);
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
    for (int i = 0; i < 3; ++i)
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
    count->setText(query.isEmpty() ? QString::number(n) : QString("%1 of %2").arg(n).arg(ordered.size()));
    p.empty->setVisible(n == 0);
    if (n == 0) {
        p.empty->setText(query.isEmpty() ? "+\n" + p.makeText : "No matching projects\nClear search");
        p.empty->setAccessibleName(query.isEmpty() ? p.makeText : "Clear search");
        p.grid->addWidget(p.empty, 0, 0, 1, p.columns);
    }
    p.scroll->verticalScrollBar()->setValue(0);
}
void Hub::fillMenu(QMenu *menu, const ProjectCard *card) {
    menu->clear();
    const auto p = card->project;
    if (p.kind == ProjectKind::Animation) {
        menu->addAction("Open in Studio Animations", this, [this, p] { openAnimation(p.scene); });
        menu->addAction("Open folder", this, [p] { QDesktopServices::openUrl(QUrl::fromLocalFile(p.folder)); });
        return;
    }
    if (p.kind == ProjectKind::Base)
        menu->addAction("Open in editor", this, [this, scene = card->scene()] { actions.open(scene, ModelingStep); })->setObjectName("hubEdit");
    // A folder with other collections inside keeps its name.
    const auto &all = cards(p.kind);
    if (std::ranges::none_of(all, [&](const auto *other) { return other->project.folder.startsWith(p.folder + "/"); }))
        menu->addAction("Rename…", this, [this, p] {
            if (const auto name = ask("Rename", p.name); !name.isEmpty())
                rename(p, name);
        })->setObjectName("hubRename");
    if (p.kind != ProjectKind::Object) {
        menu->addAction("Duplicate…", this, [this, p] {
            if (const auto name = ask("Duplicate", p.name + " 2"); !name.isEmpty())
                duplicate(p, name);
        })->setObjectName("hubDuplicate");
        const bool base = p.kind == ProjectKind::Base;
        menu->addAction(base ? "Move to Characters" : "Use as base", this, [this, p, base] {
            attempt([&] {
                setProjectKind(p.folder, base ? ProjectKind::Character : ProjectKind::Base);
                return p.folder;
            });
        })->setObjectName("hubMove");
    }
    menu->addSeparator();
    menu->addAction("Open folder", this, [p] { QDesktopServices::openUrl(QUrl::fromLocalFile(p.folder)); });
    if (p.kind == ProjectKind::Character) {
        menu->addSeparator();
        menu->addAction("Delete…", this, [this, p] { remove(p); })->setObjectName("hubRemove");
    }
}
void Hub::newAnimation() {
    auto name = projectName(ask("New animation project", {}));
    if (name.endsWith(".dgseq", Qt::CaseInsensitive))
        name.chop(6);
    if (name.isEmpty())
        return;
    const QDir dir(animationFolder(root));
    const auto file = dir.filePath(name + ".dgseq");
    try {
        require(dir.mkpath("."), "Could not create the Studio Animations folder");
        require(!QFileInfo::exists(file), "A project with this name already exists. Choose another name.");
        Sequence{}.write(file);
    } catch (const std::exception &e) {
        say(QString::fromUtf8(e.what()));
        return;
    }
    search->clear();
    openAnimation(file);
}
void Hub::openAnimation(const QString &file) {
    actions.openAnimation(file);
    // New tracks, Save As and changes to the modification date appear on return.
    reload();
}
void Hub::enter(const ProjectCard *card) {
    const auto scene = card->scene(); // Opening can reload the cards
    const int step = card->step();
    if (card->project.kind == ProjectKind::Animation)
        openAnimation(scene);
    else if (card->project.kind == ProjectKind::Base)
        actions.createCharacter(scene);
    else
        actions.open(scene, step);
}
QString Hub::ask(const QString &heading, const QString &name) {
    bool agreed = false;
    const auto text = QInputDialog::getText(this, heading, "Name", QLineEdit::Normal, name, &agreed);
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
        require(!actions.inUse(project.folder), "Open another project before renaming this one.");
        return renameProject(project, name);
    });
}
void Hub::duplicate(const ProjectEntry &project, const QString &name) {
    attempt([&] { return duplicateProject(project, name); });
}
void Hub::remove(ProjectEntry project) {
    attempt([&] {
        require(!actions.inUse(project.folder), "Open another project before deleting this character.");
        QMessageBox box(QMessageBox::NoIcon, "Delete character", QString("Delete “%1”?").arg(project.name), QMessageBox::Cancel, this);
        box.setObjectName("removeProject");
        box.setTextFormat(Qt::PlainText);
        box.setInformativeText(QString("The entire folder, including %1 and drawings, will move to the trash. You can restore it from there.")
                                   .arg(project.scenes.size() == 1 ? QString("its scene") : QString("its %1 scenes").arg(project.scenes.size())));
        box.button(QMessageBox::Cancel)->setText("Cancel");
        auto *agree = box.addButton("Move to trash", QMessageBox::DestructiveRole);
        agree->setObjectName("confirmRemove");
        box.setDefaultButton(QMessageBox::Cancel);
        box.setEscapeButton(QMessageBox::Cancel);
        box.exec();
        if (box.clickedButton() == agree) {
            removeProject(project);
            say(QString("“%1” was moved to the trash.").arg(project.name));
        }
        return QString();
    });
}
void Hub::center(QSize desired) {
    // A fixed dialog stays floating even on tiling desktops. Only the wizard needs extra space.
    auto *monitor = isVisible() ? screen() : QGuiApplication::screenAt(QCursor::pos());
    const auto available = (monitor ? monitor : screen())->availableGeometry();
    setFixedSize(desired.boundedTo(available.size() - QSize(48, 64)));
    move(available.center() - rect().center());
}
void Hub::showEvent(QShowEvent *event) {
    if (!current)
        center(wanted);
    QDialog::showEvent(event);
}
} // namespace deylam
