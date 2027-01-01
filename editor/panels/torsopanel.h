#pragma once
#include "viewport/view.h"
#include <QTimer>
#include <QWidget>
class QLabel;
class QCheckBox;
class QComboBox;
class QPushButton;
class QSlider;
class QSpinBox;

namespace deylam {
class ReferencePlate;
class TorsoPanel : public QWidget {
    View &view;
    View::LimbStudy &study;
    std::function<bool(J)> dispatch;
    const bool headMode;
    const QStringList &zones;
    QComboBox *pose = nullptr, *level, *zone, *jawLayers = nullptr;
    QSpinBox *definition;
    QCheckBox *heat, *curvature, *overlay;
    QLabel *source, *review, *legend, *summary;
    QPushButton *original, *compareButton, *reset, *jawButton = nullptr, *openJaw = nullptr;
    QList<QPushButton *> jawViews, openTorso;
    JawPlates jawAlignment;
    QString jawPath;
    void loadJaw(QString path);
    bool showingJaw() const { return headMode && view.jawReference; }
    QList<QPushButton *> angles;
    QList<QSlider *> sliders;
    ReferencePlate *plate;
    std::array<Reference, 4> defaults;
    QTimer delay;
    Comparison comparison;
    std::array<QString, 2> paths;
    void loadSheet(QString, bool profiles);
    void schedule();
    enum class Guide { Automatic, Separate, Planes, Structure };
    void volumeInspector(Guide guide = Guide::Automatic);
    void displayPlate();

  public:
    QWidget *reference;
    TorsoPanel(View &, std::function<bool(J)>, bool head = false);
    void project(QString);
    void sync();
    Comparison compare(bool show);
    void report(const J &);
};
} // namespace deylam
