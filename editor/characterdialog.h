#pragma once
#include "newcharacter.h"
#include <QDialog>
#include <QTimer>
#include <functional>
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QNetworkAccessManager;
class QNetworkReply;
class QPlainTextEdit;
class QPushButton;
class QToolButton;
namespace deylam {
class ApiKeyField;
class ReferencePlate;
// Puts a character together from a base and the library, next to a design drawn with images.
class CharacterDialog final : public QDialog {
  public:
    using Render = std::function<QImage(const Scene &)>;
    // Returns false to keep the dialog open.
    using Create = std::function<bool(const Scene &, const QString &path, const QImage &design)>;
    CharacterDialog(QWidget *parent, QString projects, Render, Create, QNetworkAccessManager &);
    CharacterPlan plan() const;
    void rebuild();
    void createCharacter();

  private:
    QString projects;
    Render render;
    Create create;
    QNetworkAccessManager &network;
    QNetworkReply *pending = nullptr;
    QTimer delay;
    QString loadedBase;
    Scene base, built;
    bool ready = false, waiting = false;
    J palette;
    QString dye; // Color that the next click on the design picks
    QLineEdit *name;
    QComboBox *body, *face, *hair, *outfit, *colors, *clip, *quality;
    QCheckBox *useModel, *retouch;
    QPlainTextEdit *description;
    QListWidget *designs;
    QMap<QString, QToolButton *> dyes;
    ReferencePlate *model, *design;
    ApiKeyField *key;
    QWidget *controls;
    QPushButton *generate, *cancel, *accept;
    QLabel *message;
    void fillParts();
    void addDesign(const QString &path, bool select);
    void pick(QColor);
    void showPalette();
    void requestDesign();
    void setBusy(bool);
    void updateButtons();
    void reject() override;
};
// Description put together from lists. The same seed gives the same idea.
QString characterIdea(quint32 seed);
} // namespace deylam
