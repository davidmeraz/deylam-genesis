#pragma once
#include <QTimer>
#include <QElapsedTimer>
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
class QProgressBar;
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
// Table to draw a character: a description, an example that is approved, its eight views and their way to the model.
// Everything stays in its folder, so the work goes on another day.
class ReferenceStudio final : public QDialog {
  public:
    struct Drawing {
        QString row, view;
        QImage image;
    };
    ReferenceStudio(QWidget *, const Scene &, QString folder, QNetworkAccessManager &);
    QList<Drawing> drawings() const; // The ones chosen for the model
    void openOrigin(const QString &path);
    void openDrawing(int cell, const QString &path);
    void showStep(int);
    void guide(const QString &journey); // Says the step of the way it belongs to. The drawings go on to the assembly

  private:
    struct Version {
        QString file;
        QString front;   // Front that it was drawn from
        QString example; // And the example
    };
    struct Slot {
        QList<Version> versions;
        int current = -1;
    };
    struct Job {
        int cell = -1; // -1 draws the example
        bool fix = false;
    };
    const Scene &scene;
    QString folder, originFile;
    QNetworkAccessManager &network;
    QNetworkReply *pending = nullptr;
    QList<Slot> slots_;
    QList<Job> queue;
    QStringList examples; // Files, oldest first
    int planned = 0, step = 0;
    QProgressBar *progress;
    QTimer clock;
    QElapsedTimer drawing;
    QMap<QString, qint64> pace; // How long the last image took, by quality
    void tick();
    bool waiting = false, closeUp = false, guided = false;
    QImage origin;
    QList<QAbstractButton *> steps;
    QStackedWidget *stage, *side;
    MarkPlate *source, *plate;
    ReferenceBoard *board;
    QPlainTextEdit *idea, *face, *hair, *clothes, *keep, *fixes, *exampleFixes;
    QLabel *swatches, *title, *message, *summary, *way;
    QListWidget *versions, *gallery;
    QSlider *mix;
    Section *settings;
    ApiKeyField *key;
    QComboBox *quality;
    QPushButton *drawOrigin, *fixOrigin, *fromModel, *advance, *redo, *fix, *look, *cancel, *skip;
    QList<QCheckBox *> uses;
    void buildSteps(QVBoxLayout *);
    QWidget *originPage();
    QWidget *viewsPage();
    QWidget *modelPage();
    void select(int cell);
    void showCell(int cell);
    void refresh();
    QString description() const;
    bool stale(int cell) const; // Drawn from another example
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
struct CharacterIdea {
    QString who, face, hair, clothes;
    bool operator==(const CharacterIdea &) const = default;
};
// Put together from lists. The same seed gives the same idea.
CharacterIdea characterIdea(quint32 seed);
} // namespace deylam
