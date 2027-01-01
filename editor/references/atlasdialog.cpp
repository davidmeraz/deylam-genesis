#include "references/atlasdialog.h"
#include "references/atlas.h"
#include "animation/motion.h"
#include "references/intelligence.h"
#include <QtWidgets>
#include <QtConcurrentRun>
#include "ui/strainlabels.h"
namespace deylam {
J runAtlasJob(QWidget *parent, Scene &s, J j) {
    const bool review = j["command"] == "atlas.validate";
    QProgressDialog progress(review ? "Validando movimiento…" : "Procesando anatomía…", "Cancelar", 0, 0,
                             parent);
    progress.setWindowModality(Qt::WindowModal);
    if (!review)
        progress.setCancelButton(nullptr);
    progress.setMinimumDuration(200);
    struct Reply {
        Scene snapshot;
        J result;
        QString error;
    };
    QFutureWatcher<Reply> worker;
    QEventLoop loop;
    QObject::connect(&worker, &QFutureWatcher<Reply>::finished, &loop, &QEventLoop::quit);
    QObject::connect(&progress, &QProgressDialog::canceled, &worker, &QFutureWatcher<Reply>::cancel);
    QObject::connect(&worker, &QFutureWatcher<Reply>::progressRangeChanged, &progress,
                     &QProgressDialog::setRange);
    QObject::connect(&worker, &QFutureWatcher<Reply>::progressValueChanged, &progress,
                     &QProgressDialog::setValue);
    worker.setFuture(QtConcurrent::run([copy = s, j, review](QPromise<Reply> &promise) mutable {
        try {
            J result = review ? validateAtlas(copy, j["suite"].toBool(),
                                              [&](int frame, int count) {
                                                  if (!frame)
                                                      promise.setProgressRange(0, count);
                                                  promise.setProgressValue(frame);
                                                  return !promise.isCanceled();
                                              })
                              : execute(copy, j);
            promise.addResult(Reply{std::move(copy), result, {}});
        } catch (const std::exception &e) {
            promise.addResult(Reply{{}, {}, QString::fromUtf8(e.what())});
        }
    }));
    if (!worker.isFinished())
        loop.exec();
    if (worker.isCanceled())
        throw std::runtime_error("Operación cancelada");
    auto reply = worker.result();
    require(reply.error.isEmpty(), reply.error);
    if (!review)
        s = std::move(reply.snapshot);
    return reply.result;
}
namespace {
QPixmap contourChart(int size, const A &profiles) {
    QPixmap chart(size, size);
    chart.fill(QColor("#141929"));
    QPainter p(&chart);
    p.setRenderHint(QPainter::Antialiasing);
    const QStringList titles{"Ancho", "Profundidad"};
    const QStringList legend{"Base", "Referencia", "Propuesta"};
    const QColor colors[]{QColor("#a9b4d4"), QColor("#ff9582"), QColor("#50e1ce")};
    for (int d = 0; d < 2; ++d) {
        const auto rows = profiles[d].toArray();
        double peak = 1;
        for (auto row : rows)
            for (auto width : row.toArray())
                peak = std::max(peak, width.toDouble());
        double cx = size * (.25 + .5 * d);
        p.setPen(Qt::white);
        p.drawText(QRectF(cx - size / 4, 6, size / 2, 24), Qt::AlignCenter, titles[d]);
        for (int col = 0; col < 3; ++col) {
            p.setPen(QPen(colors[col], col == 2 ? 2.2 : 1.5, col == 0 ? Qt::DashLine : Qt::SolidLine));
            for (int sign : {-1, 1}) {
                QPolygonF line;
                for (int i = 0; i < rows.size(); ++i)
                    line << QPointF(cx + sign * size * .21 * rows[i].toArray()[col].toDouble() / peak,
                                     40 + (size - 90.) * i / (rows.size() - 1));
                p.drawPolyline(line);
            }
        }
    }
    for (int i = 0; i < 3; ++i) {
        p.setPen(colors[i]);
        p.drawText(QRect(i * size / 3, size - 36, size / 3, 26), Qt::AlignCenter, legend[i]);
    }
    return chart;
}
void showReview(QWidget *parent, const J &review) {
    QDialog d(parent);
    d.setWindowTitle("Validación en movimiento");
    auto layout = new QVBoxLayout(&d);
    layout->addWidget(new QLabel(QString("%1 cuadros · %2 con alertas · Porcentaje de triángulos con "
                                         "variación de área superior al 30 %")
                                     .arg(review["frameCount"].toInt())
                                     .arg(review["alertFrames"].toInt())));
    auto tabs = new QTabWidget;
    layout->addWidget(tabs);
    for (auto item : review["clips"].toArray()) {
        auto clip = item.toObject();
        auto table = new QTableWidget;
        QStringList columns{"Cuadro", "Alertas", "Colapsos"};
        for (auto label : strainLabels)
            columns << label;
        table->setColumnCount(columns.size());
        table->setHorizontalHeaderLabels(columns);
        table->verticalHeader()->hide();
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setRowCount(clip["frameCount"].toInt());
        for (auto entry : clip["frames"].toArray()) {
            auto row = entry.toObject();
            int f = row["frame"].toInt();
            auto number = [&](int col, QJsonValue value) {
                auto cell = new QTableWidgetItem;
                if (value.isDouble())
                    cell->setData(Qt::DisplayRole, qRound(value.toDouble() * 10) * .1);
                else
                    cell->setText("—");
                table->setItem(f, col, cell);
            };
            number(0, f);
            auto alerts = row["alerts"].toArray();
            number(1, alerts.size());
            QStringList names;
            for (auto flag : alerts)
                names << flag.toString();
            table->item(f, 1)->setToolTip(names.join(", "));
            number(2, row["collapsed"]);
            auto zones = row["regions"].toObject();
            for (int k = 0; k < int(strainRegions.size()); k++) {
                auto pct = zones[strainRegions[k]].toObject()["percent"];
                number(k + 3, pct);
                if (pct.toDouble() > clip["thresholds"].toObject()["strainPct"].toDouble())
                    table->item(f, k + 3)->setForeground(QColor("#f38c74"));
            }
        }
        table->setSortingEnabled(true);
        table->sortItems(0, Qt::AscendingOrder);
        table->resizeColumnsToContents();
        tabs->addTab(table, clip["source"] == "active" ? "Clip activo"
                            : clip["clip"] == "walk"   ? "Marcha de prueba"
                                                       : "Carrera de prueba");
    }
    auto save = new QPushButton("Guardar informe completo…");
    layout->addWidget(save);
    QObject::connect(save, &QPushButton::clicked, &d, [&] {
        auto path = QFileDialog::getSaveFileName(&d, "Informe", "validacion.json", "JSON (*.json)");
        if (path.isEmpty())
            return;
        QSaveFile file(path);
        auto bytes = QJsonDocument(review).toJson();
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
            QMessageBox::warning(&d, "Informe", file.errorString());
    });
    d.resize(990, 580);
    d.exec();
}
} // namespace
void openAtlas(QWidget *parent, const Scene &s, QString project, std::function<J(J)> run) {
    QDialog d(parent);
    d.setWindowTitle("Anatomía · 31 zonas");
    auto layout = new QHBoxLayout(&d);
    auto panel = new QVBoxLayout;
    auto actions = new QWidget;
    actions->setLayout(panel);
    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setWidget(actions);
    scroll->setMinimumWidth(390);
    layout->addWidget(scroll);
    auto root =
        new QLineEdit(QDir(project.isEmpty() ? QDir::currentPath() : QFileInfo(project).absolutePath())
                          .filePath("referencia"));
    panel->addWidget(root);
    auto apply = new QPushButton("Aplicar a la base");
    auto button = [&](QString title, auto action) {
        auto b = new QPushButton(title);
        b->setAutoDefault(false);
        panel->addWidget(b);
        QObject::connect(b, &QPushButton::clicked, &d, [&, action] {
            try {
                apply->setEnabled(false);
                action();
            } catch (const std::exception &e) {
                QMessageBox::warning(&d, "Anatomía", e.what());
            }
        });
    };
    button("Elegir carpeta…", [&] {
        auto path = QFileDialog::getExistingDirectory(&d, "Carpeta de las 31 zonas", root->text());
        if (!path.isEmpty())
            root->setText(path);
    });
    auto zone = new QComboBox;
    for (int i = 0; i < atlasLabels.size(); ++i)
        zone->addItem(QString::number(i + 1) + " · " + atlasLabels[i]);
    auto view = new QComboBox;
    view->addItems({"Lámina guardada", "Lámina original", "Recorte frontal", "Escala"});
    for (int n = 1; n <= 8; n++)
        view->addItem(QString("Vista %1").arg(n));
    panel->addWidget(zone);
    panel->addWidget(view);
    auto preview = new QLabel;
    int size = std::clamp(parent->screen()->availableGeometry().height() - 260, 360, 580);
    preview->setFixedSize(size, size);
    preview->setAlignment(Qt::AlignCenter);
    auto right = new QVBoxLayout;
    layout->addLayout(right);
    right->addWidget(preview);
    auto report = new QPlainTextEdit;
    report->setReadOnly(true);
    report->setMaximumHeight(115);
    right->addWidget(report);
    auto refresh = [&] {
        int i = zone->currentIndex(), v = view->currentIndex();
        QImage img;
        if (!v)
            img = s.refs.value(atlasKey(i + 1)).image;
        else {
            const QString file = v == 1   ? atlasFolders[i] + "/Lamina.png"
                                 : v == 2 ? atlasFolders[i] + "/Base-frontal.png"
                                 : v == 3 ? atlasFolders[i] + "/Escala.png"
                                          : atlasViewFile(root->text(), i + 1, v - 3);
            try {
                img = readPlate(QDir(root->text()).filePath(file));
            } catch (const std::exception &) {
                preview->setText(QFileInfo(file).fileName() + " no disponible en esta zona");
                return;
            }
        }
        if (img.isNull())
            preview->setText("Importa las láminas o elige una vista de la carpeta.");
        else
            preview->setPixmap(QPixmap::fromImage(
                img.scaled(preview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    };
    for (auto c : {zone, view})
        QObject::connect(c, &QComboBox::currentIndexChanged, &d, refresh);
    QObject::connect(root, &QLineEdit::textChanged, &d, refresh);
    button("Importar 31 láminas y 4 vistas del cuerpo", [&] {
        const int guides =
            run({{"command", "atlas.import"}, {"path", root->text()}})["guides"].toInt();
        QString text = "31 láminas importadas. Calibra la estatura para empezar.";
        if (guides)
            text += QString("\n%1 zonas se armaron con vistas sueltas y solo sirven de guía visual.")
                        .arg(guides);
        report->setPlainText(text);
        view->setCurrentIndex(0);
        refresh();
    });

    auto profile = new QComboBox;
    profile->addItems({"Masculino", "Femenino"});
    profile->setCurrentIndex(s.atlas["profile"] == "female");
    panel->addWidget(profile);
    auto height = new QSpinBox;
    height->setRange(130, 220);
    height->setSuffix(" cm");
    height->setValue(s.atlas["height"].toInt(174));
    auto opacity = new QSpinBox;
    opacity->setRange(0, 100);
    opacity->setValue(qRound(100 * s.refs.value("body_front").opacity));
    opacity->setSuffix(" % de opacidad");
    auto row = new QHBoxLayout;
    row->addWidget(height);
    row->addWidget(opacity);
    panel->addLayout(row);

    auto measurements = [&](J result) {
        QString text = QString("Envergadura %1 cm\nDesde la coronilla · Frente / Perfil / Espalda (cm)")
                           .arg(result["spanCm"].toDouble(), 0, 'f', 1);
        for (auto item : result["sectionsCm"].toArray()) {
            auto r = item.toObject();
            text += QString("\n%1 %    %2 / %3 / %4")
                        .arg(qRound(r["level"].toDouble() * 100))
                        .arg(r["front"].toDouble())
                        .arg(r["depth"].toDouble())
                        .arg(r["back"].toDouble());
        }
        for (auto w : result["warnings"].toArray())
            text += "\n" + w.toString();
        report->setPlainText(text);
    };
    if (s.atlas.contains("sectionsCm"))
        measurements(s.atlas);
    button("Calibrar y medir en centímetros", [&] {
        measurements(run({{"command", "atlas.calibrate"},
                          {"height", height->value()},
                          {"profile", profile->currentIndex() ? "female" : "male"},
                          {"opacity", opacity->value() * .01}}));
    });

    auto markers = new QHBoxLayout;
    auto point = new QComboBox;
    point->addItems(
        {"Mentón", "Hombros", "Pecho", "Cintura", "Cadera", "Entrepierna", "Rodillas", "Tobillos"});
    auto level = new QDoubleSpinBox;
    level->setRange(0, 98);
    level->setSuffix(" % desde arriba");
    level->setSingleStep(.1);
    markers->addWidget(point);
    markers->addWidget(level);
    panel->addLayout(markers);
    auto drawLevels = [&] {
        auto levels = s.atlas["levels"].toObject();
        level->setEnabled(!levels.isEmpty());
        if (levels.isEmpty())
            return;
        auto key = atlasLevels[point->currentIndex()];
        level->setValue(levels[key].toDouble() * 100);
        auto img = s.refs.value("body_front").image.convertToFormat(QImage::Format_RGB32);
        if (img.isNull())
            return;
        auto box = s.atlas["views"].toObject()["front"].toObject()["bounds"].toArray();
        QPainter p(&img);
        for (auto name : atlasLevels) {
            p.setPen(QPen(name == key ? QColor("#fbaf53") : QColor("#47dacc"),
                          std::max(1, img.height() / 500)));
            int y = qRound(box.at(1).toDouble() + levels[name].toDouble() * box.at(3).toDouble());
            p.drawLine(0, y, img.width(), y);
        }
        p.end();
        preview->setPixmap(QPixmap::fromImage(
            img.scaled(preview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    };
    QObject::connect(point, &QComboBox::currentIndexChanged, &d, drawLevels);
    level->setEnabled(s.atlas.contains("levels"));
    if (level->isEnabled())
        level->setValue(s.atlas["levels"].toObject()["chin"].toDouble() * 100);
    button("Estimar puntos o aplicar altura seleccionada", [&] {
        J edits;
        if (s.atlas.contains("levels"))
            edits[atlasLevels[point->currentIndex()]] = level->value() * .01;
        auto r = run({{"command", "atlas.landmarks"}, {"levels", edits}});
        drawLevels();
        auto params = r["proportions"].toObject();
        report->setPlainText(
            QString("%1 cabezas · Piernas %2 %\nAjusta cada línea como porcentaje de la estatura.")
                .arg(params["heads"].toDouble(), 0, 'f', 2)
                .arg(params["legs"].toDouble(), 0, 'f', 1));
    });

    auto drawRig = [&] {
        auto joints = s.atlas["joints"].toObject();
        auto img = s.refs.value("body_front").image.convertToFormat(QImage::Format_RGB32);
        auto box = s.atlas["views"].toObject()["front"].toObject()["bounds"].toArray();
        double h = s.atlas["height"].toDouble() * .01;
        require(h >= 1.29 && !img.isNull(), "Vuelve a calibrar las vistas");
        double px = box.at(3).toDouble() / h;
        auto projectPoint = [&](int i) {
            auto v = vec(joints[boneNames[i]]);
            return QPointF(box.at(0).toDouble() + box.at(2).toDouble() * .5 + px * v.x(),
                           box.at(1).toDouble() + px * (h - v.y()));
        };
        QPainter painter(&img);
        painter.setRenderHint(QPainter::Antialiasing);
        for (int i = 1; i <= FootR; i++) {
            auto a = projectPoint(parentJoint[i]), b = projectPoint(i);
            auto capsule = s.atlas["volumes"].toObject()[boneNames[i]].toObject();
            if (!capsule.isEmpty()) {
                auto width = std::clamp(capsule["width"].toDouble(), 0., .5);
                painter.setPen(QPen(QColor(62, 195, 220, 65), width * px, Qt::SolidLine, Qt::RoundCap));
                painter.drawLine(a, b);
            }
            painter.setPen(QPen(QColor("#21384a"), px * .005));
            painter.drawLine(a, b);
            painter.setPen(QPen(QColor("#54ead7"), px * .0025));
            painter.drawLine(a, b);
            painter.setBrush(QColor("#f9af50"));
            painter.drawEllipse(b, .005 * px, .005 * px);
        }
        painter.end();
        preview->setPixmap(QPixmap::fromImage(
            img.scaled(preview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    };
    button("Proyectar esqueleto maestro", [&] {
        run({{"command", "atlas.skeleton"}});
        drawRig();
        report->setPlainText(
            "19 puntos en pose T. Comprueba hombros, codos, caderas y rodillas antes de generar.");
    });

    auto muscle = new QSpinBox;
    muscle->setRange(85, 115);
    muscle->setValue(100);
    muscle->setSuffix(" % de volumen muscular");
    panel->addWidget(muscle);
    button("Medir y dibujar volúmenes", [&] {
        auto sections =
            run({{"command", "atlas.volumes"}, {"muscle", muscle->value()}})["volumes"].toObject();
        drawRig();
        QString text = "Ancho × profundidad estimada (cm)";
        for (auto k : sections.keys()) {
            auto r = sections[k].toObject();
            text += QString("\n%1   %2 × %3")
                        .arg(k)
                        .arg(100 * r["width"].toDouble(), 0, 'f', 1)
                        .arg(100 * r["depth"].toDouble(), 0, 'f', 1);
        }
        report->setPlainText(text);
    });

    auto fit = new QCheckBox("Afinar la silueta en cuatro vistas");
    fit->setChecked(true);
    panel->addWidget(fit);
    button("Crear base en escena vacía", [&] {
        auto r = run({{"command", "atlas.build"}, {"fit", fit->isChecked()}});
        auto views = r["views"].toObject();
        QString text = "Coincidencia de siluetas en T";
        for (auto k : views.keys())
            text += QString("\n%1    %2 %").arg(k).arg(views[k].toObject()["iou"].toDouble());
        report->setPlainText(text);
    });
    auto projection = new QComboBox;
    projection->addItems({"Frente", "Perfil", "Espalda", "Arriba"});
    panel->addWidget(projection);
    button("Comparar con la pose actual", [&] {
        auto views = plateNames;
        views << "top";
        QString k = views[projection->currentIndex()];
        auto result = compareBody(s, true);
        require(result.images.contains(k), "Revisa la vista elegida");
        preview->setPixmap(QPixmap::fromImage(
            result.images[k].scaled(preview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
        report->setPlainText(
            QString("IoU %1 % · Turquesa solo modelo · Coral solo referencia")
                .arg(result.report["views"].toObject()[k].toObject()["iou"].toDouble()));
    });

    auto regional = new QGroupBox("Ajustar contorno por zona");
    regional->setObjectName("atlasFit");
    auto controls = new QVBoxLayout(regional);
    auto region = new QComboBox;
    for (int i = 1; i <= atlasLabels.size(); ++i)
        if (supportsAtlasFit(i))
            region->addItem(zone->itemText(i - 1), i);
    controls->addWidget(region);
    auto amount = new QSpinBox;
    amount->setRange(1, 100);
    amount->setValue(25);
    amount->setPrefix("Intensidad    ");
    amount->setSuffix(" %");
    controls->addWidget(amount);
    auto fitRow = new QHBoxLayout;
    controls->addLayout(fitRow);
    auto simulate = new QPushButton("Simular");
    simulate->setObjectName("simulateRegion");
    apply->setObjectName("applyRegion");
    panel->addWidget(regional);
    auto resetFit = [&] {
        apply->setEnabled(false);
        simulate->setEnabled(region->currentIndex() >= 0);
    };
    auto sync = [&] {
        QSignalBlocker guard(region);
        region->setCurrentIndex(region->findData(zone->currentIndex() + 1));
        resetFit();
    };
    region->setPlaceholderText("Elige una zona compatible");
    QObject::connect(zone, &QComboBox::currentIndexChanged, &d, sync);
    QObject::connect(region, &QComboBox::currentIndexChanged, &d, [&] {
        zone->setCurrentIndex(region->currentData().toInt() - 1);
        view->setCurrentIndex(0);
    });
    QObject::connect(amount, &QSpinBox::valueChanged, &d, resetFit);
    QObject::connect(view, &QComboBox::currentIndexChanged, &d, resetFit);
    sync();
    for (auto b : {simulate, apply}) {
        fitRow->addWidget(b);
        b->setAutoDefault(false);
        QObject::connect(b, &QPushButton::clicked, &d, [&, b] {
            try {
                resetFit();
                const auto result = run({{"command", "atlas.fitRegion"},
                                         {"zone", region->currentData().toInt()},
                                         {"strength", amount->value()},
                                         {"preview", b == simulate}});
                auto views = result["views"].toArray();
                preview->setPixmap(contourChart(size, result["profilesMm"].toArray()));
                bool safe = result["safe"].toBool() && result["improved"].toBool();
                apply->setEnabled(safe && b == simulate);
                QString state = result["applied"].toBool() ? "Aplicado"
                                : !result["safe"].toBool()
                                    ? "Movimiento inestable. Reduce la intensidad."
                                : !safe ? "Sin mejora"
                                        : "Simulación";
                report->setPlainText(QString("%1 · Vistas %2 y %3 de la lámina guardada\n"
                                             "Error medio %4 → %5 mm · Desplazamiento máximo %6 mm\n"
                                             "Clip activo · %7 de %8 cuadros con alertas")
                                         .arg(state)
                                         .arg(views[0].toInt())
                                         .arg(views[1].toInt())
                                         .arg(result["beforeMm"].toDouble(), 0, 'f', 2)
                                         .arg(result["afterMm"].toDouble(), 0, 'f', 2)
                                         .arg(result["maxMoveMm"].toDouble(), 0, 'f', 2)
                                         .arg(result["alertFrames"].toInt())
                                         .arg(result["frames"].toInt()));
            } catch (const std::exception &e) {
                QMessageBox::warning(&d, "Ajustar contorno", e.what());
            }
        });
    }

    auto loopRegion = new QComboBox;
    loopRegion->addItems({"Codos y rodillas pendientes", "Solo codos", "Solo rodillas"});
    panel->addWidget(loopRegion);
    button("Ajustar anillos de flexión", [&] {
        auto key = QStringList{"all", "elbows", "knees"}[loopRegion->currentIndex()];
        auto moved = run({{"command", "atlas.topology"}, {"region", key}})["moved"].toObject();
        report->setPlainText(
            QString("Vértices ajustados · Codos %1 · Rodillas %2\nSe conserva el orden de las caras.")
                .arg(moved["elbows"].toInt())
                .arg(moved["knees"].toInt()));
    });

    button("Evaluar pesos y conservar volumen", [&] {
        auto r = run({{"command", "atlas.weights"}});
        report->setPlainText(QString("%1 de %2 vértices con pesos mixtos\nCuaterniones duales %3 "
                                     "%\nCambio máximo del volumen global %4 %")
                                 .arg(r["blended"].toInt())
                                 .arg(r["vertices"].toInt())
                                 .arg(r["dualQuaternion"].toInt())
                                 .arg(r["maxDeltaPct"].toDouble(), 0, 'f', 2));
    });

    button("Corregir deformación del clip activo", [&] {
        auto result = run({{"command", "atlas.correct"}});
        auto a = result["before"].toObject(), b = result["after"].toObject();
        report->setPlainText(QString("%1 · %2 cuadros\nTriángulos con tensión acumulados %3 → "
                                     "%4\nColapsos acumulados %5 → %6")
                                 .arg(result["applied"].toBool() ? "Ajustado" : "Sin mejora segura")
                                 .arg(result["frames"].toInt())
                                 .arg(a["affected"].toInteger())
                                 .arg(b["affected"].toInteger())
                                 .arg(a["collapsed"].toInteger())
                                 .arg(b["collapsed"].toInteger()));
    });
    auto suite = new QCheckBox("Añadir pruebas de marcha y carrera");
    suite->setChecked(true);
    panel->addWidget(suite);
    button("Validar cuadro por cuadro…",
           [&] { showReview(&d, run({{"command", "atlas.validate"}, {"suite", suite->isChecked()}})); });
    panel->addStretch();
    refresh();
    d.exec();
}
} // namespace deylam
