#ifdef GENESIS_LIBSECRET
#include <libsecret/secret.h>
#endif
#include "references/keyring.h"
#include <QFutureWatcher>
#include <QtConcurrentRun>
#include <memory>

namespace deylam {
#ifdef GENESIS_LIBSECRET
namespace {
const SecretSchema schema = {
    "com.deylam.Genesis.OpenAI",
    SECRET_SCHEMA_NONE,
    {{"service", SECRET_SCHEMA_ATTRIBUTE_STRING}, {nullptr, SECRET_SCHEMA_ATTRIBUTE_STRING}}};

KeyResult perform(KeyAction action, const QString &value, GCancellable *cancel) {
    g_autoptr(GError) error = nullptr;
    if (action == KeyAction::Save) {
        if (!secret_password_store_sync(&schema, SECRET_COLLECTION_DEFAULT, "Deylam Genesis · OpenAI",
                                        value.toUtf8().constData(), cancel, &error, "service",
                                        "api.openai.com", nullptr))
            return {{}, "No se pudo guardar la clave. Comprueba que el llavero esté desbloqueado."};
        return {};
    }
    if (action == KeyAction::Forget) {
        // Clear only unlocked items. Request unlocking without loading the secret into the editor.
        auto *matches = secret_password_search_sync(&schema, SECRET_SEARCH_UNLOCK, cancel, &error,
                                                    "service", "api.openai.com", nullptr);
        if (error)
            return {{}, "No se pudo consultar el llavero. Comprueba que esté desbloqueado."};
        if (!matches)
            return {};
        g_list_free_full(matches, g_object_unref);
        if (!secret_password_clear_sync(&schema, cancel, &error, "service", "api.openai.com", nullptr))
            return {{}, "No se pudo eliminar la clave del llavero."};
        return {};
    }
    std::unique_ptr<gchar, decltype(&secret_password_free)> password(
        secret_password_lookup_sync(&schema, cancel, &error, "service", "api.openai.com", nullptr),
        secret_password_free);
    if (error)
        return {{}, "No se pudo acceder al llavero. Desbloquéalo o usa una clave temporal."};
    if (!password)
        return {{}, "Clave no disponible. Desbloquea el llavero o guarda una clave nueva."};
    return {QString::fromUtf8(password.get()), {}};
}
} // namespace

bool keyringSupported() { return true; }

void accessKeyring(QObject *owner, KeyAction action, QString value,
                   std::function<void(KeyResult)> done) {
    // Unlocking a collection can involve user interaction. Keep it off the UI thread.
    auto cancel = std::shared_ptr<GCancellable>(g_cancellable_new(), g_object_unref);
    auto *watcher = new QFutureWatcher<KeyResult>(owner);
    QObject::connect(watcher, &QObject::destroyed, [cancel] { g_cancellable_cancel(cancel.get()); });
    QObject::connect(watcher, &QFutureWatcher<KeyResult>::finished, owner,
                     [watcher, done = std::move(done)] {
                         watcher->deleteLater();
                         done(watcher->result());
                     });
    watcher->setFuture(
        QtConcurrent::run([action, value, cancel] { return perform(action, value, cancel.get()); }));
}
#else
bool keyringSupported() { return false; }
void accessKeyring(QObject *, KeyAction, QString, std::function<void(KeyResult)> done) {
    done({{}, "Esta compilación no incluye soporte de llavero."});
}
#endif
} // namespace deylam
