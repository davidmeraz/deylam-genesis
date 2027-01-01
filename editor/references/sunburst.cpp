#include "references/sunburst.h"
#include "references/cutout.h"
#include <QCache>
#include <QSet>
#include <QtConcurrent>
#include "scene.h"
#include "references/references.h"
#include <QBuffer>
#include <QDateTime>
#include <QFile>
#include <algorithm>
#include <QDir>
#include <QHttpMultiPart>
#include <QImageReader>
#include <QJsonDocument>
#include <QPainter>
#include <QUuid>

namespace deylam {
namespace {
QByteArray encodeGuide(const QImage &image) {
    require(!image.isNull(), "Guía vacía");
    // Send only rendered pixels. Paths, EXIF, PNG text and project data stay local.
    QImage pixels(image.size().boundedTo({2048, 2048}) == image.size()
                      ? image.size()
                      : image.size().scaled(2048, 2048, Qt::KeepAspectRatio),
                  QImage::Format_ARGB32);
    require(!pixels.isNull(), "No se pudo preparar la guía");
    QPainter painter(&pixels);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(pixels.rect(), onPaper(image));
    painter.end();
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly);
    require(pixels.save(&buffer, "PNG", 90), "No se pudo codificar la guía");
    return buffer.data();
}
// The views of one request share most of their guides. Each one is encoded once.
QCache<qint64, QByteArray> &encoded() {
    static QCache<qint64, QByteArray> cache(16);
    return cache;
}
QByteArray guidePng(const QImage &image) {
    if (const auto *kept = encoded().object(image.cacheKey()))
        return *kept;
    const auto bytes = encodeGuide(image);
    encoded().insert(image.cacheKey(), new QByteArray(bytes));
    return bytes;
}
} // namespace

bool validApiKey(const QString &key) {
    const auto token = key.trimmed().toUtf8();
    return !token.isEmpty() &&
           std::all_of(token.begin(), token.end(), [](uchar c) { return c > 32 && c < 127; });
}

void prepareGuides(const QList<QImage> &guides) {
    QList<QImage> fresh;
    QSet<qint64> seen;
    for (const auto &guide : guides)
        if (const auto id = guide.cacheKey(); !guide.isNull() && !encoded().contains(id) && !seen.contains(id)) {
            seen << id;
            fresh << guide;
        }
    const auto bytes = QtConcurrent::blockingMapped(fresh, encodeGuide);
    for (int i = 0; i < fresh.size(); ++i)
        encoded().insert(fresh[i].cacheKey(), new QByteArray(bytes[i]));
}
QNetworkReply *requestImage(QNetworkAccessManager &network, const QString &key,
                            const ImageRequest &input) {
    require(validApiKey(key), "Introduce una clave de API válida o configura OPENAI_API_KEY");
    require(!input.prompt.trimmed().isEmpty(), "Describe la referencia");
    const bool edit = !input.guides.isEmpty();
    QNetworkRequest request(QUrl(edit ? "https://api.openai.com/v1/images/edits"
                                      : "https://api.openai.com/v1/images/generations"));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(300000);
    request.setRawHeader("Authorization", "Bearer " + key.trimmed().toUtf8());
    J fields{{"model", "gpt-image-2.6-sunburst"},
             {"prompt", input.prompt},
             {"quality", input.quality},
             {"size", input.size},
             {"output_format", "png"}};
    if (!edit) {
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        return network.post(request, QJsonDocument(fields).toJson(QJsonDocument::Compact));
    }
    auto form = std::make_unique<QHttpMultiPart>(QHttpMultiPart::FormDataType);
    for (auto it = fields.begin(); it != fields.end(); ++it) {
        QHttpPart part;
        part.setHeader(QNetworkRequest::ContentDispositionHeader,
                       "form-data; name=\"" + it.key() + "\"");
        part.setBody(it.value().toString().toUtf8());
        form->append(part);
    }
    int n = 0;
    for (const auto &guide : input.guides) {
        QHttpPart part;
        part.setHeader(QNetworkRequest::ContentDispositionHeader,
                       QString("form-data; name=\"image[]\"; filename=\"guia-%1.png\"").arg(++n));
        part.setHeader(QNetworkRequest::ContentTypeHeader, "image/png");
        part.setBody(guidePng(guide));
        form->append(part);
    }
    auto *reply = network.post(request, form.get());
    form.release()->setParent(reply);
    return reply;
}

