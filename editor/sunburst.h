#pragma once
#include <QImage>
#include <QNetworkAccessManager>
#include <QNetworkReply>

namespace deylam {
struct ImageRequest {
    QString prompt, quality = "high", size = "1024x1024";
    QList<QImage> guides;
};
bool validApiKey(const QString &);
// Encodes at once the guides that several requests will share.
void prepareGuides(const QList<QImage> &);
QNetworkReply *requestImage(QNetworkAccessManager &, const QString &key, const ImageRequest &);
QImage readImageReply(QNetworkReply &);
// Seconds to wait when too many images were asked at once. 0 when asking again does not help, such as without balance.
int retryDelay(QNetworkReply &);
QString saveProposal(const QString &directory, const QString &target, const QString &view,
                     const QImage &);
} // namespace deylam
