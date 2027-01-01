#include "animation/qualitydialog.h"
#include "rig/quality.h"
#include "ui/strainlabels.h"
#include <QtConcurrentRun>
#include <QFutureWatcher>
#include <QtWidgets>

namespace deylam {
namespace {
const J preset{{"command", "motion.preset"}, {"name", "run"}};
const QMap<QString, QString> supportsText{
    {"both", "Ambos"}, {"left", "Izq."}, {"right", "Der."}, {"flight", "Vuelo"}, {"off", "—"}};
QString zoneName(QString id) {
    for (size_t i = 0; i < strainRegions.size(); ++i)
        if (id == strainRegions[i])
            return strainLabels[i];
    return "—";
}
QString number(QJsonValue value, int decimals = 2) {
    return value.isDouble() ? QLocale().toString(value.toDouble(), 'f', decimals) : QString("—");
}
struct Column {
    const char *field, *title, *hint;
    int decimals = 2;
};
constexpr std::array columns{
    Column{"frame", "Cuadro", "Doble clic para ir al cuadro.", 0},
    Column{"support", "Apoyo", "Pie apoyado al inicio del intervalo."},
    Column{"slipMm", "Desliz. mm", "Desplazamiento cuadrático medio de los puntos apoyados, en mm."},
    Column{"excursionMm", "Pico mm", "Máxima distancia de un punto de apoyo durante el intervalo."},
    Column{"penetrationMm", "Suelo mm", "Penetración vertical máxima de la planta.", 3},
    Column{"accelerationMps2", "Pelvis m/s²", "Aceleración de la pelvis, incluido el avance."},
    Column{"turnDegS", "Giro °/s", "Velocidad angular local máxima.", 1},
    Column{"boneErrorMm", "Hueso mm", "Mayor cambio de longitud respecto al reposo.", 4},
    Column{"region", "Zona", "Región con la mayor proporción de triángulos afectados."},
    Column{"strainPct", "Área %", "Triángulos de esa región con más de un 30 % de cambio de área."},
    Column{"collapsed", "Colapsos", "Máximo de triángulos con menos del 30 % del área original.", 0},
    Column{"kneeDriftPct", "Rodilla %",
           "Desviación transversal RMS de la piel respecto al muslo o la espinilla, en % de la longitud "
           "del hueso."},
    Column{"elbowDriftPct", "Codo %",
           "Desviación transversal RMS de la piel respecto al brazo o antebrazo, en % de la longitud "
           "del hueso."}};
class Reading : public QTableWidgetItem {
  public:
    using QTableWidgetItem::QTableWidgetItem;
    bool operator<(const QTableWidgetItem &other) const override {
        if (data(Qt::UserRole).isValid() || other.data(Qt::UserRole).isValid())
            return data(Qt::UserRole).toDouble() < other.data(Qt::UserRole).toDouble();
        return QTableWidgetItem::operator<(other);
    }
};

class Review : public QDialog {
    const Scene original;
    J base, proposal;
    QFutureWatcher<J> worker;
    QTableWidget *table = new QTableWidget;
    QLabel *summary = new QLabel, *detail = new QLabel;
    QCheckBox *full = new QCheckBox("Todas las caras de las seis zonas");
    QCheckBox *preview = new QCheckBox("Probar ajuste de carrera");
    QCheckBox *alerts = new QCheckBox("Solo avisos");
    QProgressBar *progress = new QProgressBar;
    QPushButton *save = new QPushButton("Guardar JSON…");
    QPushButton *apply = new QPushButton("Aplicar ajuste");
    QPushButton *jump = new QPushButton("Ir al cuadro");
    int selectedFrame = -1;

