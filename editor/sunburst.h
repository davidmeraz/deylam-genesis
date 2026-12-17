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
QNetworkReply *requestImage(QNetworkAccessManager &, const QString &key, const ImageRequest &);
QImage readImageReply(QNetworkReply &);
QString saveProposal(const QString &directory, const QString &target, const QString &view,
                     const QImage &);
} // namespace deylam
