#pragma once
#include "scene.h"
#include <QDialog>
#include <functional>
class QAbstractButton;
class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QNetworkAccessManager;
class QNetworkReply;
class QPlainTextEdit;
class QPushButton;
class QSlider;
class QStackedWidget;
class QVBoxLayout;
namespace deylam {
class ApiKeyField;
class MarkPlate;
class ReferenceBoard;
class Section;
struct ImageRequest;
// Table to draw a character: one origin, its eight views and their way to the model.
// Everything stays in its folder, so the work goes on another day.
class ReferenceStudio final : public QDialog {
  public:
    using Capture = std::function<QImage(const QString &row, const QString &view)>;
    struct Drawing {
        QString row, view;
        QImage image;
    };
    ReferenceStudio(QWidget *, const Scene &, QString folder, Capture, QNetworkAccessManager &);
    QList<Drawing> drawings() const; // The ones chosen for the model
    void openOrigin(const QString &path);
    void openDrawing(int cell, const QString &path);
    void showStep(int);
    void guide(const QString &journey); // Says the step of the way it belongs to, and lets it be skipped

  private:
    struct Version {
        QString file;
        QString front; // Front that it was drawn from
    };
    struct Slot {
        QList<Version> versions;
        int current = -1;
    };
    struct Job {
        int cell = -1; // -1 draws the origin
        bool fix = false;
    };
    const Scene &scene;
    QString folder, originFile;
    QNetworkAccessManager &network;
    QNetworkReply *pending = nullptr;
    QList<Slot> slots_;
    QList<Job> queue;
    int planned = 0, step = 0;
    bool waiting = false, closeUp = false, skipped = false;
    QImage origin;
    QList<QAbstractButton *> steps;
    QStackedWidget *stage, *side;
    MarkPlate *source, *plate;
    ReferenceBoard *board;
    QPlainTextEdit *idea, *keep, *fixes;
    QLabel *swatches, *title, *message, *summary, *way;
    QListWidget *versions;
    QSlider *mix;
    Section *settings;
    ApiKeyField *key;
    QComboBox *quality;
    QPushButton *drawOrigin, *advance, *redo, *fix, *look, *cancel, *skip;
    QList<QCheckBox *> uses;
    void buildSteps(QVBoxLayout *);
    QWidget *originPage();
    QWidget *viewsPage();
    QWidget *modelPage();
    void select(int cell);
    void showCell(int cell);
    void refresh();
    QString frontOf(int cell) const;
    QList<int> missing(bool fronts) const;
    void addVersion(int cell, const QString &file, bool fixed = false);
    void start(QList<Job>);
    void next(const QString &token);
    ImageRequest request(const Job &) const;
    void setBusy(bool);
    void remember() const;
    void recall();
    void reject() override;
};
// Image that a saved table started from.
QImage tableOrigin(const QString &folder);
// Description put together from lists. The same seed gives the same idea.
QString characterIdea(quint32 seed);
} // namespace deylam
