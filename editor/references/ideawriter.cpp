#include "references/ideawriter.h"
#include "scene.h"
#include "references/sunburst.h"
#include <QJsonDocument>
#include <QRandomGenerator>
namespace deylam {
CharacterIdea characterIdea(quint32 seed) {
    static const QStringList roles{"Exploradora del bosque", "Mago errante", "Guardiana de un templo", "Espadachín de la corte",
                                   "Alquimista viajera", "Cazador de reliquias", "Capitana de una nave", "Monje de la montaña"};
    static const QStringList themes{"inspiración lunar", "inspiración solar", "motivos de hojas y ramas", "motivos de cristal",
                                    "detalles de tormenta", "bordados de fuego", "aire marino", "ornamentos antiguos"};
    static const QStringList shapes{"silueta esbelta con capa larga", "silueta ancha en los hombros", "falda en paneles",
                                    "abrigo asimétrico", "túnica corta con fajín", "chaqueta entallada con capucha"};
    static const QStringList hairs{"cabello largo y suelto", "melena corta y revuelta", "cabello recogido en coleta alta",
                                   "flequillo recto y melena media", "cabello liso hasta los hombros"};
    static const QStringList faces{"rostro afilado y mirada tranquila", "rostro redondeado y ojos grandes", "mandíbula marcada y cejas rectas",
                                   "pómulos altos y mirada decidida", "rasgos suaves y una cicatriz en la ceja", "nariz fina y ojos rasgados"};
    static const QStringList palettes{"azul noche, plata y blanco", "verde musgo, cuero y bronce", "burdeos, crema y oro",
                                      "negro, violeta y turquesa", "arena, coral y marfil", "gris, celeste y cobre"};
    QRandomGenerator random(seed);
    const auto one = [&](const QStringList &list) { return list.at(random.bounded(int(list.size()))); };
    const auto upper = [](const QString &words) { return words.left(1).toUpper() + words.mid(1); };
    CharacterIdea idea;
    idea.who = one(roles) + " con " + one(themes);
    idea.face = upper(one(faces));
    idea.hair = upper(one(hairs));
    idea.clothes = upper(one(shapes)) + ". Paleta: " + one(palettes);
    return idea;
}
QNetworkReply *requestIdea(QNetworkAccessManager &network, const QString &key, const CharacterIdea &idea) {
    require(validApiKey(key), "Introduce una clave de API válida o configura OPENAI_API_KEY");
    require(!idea.who.trimmed().isEmpty(), "Escribe primero quién es el personaje");
    const QString task =
        "Describes personajes de videojuego, anime semirrealista, para un dibujante. A partir de la idea del usuario escribe en español "
        "cuatro partes. rostro: forma, ojos, cejas, nariz, boca, orejas, piel y marcas. cabello: largo, corte, peinado, textura y color. "
        "vestimenta: prendas de dentro hacia fuera, calzado, accesorios, materiales y una paleta de tres o cuatro colores. conservar: dos o "
        "tres rasgos que lo distinguen y no pueden cambiar entre dibujos. Cada parte tiene una o dos frases concretas que se puedan dibujar, "
        "sin historia ni personalidad. En lo asimétrico indica si va a la izquierda o a la derecha del personaje. El personaje es adulto. No "
        "describas su estatura ni su complexión: el cuerpo ya existe. No copies personajes conocidos. Las partes que el usuario ya escribió "
        "son hechos: no las contradigas.";
    QString words = "Idea: " + idea.who.trimmed();
    for (const auto &[name, text] : {std::pair{"rostro", idea.face}, {"cabello", idea.hair}, {"vestimenta", idea.clothes}, {"conservar", idea.keep}})
        if (!text.trimmed().isEmpty())
            words += QString("\nYa escrito, %1: %2").arg(name, text.trimmed());
    const J part{{"type", "string"}};
    const J schema{{"type", "object"},
                   {"properties", J{{"rostro", part}, {"cabello", part}, {"vestimenta", part}, {"conservar", part}}},
                   {"required", A{"rostro", "cabello", "vestimenta", "conservar"}},
                   {"additionalProperties", false}};
    const J body{{"model", "gpt-6-luna"},
                 {"store", false},
                 {"reasoning", J{{"effort", "low"}}},
                 {"max_output_tokens", 4000},
                 {"input", A{J{{"role", "system"}, {"content", task}}, J{{"role", "user"}, {"content", words}}}},
                 {"text", J{{"format", J{{"type", "json_schema"}, {"name", "personaje"}, {"strict", true}, {"schema", schema}}}}}};
    QNetworkRequest request(QUrl("https://api.openai.com/v1/responses"));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(90000);
    request.setRawHeader("Authorization", "Bearer " + key.trimmed().toUtf8());
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    return network.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
}
CharacterIdea readIdeaReply(QNetworkReply &reply) {
    checkReply(reply, "GPT-6 Luna");
    const auto answer = QJsonDocument::fromJson(reply.readAll()).object();
    QString text;
    for (const auto &item : answer["output"].toArray())
        if (item.toObject()["type"].toString() == "message")
            for (const auto &part : item.toObject()["content"].toArray()) {
                require(part.toObject()["type"].toString() != "refusal", "OpenAI no quiso describir este personaje. Prueba con otra idea.");
                if (part.toObject()["type"].toString() == "output_text")
                    text += part.toObject()["text"].toString();
            }
    require(answer["status"].toString() == "completed", "La descripción llegó incompleta. Inténtalo de nuevo.");
    const auto parts = QJsonDocument::fromJson(text.toUtf8()).object();
    const auto words = [&](const char *name) {
        const auto found = parts[name].toString().simplified().left(700);
        require(!found.isEmpty(), "La respuesta de OpenAI no incluye una descripción válida.");
        return found;
    };
    return {{}, words("rostro"), words("cabello"), words("vestimenta"), words("conservar")};
}
} // namespace deylam
