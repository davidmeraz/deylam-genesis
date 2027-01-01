#pragma once
#include <QTimer>
#include <QElapsedTimer>
#include <QHash>
#include "references/ideawriter.h"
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
class QTabBar;
class QVBoxLayout;
namespace deylam {
class ApiKeyField;
class MarkPlate;
class ReferenceBoard;
class Section;
struct ImageRequest;
// Table to draw a character: a description, an example that is approved, its views and their way to the model.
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
        int tries = 0;
    };
    struct Flight {
        Job job;
        QElapsedTimer time;
    };
    const Scene &scene;
    QString folder, originFile;
    QNetworkAccessManager &network;
    QHash<QNetworkReply *, Flight> flights; // All the images of a request are drawn at the same time
    int delayed = 0, round = 0;            // Jobs that will be asked again, and the request they belong to
    QList<Slot> slots_;
    QStringList examples; // Files, oldest first
    int planned = 0, done = 0, step = 0;
    QString failure;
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
    QTabBar *pages;
    QPlainTextEdit *idea, *face, *hair, *clothes, *keep, *fixes, *exampleFixes;
    QLabel *swatches, *title, *message, *summary, *way;
    QListWidget *versions, *gallery;
    QSlider *mix;
    Section *settings;
    ApiKeyField *key;
    QComboBox *quality;
    QPushButton *drawOrigin, *fixOrigin, *fromModel, *writeIdea, *advance, *redo, *fix, *look, *cancel, *skip;
    QList<QCheckBox *> uses;
    QWidget *wardrobe;
    QMap<QString, QCheckBox *> worn; // The garments that the character has
    void buildSteps(QVBoxLayout *);
    QWidget *originPage();
    QWidget *viewsPage();
    QWidget *modelPage();
    void select(int cell);
    void showCell(int cell);
    void refresh();
    QString description() const;
    QNetworkReply *writing = nullptr; // The text model at work
    CharacterIdea proposed;           // Last words put by the table. What the person wrote is never replaced
    CharacterIdea openParts() const;  // The written parts, with the ones that can be replaced left empty
    void propose(const CharacterIdea &);
    void write();
    bool stale(int cell) const; // Drawn from another example
    // The drawing that a view follows: the front of its row, and for the head without hair the one that has it.
    int guideOf(int cell) const;
    QString frontOf(int cell) const; // Its file
    // Views are asked in rounds, because each one needs the previous drawings.
    enum Round { Fronts, Views, Faces, Expressions, Garments, GarmentViews, Rounds };
    Round roundOf(int cell) const;
    QList<int> missing(Round) const;
    Round next() const; // The page at sight goes first. Rounds when nothing is left
    void addVersion(int cell, const QString &file, bool fixed = false);
    void start(QList<Job>);
    void send(Job, const QString &token);
    void receive(QNetworkReply *, const QString &token);
    void settle(); // Ends the request when nothing is left
    void stop();
    ImageRequest request(const Job &) const;
    void setBusy(bool);
    void remember() const;
    void recall();
    void reject() override;
};
// Image that a saved table started from.
QImage tableOrigin(const QString &folder);
} // namespace deylam
