#include "atlasdialog.h"
#include "atlas.h"
#include "intelligence.h"
#include <QtWidgets>
namespace deylam {
void openAtlas(QWidget *parent, const Scene &s, QString project, std::function<J(J)> run) {
    QDialog d(parent);
    d.setWindowTitle("Anatomía · 31 zonas");
    auto layout = new QHBoxLayout(&d);
    auto panel = new QVBoxLayout;
    layout->addLayout(panel);
    auto root = new QLineEdit(QFileInfo(project).dir().filePath("referencia"));
    panel->addWidget(root);
    auto button = [&](QString title, auto action) {
        auto b = new QPushButton(title);
        b->setAutoDefault(false);
        panel->addWidget(b);
        QObject::connect(b, &QPushButton::clicked, &d, [&, action] {
            try {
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
    preview->setFixedSize(580, 580);
    preview->setAlignment(Qt::AlignCenter);
    layout->addWidget(preview);
    auto refresh = [&] {
        int i = zone->currentIndex(), v = view->currentIndex();
        QImage img;
        if (!v)
            img = s.refs.value(atlasKey(i + 1)).image;
        else {
            QString file = v == 1   ? "Lamina"
                           : v == 2 ? "Base-frontal"
                           : v == 3 ? "Escala"
                                    : QString("Vista-0%1").arg(v - 3);
            try {
                img = readPlate(QDir(root->text()).filePath(atlasFolders[i] + "/" + file + ".png"));
            } catch (const std::exception &) {
                preview->setText(file + ".png no disponible en esta zona");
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
        run({{"command", "atlas.import"}, {"path", root->text()}});
        view->setCurrentIndex(0);
        refresh();
    });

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
    auto report = new QPlainTextEdit;
    report->setReadOnly(true);
    report->setMaximumHeight(150);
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
                          {"opacity", opacity->value() * .01}}));
    });
    panel->addWidget(report);

    panel->addStretch();
    refresh();
    d.exec();
}
} // namespace deylam
