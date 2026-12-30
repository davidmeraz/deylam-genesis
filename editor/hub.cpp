#include "hub.h"
#include "referenceplate.h"
#include <QtWidgets>
namespace deylam {
Hub::Hub(QString where, Actions given) : root(std::move(where)), actions(std::move(given)) {
    setObjectName("hub");
    setWindowTitle("Inicio · Deylam Genesis");
    resize(1160, 800);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    // Chosen project
    auto *hero = new QFrame;
    hero->setObjectName("hubHero");
    outer->addWidget(hero);
    auto *front = new QHBoxLayout(hero);
    front->setContentsMargins(22, 18, 22, 18);
    front->setSpacing(24);
    picture = new ReferencePlate;
    picture->setObjectName("hubPicture");
    picture->setFixedSize(272, 272);
    front->addWidget(picture);
    auto *facts = new QVBoxLayout;
    front->addLayout(facts, 1);
    facts->addStretch();
    kind = plainLabel({});
    title = plainLabel({}, false);
    title->setObjectName("hubName");
    path = new JourneyPath;
    state = plainLabel({});
    message = plainLabel({}, false);
    message->hide();
    for (auto *widget : std::initializer_list<QWidget *>{kind, title, path, state, message})
        facts->addWidget(widget);
    auto *buttons = new QHBoxLayout;
    facts->addSpacing(8);
    facts->addLayout(buttons);
    enter = plainButton({}, "hubEnter", true);
    enter->setMinimumWidth(240);
    edit = plainButton("Abrir en el editor", "hubEdit");
    scenes = new QToolButton;
    scenes->setObjectName("hubScenes");
    scenes->setText("Otras escenas");
    more = new QToolButton;
    more->setObjectName("hubMore");
    more->setText("Más");
    for (auto *button : {scenes, more}) {
        button->setPopupMode(QToolButton::InstantPopup);
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        button->setMenu(new QMenu(button));
    }
    for (auto *button : std::initializer_list<QWidget *>{enter, edit, scenes, more})
        buttons->addWidget(button);
    buttons->addStretch();
    facts->addStretch();
    auto *corner = new QVBoxLayout;
    front->addLayout(corner);
    auto *other = plainButton("Abrir otro archivo…", "hubBrowse");
    auto *close = plainButton("Ir al editor", "hubClose");
    corner->addWidget(other);
    corner->addWidget(close);
    corner->addStretch();
    // All of them
    auto *scroll = new QScrollArea;
    scroll->setObjectName("hubPage");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    outer->addWidget(scroll, 1);
    auto *page = new QWidget;
    scroll->setWidget(page);
    auto *list = new QVBoxLayout(page);
    list->setContentsMargins(18, 6, 18, 18);
    const auto section = [&](ProjectKind which, const QString &name, const char *id, const QString &make, const char *makeId,
                             const QString &empty, std::function<void()> create) {
        auto &s = sections[int(which)];
        s.box = new QWidget;
        list->addWidget(s.box);
        auto *box = new QVBoxLayout(s.box);
        box->setContentsMargins(0, 8, 0, 0);
        auto *head = new QHBoxLayout;
        box->addLayout(head);
        auto *label = plainLabel(name, false);
        label->setObjectName("hubTitle");
        head->addWidget(label);
        head->addStretch();
        auto *button = plainButton(make, makeId);
        head->addWidget(button);
        connect(button, &QPushButton::clicked, this, [create] { create(); });
        s.empty = plainLabel(empty);
        box->addWidget(s.empty);
        s.shelf = new Shelf(id);
        s.shelf->setContextMenuPolicy(Qt::CustomContextMenu);
        box->addWidget(s.shelf);
        connect(s.shelf, &QListWidget::itemSelectionChanged, this, [this, shelf = s.shelf] {
            const auto scene = shelf->selectedItems().isEmpty() ? QString() : shelf->scene(shelf->currentRow());
            for (int i = 0; i < projects.size() && !scene.isEmpty(); ++i)
                if (projects[i].scene == scene)
                    choose(i);
        });
        connect(s.shelf, &QListWidget::itemActivated, this, [this] { enterProject(); });
        connect(s.shelf, &QListWidget::customContextMenuRequested, this, [this, shelf = s.shelf](QPoint at) {
            if (shelf->itemAt(at))
                more->menu()->popup(shelf->viewport()->mapToGlobal(at));
        });
    };
    section(ProjectKind::Character, "Personajes", "hubCharacters", "Nuevo personaje", "hubNewCharacter",
            "Todavía no tienes personajes. Elige una base, dibuja sus vistas y ármalo con tus piezas.", [this] { actions.createCharacter({}); });
    section(ProjectKind::Base, "Bases", "hubBases", "Nueva base", "hubNewBase",
            "Una base es un cuerpo del que salen muchos personajes. Con tres o cuatro alcanza para casi todo un juego.",
            [this] { actions.createBase(); });
    section(ProjectKind::Object, "Objetos", "hubObjects", "Nuevo objeto", "hubNewObject", "Muebles, armas y utilería.",
            [this] { actions.createObject(); });
    list->addStretch();
    covers.ready = [this](const QString &scene, const QImage &image) {
        for (auto &s : sections)
            s.shelf->picture(scene, image);
        if (const auto *p = chosen(); p && p->scene == scene) {
            picture->image = image;
            picture->update();
        }
    };
    connect(enter, &QPushButton::clicked, this, [this] { enterProject(); });
    connect(edit, &QPushButton::clicked, this, [this] {
        if (const auto *p = chosen())
            actions.open(QString(p->scene), ModelingStep);
    });
    connect(other, &QPushButton::clicked, this, [this] { actions.browse(); });
    connect(close, &QPushButton::clicked, this, [this] { actions.leave(); });
    auto *menu = more->menu();
    menu->addAction("Cambiar el nombre…", this, [this] {
        if (const auto *p = chosen())
            if (const auto name = ask("Cambiar el nombre", p->name); !name.isEmpty())
                rename(name);
    })->setObjectName("hubRename");
    menu->addAction("Duplicar…", this, [this] {
        if (const auto *p = chosen())
            if (const auto name = ask("Duplicar", p->name + " 2"); !name.isEmpty())
                duplicate(name);
    })->setObjectName("hubDuplicate");
    menu->addAction("Abrir la carpeta", this, [this] {
        if (const auto *p = chosen())
            QDesktopServices::openUrl(QUrl::fromLocalFile(p->folder));
    });
    menu->addSeparator();
    auto *move = menu->addAction("", this, [this] {
        if (const auto *p = chosen())
            attempt([folder = p->folder, base = p->kind == ProjectKind::Base] {
                setProjectKind(folder, base ? ProjectKind::Character : ProjectKind::Base);
                return folder;
            });
    });
    move->setObjectName("hubMove");
    connect(menu, &QMenu::aboutToShow, this, [this, move] {
        const auto *p = chosen();
        move->setVisible(p && p->kind != ProjectKind::Object);
        move->setText(p && p->kind == ProjectKind::Base ? "Pasar a Personajes" : "Usar como base");
    });
}
const ProjectEntry *Hub::chosen() const {
    return current < 0 || current >= projects.size() ? nullptr : &projects[current];
}
void Hub::say(const QString &words) {
    message->setText(words);
    message->setVisible(!words.isEmpty());
}
void Hub::reload(const QString &select) {
    const auto before = !select.isEmpty() ? select : chosen() ? chosen()->folder : QString();
    projects = listProjects(root);
    int choice = projects.isEmpty() ? -1 : 0;
    for (auto &s : sections) {
        const QSignalBlocker block(s.shelf);
        s.shelf->clear();
    }
    for (int i = 0; i < projects.size(); ++i) {
        const auto &p = projects[i];
        auto *shelf = sections[int(p.kind)].shelf;
        shelf->add(p.name, p.scene, dateText(p.modified), p.kind == ProjectKind::Character ? p.step : int(ModelingStep));
        shelf->picture(p.scene, covers.get(p.scene));
        if (p.folder == before)
            choice = i;
    }
    for (auto &s : sections) {
        s.shelf->setVisible(s.shelf->count());
        s.empty->setVisible(!s.shelf->count());
    }
    choose(choice);
}
void Hub::choose(int project) {
    current = project;
    say({});
    const auto *p = chosen();
    for (auto &s : sections) {
        const QSignalBlocker block(s.shelf);
        s.shelf->clearSelection();
        for (int i = 0; p && i < s.shelf->count(); ++i)
            if (s.shelf->scene(i) == p->scene)
                s.shelf->setCurrentRow(i);
    }
    for (auto *widget : std::initializer_list<QWidget *>{picture, more, state})
        widget->setVisible(p);
    const bool base = p && p->kind == ProjectKind::Base, character = !p || p->kind == ProjectKind::Character;
    path->setVisible(character);
    path->step = p ? p->step : int(BaseStep);
    path->update();
    edit->setVisible(base);
    scenes->setVisible(p && p->scenes.size() > 1);
    scenes->menu()->clear();
    if (!p) {
        kind->setText("Bienvenido a Genesis");
        title->setText("Crea tu primer personaje");
        enter->setText("Elegir la base");
        return;
    }
    kind->setText(base ? "Base" : character ? "Personaje" : "Objetos");
    title->setText(p->name);
    state->setText(QString("%1 · %2").arg(dateText(p->modified), p->scenes.size() == 1 ? QString("1 escena") : QString("%1 escenas").arg(p->scenes.size())));
    enter->setText(base                                 ? "Crear personaje con esta base"
                   : character && p->step < ModelingStep ? "Seguir en " + journeyLabels[p->step]
                                                         : "Abrir " + fontMetrics().elidedText(QFileInfo(p->scene).completeBaseName(), Qt::ElideRight, 220));
    picture->image = covers.get(p->scene);
    picture->notice = "Dibujando la vista…";
    picture->update();
    for (const auto &scene : p->scenes.mid(0, 30))
        scenes->menu()->addAction(QDir(p->folder).relativeFilePath(scene).chopped(5) + "\t" + dateText(QFileInfo(scene).lastModified()), this,
                                  [this, scene] { actions.open(scene, ModelingStep); });
}
void Hub::enterProject() {
    const auto *p = chosen();
    if (!p)
        return actions.createCharacter({});
    const auto project = *p; // Opening can reload the list
    if (project.kind == ProjectKind::Base)
        actions.createCharacter(project.scene);
    else
        actions.open(project.scene, project.kind == ProjectKind::Character ? project.step : int(ModelingStep));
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
void Hub::rename(const QString &name) {
    if (const auto *p = chosen())
        attempt([&, project = *p] {
            require(!actions.inUse(project.folder), "Este proyecto está abierto en el editor. Abre otro antes de cambiarle el nombre.");
            return renameProject(project, name);
        });
}
void Hub::duplicate(const QString &name) {
    if (const auto *p = chosen())
        attempt([&, project = *p] { return duplicateProject(project, name); });
}
} // namespace deylam
