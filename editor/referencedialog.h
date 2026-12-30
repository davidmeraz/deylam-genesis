#pragma once
#include "scene.h"
#include <QDialog>
#include <QNetworkAccessManager>
class QComboBox;
class QSpinBox;
class QPlainTextEdit;
class QLabel;
class QNetworkReply;

namespace deylam {
struct ImageRequest;
class ApiKeyField;
class GuidePicker;
class ReferencePlate;
struct Proposal {
    QString target, view;
    QImage image;
    int splitY = 50, splitX = 50;
};
class ReferenceDialog : public QDialog {
  public:
    ReferenceDialog(QWidget *, const Scene &, QString project, QString workspace,
                    std::function<QImage()> capture, QNetworkAccessManager &);
    Proposal proposal() const { return proposed; }

  private:
    QNetworkAccessManager &network;
    QNetworkReply *pending = nullptr;
    QComboBox *target, *view, *quality, *size;
    QWidget *cuts;
    QComboBox *review;
    QSpinBox *splitX, *splitY;
    ApiKeyField *key;
    void sendRequest(const ImageRequest &, const QString &);
    QPlainTextEdit *instructions;
    GuidePicker *primary, *secondary;
    ReferencePlate *preview;
    QLabel *message, *caption, *file;
    QPushButton *generate, *cancel, *apply, *useLocal;
    QWidget *options;
    QString directory;
    Proposal proposed;
    void updateViews(QString preferred);
    void refreshPreview();
    void generateImage();
    void showProposal(const QImage &, bool generated);
    void setBusy(bool);
    void reject() override;
};
} // namespace deylam