    const J &report() const { return preview->isChecked() ? proposal : base; }
    int frame() const {
        int row = table->currentRow();
        if (row < 0 || table->isRowHidden(row))
            return -1;
        auto *item = table->item(row, 0);
        return item ? item->data(Qt::UserRole).toInt() : -1;
    }
    void describe() {
        int f = frame();
        jump->setEnabled(f >= 0 && !preview->isChecked());
        if (f < 0) {
            detail->setText(table->rowCount() ? "No hay cuadros que mostrar con este filtro." : "");
            return;
        }
        selectedFrame = f;
        const auto row = report()["frames"].toArray().at(f).toObject();
        const auto zones = row["regions"].toObject();
        QStringList percents;
        for (size_t i = 0; i < strainRegions.size(); ++i)
            percents << QString("%1 %2 %").arg(strainLabels[i],
                                               number(zones[strainRegions[i]].toObject()["percent"], 1));
        detail->setText(
            QString(
                "Cuadro %1   ·   Giro máximo en %2   ·   Deslizamiento izq. %3 mm   /   der. %4 mm\n%5")
                .arg(f)
                .arg(row.value("turnBone").toString("—"), number(row.value("leftSlipMm")),
                     number(row.value("rightSlipMm")), percents.join("   ·   ")));
    }
    void filter() {
        const auto frames = report()["frames"].toArray();
        int first = -1;
        for (int i = 0; i < table->rowCount(); ++i) {
            int f = table->item(i, 0)->data(Qt::UserRole).toInt();
            const bool hide =
                alerts->isChecked() && frames.at(f).toObject()["alerts"].toArray().isEmpty();
            table->setRowHidden(i, hide);
            if (!hide && first < 0)
                first = i;
        }
        if (frame() < 0 && first >= 0)
            table->setCurrentCell(first, 0);
        describe();
    }
    void populate() {
        const auto &r = report();
        const auto frames = r["frames"].toArray();
        const bool trying = preview->isChecked();
        auto metric = [&](QString key, int digits) {
            QString value = number(r[key], digits);
            return trying ? number(base[key], digits) + " → " + value : value;
        };
        summary->setText(
            QString("%1 cuadros   ·   %2 poses a %3 Hz   ·   %4   ·   %5\n"
                    "Cuadros con avisos  %6      Deslizamiento RMS  %7 mm      %8")
                .arg(frames.size())
                .arg(r["sampleCount"].toInt())
                .arg(r["sampleHz"].toInt())
                .arg(r["loop"].toBool() ? "Ciclo" : "Toma abierta",
                     r["full"].toBool() ? "Seis zonas completas" : "Muestra de hasta 8192 caras",
                     metric("alertFrames", 0), metric("rmsSlipMm", 2),
                     !r["ground"].toBool()   ? QString("Suelo desactivado")
                     : r["travel"] == "none" ? QString("Sin avance adicional")
                                             : (r["travel"] == "estimated" ? QString("Avance estimado  ")
                                                                           : QString("Avance  ")) +
                                                   number(r["distanceM"]) + " m"));
        {
            QSignalBlocker block(table);
            table->setSortingEnabled(false);
            table->setRowCount(frames.size());
            const auto limits = r["thresholds"].toObject();
            for (int i = 0; i < frames.size(); ++i) {
                auto row = frames.at(i).toObject();
                const auto flags = row["alerts"].toArray();
                for (int j = 0; j < int(columns.size()); ++j) {
                    const auto &col = columns[j];
                    const QString key = col.field;
                    auto v = row.value(key);
                    QString text = key == "support"  ? supportsText.value(v.toString())
                                   : key == "region" ? zoneName(v.toString())
                                                     : number(v, col.decimals);
                    auto *item = new Reading(text);
                    item->setTextAlignment(Qt::AlignCenter);
                    if (!v.isString())
                        item->setData(Qt::UserRole, v.toDouble(-1));
                    QString hint = col.hint;
                    if (limits.contains(key))
                        hint += QString("\nAviso por encima de %1.").arg(limits[key].toDouble());
                    if (v.isDouble() && row["fractions"].toObject().contains(key))
                        hint += "\nPosición " + number(i + row["fractions"].toObject()[key].toDouble());
                    if (key == "turnDegS" || key == "boneErrorMm")
                        hint +=
                            "  " + row.value(key == "turnDegS" ? "turnBone" : "lengthBone").toString();
                    if (key == "kneeDriftPct" || key == "elbowDriftPct")
                        hint += "  " + row.value(key + "Bone").toString();
                    item->setToolTip(hint);
                    if (flags.contains(key) || (j == 0 && !flags.empty()))
                        item->setBackground(QColor("#733e38"));
                    table->setItem(i, j, item);
                }
            }
            table->setCurrentCell(selectedFrame < 0 ? original.motion.frame : selectedFrame, 0);
            table->setSortingEnabled(true);
        }
        filter();
        table->scrollToItem(table->currentItem(), QAbstractItemView::PositionAtCenter);
        apply->setVisible(trying);
        apply->setEnabled(trying);
        alerts->setEnabled(true);
        save->setEnabled(true);
        detail->setVisible(true);
    }
    void compute() {
        if (!report().isEmpty()) {
            populate();
            return;
        }
        const bool all = full->isChecked(), trial = preview->isChecked();
        for (auto *button : {alerts, full, preview})
            button->setEnabled(false);
        for (auto *button : {apply, save, jump})
            button->setEnabled(false);
        table->setRowCount(0);
        progress->setRange(0, duration(original.motion));
        progress->setValue(0);
        progress->show();
        summary->setText(trial ? "Midiendo la propuesta sin cambiar el clip…"
                               : "Revisando la animación…");
        detail->hide();
        // The worker owns its snapshot. Closing the dialog cannot leave the
        // editor or the undo stack referenced by a background calculation.
        worker.setFuture(QtConcurrent::run([copy = original, all, trial](QPromise<J> &promise) mutable {
            try {
                if (trial)
                    execute(copy, preset);
                promise.setProgressRange(0, duration(copy.motion));
                auto result = motionQuality(copy, all, [&](int f, int) {
                    promise.setProgressValue(f);
                    return !promise.isCanceled();
                });
                if (!promise.isCanceled())
                    promise.addResult(result);
            } catch (const std::exception &e) {
                promise.addResult(J{{"error", QString::fromUtf8(e.what())}});
            }
        }));
    }
    void saveJson() {
        auto name = QFileDialog::getSaveFileName(
            this, "Informe de animación",
            preview->isChecked() ? "Carrera-propuesta.json" : "Animación.json", "JSON (*.json)");
        if (name.isEmpty())
            return;
        QSaveFile file(name);
        const auto bytes = QJsonDocument(report()).toJson();
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
            QMessageBox::warning(this, "Informe de animación", file.errorString());
    }

