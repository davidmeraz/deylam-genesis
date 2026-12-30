#include "studio.h"
namespace deylam {
void Studio::showComparison() {
    if (v->faceReferences() || v->hairReferences()) {
        portraitComparison = true;
        guides->setCurrentWidget(comparison);
        comparisonDock->setWindowTitle("Comparación");
    }
    comparisonDock->show();
    comparisonDock->raise();
}
Studio::Studio(QVulkanInstance &instance, bool batch) : automation(batch) {
    setWindowIcon(QIcon(":/assets/genesis.svg"));
    resize(1440, 900);
    v->setVulkanInstance(&instance);
    auto devices = v->availablePhysicalDevices();
    require(!devices.empty(), "Vulkan sin dispositivos");
    for (int i = 0; i < devices.size(); i++)
        if (devices[i].deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
            v->setPhysicalDeviceIndex(i);
            break;
        }
    v->setPreferredColorFormats({VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM});
    auto *canvas = new QWidget;
    toggleTools = new QToolButton(canvas);
    auto *row = new QHBoxLayout(canvas);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    toggleTools->setObjectName("toggleTools");
    toggleTools->setFocusPolicy(Qt::NoFocus);
    toggleTools->setFixedSize(22, 24);
    toggleTools->setIconSize({14, 14});
    toggleTools->setVisible(!automation);
    auto *edge = new QVBoxLayout;
    edge->addSpacing(10);
    edge->addWidget(toggleTools);
    edge->addStretch();
    row->addLayout(edge);
    viewportContainer = QWidget::createWindowContainer(v);
    viewportContainer->setMinimumSize(360, 260);
    row->addWidget(viewportContainer, 1);
    setCentralWidget(canvas);
    v->info = [this](QString msg) { message(msg); };
    v->changed = [this] { sync(); };
    v->moved = [this] {
        syncViews();
        if (!objects && !animating && !v->motionMode && !v->atelierMode) {
            creationCamera = s.cam;
            creationQuad = s.quad;
            creationStyle = s.style;
        }
    };
    v->commit = [this](Scene old, QString label) { record(old, label); };
    buildMenus();
    buildPanels();
    statusBar()->addWidget(stats, 1);
    auto *study = studyButton = new QToolButton;
    study->setDefaultAction(studyDock->toggleViewAction());
    study->setToolTip("Referencias, consola, historial, IA multivista y línea de tiempo");
    study->setFocusPolicy(Qt::NoFocus);
    statusBar()->addPermanentWidget(study);
    statusBar()->addPermanentWidget(fps);
    if (!automation) {
        restoreGeometry(settings.value("geometry").toByteArray());
        restoreState(settings.value("layout").toByteArray(), layoutVersion);
        libraryOpen = settings.value("objectLibraryOpen", true).toBool();
        // Older layouts always included the full modelling toolbar.
        modelTools->setVisible(settings.value("toolsExpanded", false).toBool());
        if (const int width = settings.value("comparisonWidth").toInt())
            pageWidths[comparison] = width;
        trimTitles();
        for (auto *header : sectionHeaders())
            header->setChecked(
                settings.value("sections/" + header->objectName(), header->isChecked()).toBool());
        s.grid = settings.value("grid", true).toBool();
        s.style = settings.value("style", "solid").toString();
    }
    fps->setText("0 FPS");
    fps->setToolTip("Fotogramas renderizados por segundo y tiempo medio por fotograma");
    elapsed.start();
    connect(&clock, &QTimer::timeout, this, [this] {
        const int n = v->frames;
        const auto ms = std::max<qint64>(1, elapsed.restart());
        viewportFps = (n - lastFrame) * 1000. / ms;
        lastFrame = n;
        if (!v->isValid())
            return;
        const auto *gpu = v->physicalDeviceProperties();
        const auto device = QString::fromUtf8(gpu->deviceName);
        const auto timing = viewportFps > 0
                                ? QString("   ·   %1 ms").arg(1000. / viewportFps, 0, 'f', 1)
                                : QString{};
        fps->setText(QString("Vulkan   ·   %1%2   |   %3 FPS%4    ")
                         .arg(device, gpu->deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU ? " (CPU)" : "")
                         .arg(viewportFps, 0, 'f', 1)
                         .arg(timing));
    });
    clock.start(500);
    if (!automation) {
        // Keep the counter live when stationary. Camera and brush input can
        // still request frames immediately, without rebuilding the surface.
        redraw.setTimerType(Qt::PreciseTimer);
        connect(&redraw, &QTimer::timeout, this, [this] {
            if (!v->isExposed() || !v->isValid())
                return;
            const auto type = v->physicalDeviceProperties()->deviceType;
            const int interval = type == VK_PHYSICAL_DEVICE_TYPE_CPU ? 200 : 16;
            if (redraw.interval() != interval)
                redraw.setInterval(interval);
            v->requestUpdate();
        });
        redraw.start(16);
    }
    sync();
}
void Studio::message(QString msg) {
    log->appendPlainText(msg);
    statusBar()->showMessage(msg, 5500);
}
void Studio::sync() {
    busy = true;
    if (!canDeletePiece() || s.selection.object < 0 || !v->selectedPieces.contains(s.active().name))
        v->selectedPieces.clear();
    if (s.edit) {
        v->motionMode = v->celestialMode = v->atelierMode = v->strandsMode = v->identityMode =
            v->anatomyMode = v->sculptMode = false;
        v->topologyMode = v->drawing = false;
    }
    if (!v->topologyMode || s.selection.object < 0 || !s.active().visible)
        v->drawing = false;
    if (!v->drawing)
        v->corners = {};
    v->refresh();
    syncStages();
    syncViews();
    motionMode->setChecked(v->motionMode);
    motion->sync();
    syncEnvironment();
    intelligence->sync();
    if (!v->faceReferences() && !v->hairReferences())
        portraitComparison = false;
    if ((v->faceReferences() || v->hairReferences()) && !portraitComparison) {
        auto *panel = v->hairReferences() ? hairRefs : faceRefs;
        if (guides->currentWidget() != panel) {
            if (guides->currentWidget() == comparison)
                restoreComparison = !comparisonDock->isHidden();
            guides->setCurrentWidget(panel);
            comparisonDock->setWindowTitle(v->hairReferences() ? "Cabello · Referencias"
                                                               : "Rostro · Referencias");
            if (!automation)
                comparisonDock->show();
        }
        panel->sync();
    } else if (v->limb().active) {
        auto *panel = v->foot.active ? feet : hands;
        auto *upper = v->headNeck.active ? headNeck : torso;
        auto *whole = v->legs.active ? legs : arms;
        const bool reach = v->limb().reach;
        auto *reference = reach                   ? whole->reference
                          : v->limb().upperBody ? upper->reference
                                                : panel->reference;
        if (guides->currentWidget() != reference) {
            if (guides->currentWidget() == comparison)
                restoreComparison = !comparisonDock->isHidden();
            guides->setCurrentWidget(reference);
        }
        comparisonDock->setWindowTitle(QString(v->headNeck.active ? "Cabeza y cuello" :
                                           v->torso.active ? "Torso" : v->arms.active ? "Brazos" :
                                           v->legs.active ? "Piernas" : v->foot.active ? "Pies" : "Manos") +
                                       (v->limb().volume ? " · Volumen" : " · Referencia"));
        if (reach) whole->sync();
        else if (v->limb().upperBody) upper->sync();
        else panel->sync();
    } else if (guides->currentWidget() != comparison) {
        guides->setCurrentWidget(comparison);
        comparisonDock->setWindowTitle("Comparación");
        if (!restoreComparison)
            comparisonDock->hide();
    }
    if (comparingBody != v->bodyMode || comparingOutfit != v->atelierMode) {
        comparingOutfit = v->atelierMode;
        comparingBody = v->bodyMode;
        comparison->configure(comparingOutfit, {}, false, comparingBody);
    } else
        comparison->schedule();
    celestialMode->setChecked(v->celestialMode);
    if (v->celestialMode)
        celestial->sync();
    atelierMode->setChecked(v->atelierMode);
    if (v->atelierMode)
        atelier->sync();
    strandsMode->setChecked(v->strandsMode);
    if (v->strandsMode)
        strands->sync();
    identityMode->setChecked(v->identityMode);
    if (v->identityMode)
        identity->sync();
    anatomyMode->setChecked(v->anatomyMode);
    if (v->anatomyMode && !v->limb().active)
        anatomy->sync();
    topologyMode->setChecked(v->topologyMode);
    if (v->topologyMode)
        topology->sync();
    sculpt->setChecked(v->sculptMode);
    const int page = v->motionMode                          ? 8
                     : v->celestialMode                     ? 7
                     : v->atelierMode                       ? 6
                     : v->strandsMode                       ? 5
                     : v->identityMode                      ? 4
                     : v->headNeck.active && !v->sculptMode ? 12
                     : v->torso.active && !v->sculptMode    ? 11
                     : v->limb().reach && !v->sculptMode    ? (v->legs.active ? 14 : 13)
                     : v->limb().active && !v->sculptMode   ? (v->foot.active ? 10 : 9)
                     : v->anatomyMode                       ? 3
                     : v->topologyMode                      ? 2
                     : v->sculptMode                        ? 1
                                                            : 0;
    if (inspector->currentIndex() != page) {
        inspector->setCurrentIndex(page);
        properties->raise();
    }
    brushes->sync();
    setWindowTitle(
        QString("%1%2  —  Deylam Genesis  " GENESIS_VERSION)
            .arg(dirty ? "* " : "", path.isEmpty() ? "Sin título" : QFileInfo(path).fileName()));
    const int scrollPosition = objects ? tree->verticalScrollBar()->value() : 0;
    const auto selected = objects && tree->currentItem() ? tree->currentItem()->text(0) : QString{};
    tree->clear();
    QMap<QString, QTreeWidgetItem *> roots;
    const int firstObject = v->isolatingHair() ? firstLock(s) : 0;
    const auto &displayed = v->display().meshes;
    int vertices = 0, faces = 0;
    for (int i = firstObject; i < displayed.size(); i++) {
        const auto &m = s.meshes.at(i);
        auto key = m.parent.isEmpty() ? QString("Escena") : m.parent;
        if (!roots.contains(key)) {
            // Projects keep the first name of this group.
            auto *root = new QTreeWidgetItem(tree, {key == "Identidad" ? "Rostro" : key.section('/', -1)});
            root->setData(0, Qt::UserRole, -1);
            if (objects)
                root->setData(0, Qt::UserRole + 1, key);
            root->setExpanded(objects ? !closedGroups.contains(key)
                                      : (key != "Vestuario" && key != "Identidad" && key != "Cabello") ||
                                            (s.selection.object > 0 && s.active().parent == key));
            roots[key] = root;
        }
        auto count = displayed.at(i).points.size();
        vertices += count;
        faces += displayed.at(i).faces.size();
        auto *node = new QTreeWidgetItem(roots[key], {m.name, QString::number(count)});
        node->setData(0, Qt::UserRole, i);
        if (!v->bodyMode)
            node->setCheckState(0, m.visible ? Qt::Checked : Qt::Unchecked);
        if (i == s.selection.object) {
            if (objects && selected != m.name) {
                roots[key]->setExpanded(true);
                closedGroups.remove(key);
            }
            tree->setCurrentItem(node);
        }
    }
    if (objects) {
        library->sync(s);
        if (tree->currentItem() && selected != tree->currentItem()->text(0))
            tree->scrollToItem(tree->currentItem());
        else
            tree->verticalScrollBar()->setValue(scrollPosition);
    }
    timeline->clear();
    for (int i = 0; i < history.items.size(); i++)
        timeline->addItem((i < history.cursor ? "✓  " : "    ") + history.items[i].label);
    timeline->setCurrentRow(history.cursor - 1);
    undo->setEnabled(history.cursor > 0);
    redo->setEnabled(history.cursor < history.items.size());
    bool has = s.selection.object >= 0;
    active->setText(has ? s.active().name : "Sin selección");
    Transform t = has ? s.active().transform : Transform{};
    for (int i = 0; i < 9; i++) {
        fields[i]->setEnabled(has && !s.edit);
        fields[i]->setDecimals(objects && i < 6 ? 2 : 4);
        const auto limit = objects && i < 3 ? 1000000 : 10000;
        fields[i]->setRange(-limit, limit);
        fields[i]->setSingleStep(objects ? (i < 3 ? .1 : i < 6 ? 1 : .05) : .01);
        fields[i]->setValue((i < 3 ? t.position * (objects ? 100.f : 1.f) : i < 6 ? t.rotation : t.scale)[i % 3]);
    }
    grid->setChecked(s.grid);
    axes->setChecked(s.axes);
    quad->setChecked(v->limb().active ? v->limb().quad : s.quad);
    edit->setChecked(s.edit);
    mirror->setChecked(s.sym);
    guide->setChecked(s.guides);
    heads->setValue(s.divisions);
    style->setCurrentIndex(QStringList{"solid", "wire", "edges"}.indexOf(s.style));
    const auto objectCount = displayed.size() - firstObject;
    const auto selectedText = !v->selectedPieces.isEmpty()
                                ? QString("%1 piezas seleccionadas").arg(v->selectedPieces.size())
                                : objects && !s.edit
                                ? (has ? "Pieza activa  ·  " + s.active().name : QString("Sin selección"))
                                : QString("%1 seleccionados").arg(s.selection.vertices.size());
    stats->setText(
        QString("   %1    |    %2    |    %3 vértices    |    %4 caras    |    %5")
            .arg(v->isolatingHair() ? "Solo cabello" : spaceTitle())
            .arg(objects ? (objectCount == 1 ? "1 pieza" : QString("%1 piezas").arg(objectCount))
                         : (objectCount == 1 ? "1 objeto" : QString("%1 objetos").arg(objectCount)))
            .arg(vertices)
            .arg(faces)
            .arg(selectedText));
    syncRef();
    if (pieces && pieces->isVisible())
        pieces->sync();
    busy = false;
}
void Studio::syncRef() {
    auto r = s.refs.value(refKey());
    double vals[] = {r.opacity, r.scale, r.x, r.y};
    for (int i = 0; i < 4; i++) {
        QSignalBlocker block(ref[i]);
        ref[i]->setValue(vals[i]);
        ref[i]->setEnabled(!lock->isChecked() && !r.image.isNull());
    }
}
void Studio::openRadial() {
    if (!v->tool.isEmpty() || v->stroke)
        return;
    const auto cursor = QCursor::pos();
    const QRect area(v->mapToGlobal(QPoint()), v->size());
    radial->popup(area.contains(cursor) ? cursor : area.center(), animating);
}
bool Studio::canDeletePiece() const {
    return objects && !s.edit && !v->sculptMode && !v->topologyMode && !v->drawing &&
           !v->stroke && v->tool.isEmpty();
}
void Studio::cancelBox() {
    boxStart.reset();
    v->selectionBox = {};
    v->refresh(false);
}
QString Studio::pieceLabel() const {
    return v->selectedPieces.isEmpty() ? QString("«%1»").arg(s.meshes.at(s.selection.object).name)
                                        : QString("%1 piezas").arg(v->selectedPieces.size());
}
bool Studio::deletePieces() {
    if (!canDeletePiece() || s.selection.object < 0)
        return false;
    if (v->selectedPieces.isEmpty())
        return dispatch({{"command", "object.delete"}, {"object", s.active().name}});
    return dispatch({{"command", "object.delete"},
                     {"objects", QJsonArray::fromStringList(v->selectedPieces.values())}});
}
void Studio::pieceMenu(QPoint pos) {
    if (s.selection.object < 0)
        return;
    const auto name = s.active().name;
    const auto group = v->selectedPieces;
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->addAction(QMainWindow::style()->standardIcon(QStyle::SP_DialogDiscardButton),
                    "Eliminar " + pieceLabel().replace("&", "&&"), this, [this, name, group] {
        if (s.selection.object >= 0 && s.active().name == name && v->selectedPieces == group)
            deletePieces();
    });
    menu->popup(pos);
}
bool Studio::eventFilter(QObject *watched, QEvent *event) {
    if (watched == v && boxStart) {
        if (!canDeletePiece() || event->type() == QEvent::FocusOut ||
            event->type() == QEvent::KeyPress || event->type() == QEvent::MouseButtonPress) {
            cancelBox();
            if (event->type() == QEvent::KeyPress || event->type() == QEvent::MouseButtonPress)
                return true;
        } else if (event->type() == QEvent::MouseMove || event->type() == QEvent::MouseButtonRelease) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            const auto start = *boxStart;
            const auto end = mouse->position().toPoint();
            const auto pane = v->at(start);
            const bool drag = (end - start).manhattanLength() >= QApplication::startDragDistance();
            const auto box = QRect(start, end).normalized().intersected(pane.rect);
            if (event->type() == QEvent::MouseMove) {
                v->selectionBox = drag ? box : QRect{};
                v->refresh(false);
            } else if (mouse->button() == Qt::LeftButton) {
                cancelBox();
                const bool shift = mouse->modifiers().testFlag(Qt::ShiftModifier);
                if (drag)
                    v->selectBox(pane, box, shift);
                else if (shift) {
                    auto names = v->selectedPieces;
                    if (s.selection.object >= 0)
                        names.insert(s.active().name);
                    const int hit = surface(v->display(), pane, start).object;
                    if (hit >= 0) {
                        const auto name = s.meshes.at(hit).name;
                        if (!names.remove(name))
                            names.insert(name);
                    }
                    v->selectPieces(names);
                } else {
                    v->selectedPieces.clear();
                    v->pick(start, false);
                }
            }
            return true;
        }
    }
    if (watched == v && event->type() == QEvent::KeyPress && canDeletePiece() &&
        static_cast<QKeyEvent *>(event)->matches(QKeySequence::SelectAll)) {
        QSet<QString> names;
        for (const auto &mesh : std::as_const(s.meshes))
            if (mesh.visible)
                names.insert(mesh.name);
        v->selectPieces(names);
        return true;
    }
    if (event->type() == QEvent::MouseButtonPress && canDeletePiece() &&
        (watched == v || watched == tree->viewport())) {
        auto *mouse = static_cast<QMouseEvent *>(event);
        if (watched == v && mouse->button() == Qt::LeftButton && mouse->buttons() == Qt::LeftButton &&
            (!mouse->modifiers() || mouse->modifiers() == Qt::ShiftModifier)) {
            v->requestActivate();
            boxStart = mouse->position().toPoint();
            return true;
        }
        if (mouse->button() == Qt::RightButton && mouse->buttons() == Qt::RightButton) {
            if (watched == v) {
                v->requestActivate();
                const auto hit = surface(v->display(), v->at(mouse->position()), mouse->position()).object;
                if (hit < 0 || !v->selectedPieces.contains(s.meshes.at(hit).name)) {
                    v->selectedPieces.clear();
                    v->pick(mouse->position(), false);
                }
            } else {
                auto *item = tree->itemAt(mouse->position().toPoint());
                if (!item || !item->parent())
                    return true;
                tree->setCurrentItem(item);
                if (s.selection.object != item->data(0, Qt::UserRole).toInt())
                    return true;
            }
            pieceMenu(mouse->globalPosition().toPoint());
            return true;
        }
    }
    if (watched == v && event->type() == QEvent::KeyPress) {
        auto *key = static_cast<QKeyEvent *>(event);
        if (!key->modifiers() && v->tool.isEmpty() &&
            (key->key() == Qt::Key_V || (v->atelierMode && key->key() == Qt::Key_Escape))) {
            if (!key->isAutoRepeat())
                openSpace(v->atelierMode ? "characters" : "outfit");
            return true;
        }
        if (objects && !key->modifiers() && v->tool.isEmpty() && !v->stroke && !v->drawing) {
            if (key->key() == Qt::Key_Z) {
                if (!key->isAutoRepeat()) {
                    const QRect area(v->mapToGlobal(QPoint()), v->size());
                    const auto pos = QCursor::pos();
                    shading->popup(area.contains(pos) ? pos : area.center(), animating);
                }
                return true;
            }
            if (canDeletePiece() &&
                (key->key() == Qt::Key_Delete || key->key() == Qt::Key_X)) {
                if (key->isAutoRepeat() || s.selection.object < 0 || !s.active().visible)
                    return true;
                if (key->key() == Qt::Key_Delete ||
                    QMessageBox::question(this, "Eliminar pieza", QString("¿Eliminar %1?").arg(pieceLabel()),
                                          QMessageBox::Yes | QMessageBox::Cancel,
                                          QMessageBox::Cancel) == QMessageBox::Yes)
                    deletePieces();
                return true;
            }
        }
        if (objects && !key->modifiers() && v->tool.isEmpty()) {
            static const QMap<int, QString> spacesByKey{{Qt::Key_M, "animation"}, {Qt::Key_A, "body"},
                                                        {Qt::Key_I, "face"},
                                                        {Qt::Key_H, "hair"}};
            if (spacesByKey.contains(key->key())) {
                if (!key->isAutoRepeat())
                    openSpace(spacesByKey.value(key->key()));
                return true;
            }
        }
        if (key->key() == Qt::Key_Tab && !key->modifiers()) {
            if (!key->isAutoRepeat())
                openRadial();
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}
} // namespace deylam
