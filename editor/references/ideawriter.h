#pragma once
#include <QString>
class QNetworkAccessManager;
class QNetworkReply;
namespace deylam {
// What a character looks like, apart from its body.
struct CharacterIdea {
    QString who, face, hair, clothes, keep;
    bool operator==(const CharacterIdea &) const = default;
};
// Put together from lists. The same seed gives the same idea.
CharacterIdea characterIdea(quint32 seed);
// Asks a text model for the parts that are empty. The others go as facts. No image or project data is sent.
QNetworkReply *requestIdea(QNetworkAccessManager &, const QString &key, const CharacterIdea &);
CharacterIdea readIdeaReply(QNetworkReply &); // Without who
} // namespace deylam