  public:
    J action;
    Review(QWidget *parent, const Scene &s) : QDialog(parent), original(s) {
        setObjectName("motionReview");
        setWindowTitle("Revisar animación");
        resize(1260, 640);
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(16, 14, 16, 14);
        layout->setSpacing(10);
        summary->setTextFormat(Qt::PlainText);
        summary->setWordWrap(true);
        summary->setObjectName("reviewSummary");
        layout->addWidget(summary);
        auto *bar = new QHBoxLayout;
        layout->addLayout(bar);
        preview->setVisible(s.motion.clip == "run");
        preview->setObjectName("reviewPreset");
        preview->setToolTip(
            "Compara el clip con pies fijos, mezcla dual, cinco correctores, inercia, "
            "mirada, movimiento secundario y estilo sutil. Conserva las claves y la opción de avance.");
        full->setObjectName("reviewFull");
        alerts->setObjectName("reviewAlerts");
        for (auto *box : {full, preview, alerts})
            bar->addWidget(box);
        bar->addStretch();
        layout->addWidget(progress);
        table->setObjectName("reviewTable");
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->verticalHeader()->hide();
        table->setShowGrid(false);
        table->setAlternatingRowColors(true);
        table->setColumnCount(columns.size());
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
        table->horizontalHeader()->setMinimumSectionSize(56);
        table->horizontalHeader()->setStretchLastSection(true);
        table->horizontalHeader()->setSortIndicator(0, Qt::AscendingOrder);
        const QFontMetrics metrics(table->horizontalHeader()->font());
        for (size_t i = 0; i < columns.size(); ++i) {
            auto *header = new QTableWidgetItem(columns[i].title);
            header->setToolTip(columns[i].hint);
            table->setHorizontalHeaderItem(i, header);
            table->setColumnWidth(i, std::max(76, metrics.horizontalAdvance(header->text()) + 30));
        }
        layout->addWidget(table, 1);
        detail->setWordWrap(true);
        layout->addWidget(detail);
        auto *buttons = new QHBoxLayout;
        layout->addLayout(buttons);
        buttons->addWidget(save);
        buttons->addStretch();
        apply->setObjectName("applyRunPreset");
        apply->hide();
        jump->setObjectName("reviewSeek");
        auto *close = new QPushButton("Cerrar");
        for (auto *button : {apply, jump, close}) {
            button->setAutoDefault(false);
            buttons->addWidget(button);
        }
        save->setAutoDefault(false);
        connect(close, &QPushButton::clicked, this, &QDialog::reject);
        connect(save, &QPushButton::clicked, this, &Review::saveJson);
        connect(full, &QCheckBox::clicked, this, [this] {
            preview->setChecked(false);
            base = proposal = {};
            compute();
        });
        connect(preview, &QCheckBox::clicked, this, &Review::compute);
        connect(alerts, &QCheckBox::clicked, this, &Review::filter);
        connect(apply, &QPushButton::clicked, this, [this] {
            action = preset;
            accept();
        });
        connect(table, &QTableWidget::currentCellChanged, this, &Review::describe);
        // A hidden row belongs to a visual index. Re-evaluate the filter by
        // frame number after the user sorts another column.
        connect(table->model(), &QAbstractItemModel::layoutChanged, this, [this] {
            if (!table->signalsBlocked() && alerts->isEnabled() && alerts->isChecked())
                filter();
        });
        connect(table, &QTableWidget::cellDoubleClicked, jump, &QPushButton::click);
        connect(jump, &QPushButton::clicked, this, [this] {
            if (frame() >= 0) {
                action = {{"command", "motion.seek"}, {"frame", frame()}};
                accept();
            }
        });
        connect(&worker, &QFutureWatcher<J>::progressValueChanged, progress, &QProgressBar::setValue);
        connect(&worker, &QFutureWatcher<J>::finished, this, [this] {
            if (worker.isCanceled())
                return;
            progress->hide();
            full->setEnabled(true);
            preview->setEnabled(true);
            auto value = worker.result();
            if (value.contains("error")) {
                summary->setText(value.value("error").toString());
                preview->setEnabled(!base.isEmpty());
                return;
            }
            (preview->isChecked() ? proposal : base) = value;
            populate();
        });
        compute();
    }
    ~Review() override { worker.cancel(); }
};
} // namespace
J reviewMotion(QWidget *parent, const Scene &s) {
    Review dialog(parent, s);
    return dialog.exec() == QDialog::Accepted ? dialog.action : J{};
}
} // namespace deylam
