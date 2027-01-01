#pragma once
#include "references/intelligence.h"
#include "viewport/view.h"
#include <QTimer>
#include <QWidget>
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QGridLayout;
class QLabel;
class QPushButton;
class QScrollArea;
class QSlider;
class QSpinBox;
class QToolButton;
namespace deylam {
class ComparisonCanvas;
// The character next to its drawings: one large view with zoom, the error of
// each zone and a strip with every view of the set.
class ComparisonPanel : public QWidget {
    View &view;
    std::function<J(J)> commit;
    QTimer delay;
    QScrollArea *scroll;
    QComboBox *stance;
    QCheckBox *outfit;
    QPushButton *folder;
    QToolButton *difference, *blend;
    QSlider *mix;
    ComparisonCanvas *canvas;
    QLabel *caption, *legend, *notice, *summary;
    QButtonGroup *thumbs, *zones;
    QGridLayout *strip;
    int columns = 0;
    QComboBox *region;
    QCheckBox *overhead;
    QSpinBox *passes, *amount;
    QPushButton *preview, *apply;
    QLabel *outcome;
    // An automatic pose follows the drawings until the user picks one.
    bool body = false, automatic = true;
    Comparison data;
    Closeup detail;
    J previous;
    QString current = "front", framed;
    int zone = -1;

    bool skull() const;
    bool neutral() const;
    J selection() const;
    bool offered(const QString &pose) const;
    void choose(const QString &pose);
    void compare();
    void refine(bool simulate);
    void draw();
    void drawThumbs();
    void drawZones();
    void drawPicture();
    void arrange();
    void showEvent(QShowEvent *) override { schedule(); }
    void resizeEvent(QResizeEvent *) override { arrange(); }

  public:
    explicit ComparisonPanel(View &, std::function<J(J)> = {});
    void schedule();
    J refresh();
    void loadFolder(const QString &path);
    // pose is tpose, rest or frame. An empty one follows the drawings.
    void configure(bool clothes, const QString &pose = {}, bool head = false, bool base = false);
};
} // namespace deylam