int retryDelay(QNetworkReply &reply) {
    if (reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 429)
        return 0;
    // The body is only compared, never shown.
    const auto error = QJsonDocument::fromJson(reply.peek(64 * 1024))["error"];
    if (error["code"].toString() != "rate_limit_exceeded")
        return 0;
    const int asked = reply.rawHeader("Retry-After").toInt();
    return asked > 0 ? std::min(asked, 60) : 20;
}
void checkReply(QNetworkReply &reply, const QString &model) {
    const int status = reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    // Do not display a server error body. It may contain parts of the credential or prompt.
    require(reply.error() != QNetworkReply::OperationCanceledError,
            "Solicitud cancelada. Puede haber consumo si OpenAI ya la procesó.");
    require(status != 401, "Clave rechazada. Revisa la clave de la API de OpenAI.");
    require(status != 403 && status != 404,
            "Comprueba que tu proyecto de OpenAI tenga acceso a " + model + ".");
    require(status != 429, "Límite de solicitudes o saldo insuficiente. Revisa tu cuenta de API.");
    require(status != 400, "OpenAI rechazó la solicitud. Revisa el texto y las guías.");
    require(status != 0,
            "No se pudo contactar con OpenAI. Comprueba la conexión y el tiempo de espera.");
    require(status == 200 && reply.error() == QNetworkReply::NoError,
            QString("No se pudo completar la solicitud (HTTP %1).").arg(status));
}
QImage readImageReply(QNetworkReply &reply) {
    checkReply(reply, "Sunburst");
    const auto data = QJsonDocument::fromJson(reply.readAll()).object()["data"].toArray();
    auto bytes = QByteArray::fromBase64Encoding(data.at(0).toObject()["b64_json"].toString().toLatin1(),
                                                QByteArray::AbortOnBase64DecodingErrors);
    require(bytes && !bytes.decoded.isEmpty(), "La respuesta de OpenAI no incluye una imagen válida.");
    QBuffer buffer(&bytes.decoded);
    buffer.open(QIODevice::ReadOnly);
    require(bytes.decoded.startsWith("\x89PNG\r\n\x1a\n"), "Se esperaba una imagen PNG");
    QImageReader reader(&buffer, "png");
    const auto size = reader.size();
    require(!size.isEmpty() && size.width() <= 4096 && size.height() <= 4096,
            "Dimensiones de imagen no válidas");
    const auto result = reader.read();
    require(!result.isNull(), "No se pudo leer el PNG recibido");
    return result;
}

QString saveProposal(const QString &directory, const QString &target, const QString &view,
                     const QImage &image) {
    require(referenceViews(target).contains(view) && !image.isNull(), "Propuesta no válida");
    require(!directory.isEmpty() && QDir().mkpath(directory),
            "No se pudo crear la carpeta de propuestas");
    QString name = target + "-" + view + "-" +
                   QDateTime::currentDateTimeUtc().toString("yyyyMMdd-HHmmss") + "-" +
                   QUuid::createUuid().toString(QUuid::Id128).left(8) + ".png";
    QFile file(QDir(directory).filePath(name));
    require(file.open(QIODevice::WriteOnly | QIODevice::NewOnly), "No se pudo crear el PNG");
    if (!image.save(&file, "PNG") || !file.flush()) {
        file.remove();
        throw std::runtime_error("No se pudo guardar la propuesta");
    }
    return file.fileName();
}
} // namespace deylam
