#include "references/apikeyfield.h"
#include "references/keyring.h"
#include "references/sunburst.h"
#include <QtWidgets>
namespace deylam {
static constexpr auto keyringSetting = "references/useOpenAIKeyring";
ApiKeyField::ApiKeyField(std::function<void(QString)> say, std::function<void(bool)> wait)
    : tell(std::move(say)), busy(std::move(wait)) {
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    key = new QLineEdit;
    key->setEchoMode(QLineEdit::Password);
    key->setObjectName("apiKey");
    key->setInputMethodHints(Qt::ImhHiddenText | Qt::ImhSensitiveData | Qt::ImhNoPredictiveText);
    row->addWidget(key, 1);
    store = new QPushButton("Guardar en llavero");
    store->setObjectName("saveKey");
    store->setToolTip("Guarda la clave en el llavero de tu usuario para todos los proyectos de Genesis.");
    forget = new QPushButton("Olvidar");
    forget->setObjectName("forgetKey");
    forget->setToolTip("Elimina la clave local del llavero. La clave sigue activa en OpenAI.");
    row->addWidget(store);
    row->addWidget(forget);
    for (auto *button : {store, forget})
        button->setAutoDefault(false);
    saved = keyringSupported() && QSettings().value(keyringSetting, false).toBool();
    updateControls();
    connect(key, &QLineEdit::textChanged, this, [this] { updateControls(); });
    connect(store, &QPushButton::clicked, this, [this] { change(true); });
    connect(forget, &QPushButton::clicked, this, [this] { change(false); });
}
void ApiKeyField::updateControls() {
    store->setVisible(keyringSupported());
    store->setEnabled(validApiKey(key->text()));
    store->setText(saved ? "Reemplazar" : "Guardar en llavero");
    forget->setVisible(saved);
    key->setPlaceholderText(saved ? "Clave guardada en el llavero"
                            : qEnvironmentVariable("OPENAI_API_KEY").trimmed().isEmpty()
                                ? "Clave de API de OpenAI"
                                : "Se usará OPENAI_API_KEY");
}
void ApiKeyField::change(bool save) {
    if (save && !validApiKey(key->text()))
        return;
    if ((saved || !save) &&
        QMessageBox::question(this, "Llavero de Genesis",
                              save ? "¿Reemplazar la clave local para todos los proyectos de Genesis?"
                                   : "¿Quitar la clave del llavero para todos los proyectos de Genesis? "
                                     "Seguirá activa en OpenAI.",
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    busy(true);
    tell("Accediendo al llavero del sistema…");
    accessKeyring(this, save ? KeyAction::Save : KeyAction::Forget, save ? key->text().trimmed() : QString{},
                  [this, save](KeyResult result) {
                      busy(false);
                      if (!result.error.isEmpty())
                          return tell(result.error);
                      // Persist the opt-in flag only.
                      saved = save;
                      QSettings().setValue(keyringSetting, save);
                      key->setText({});
                      updateControls();
                      tell(save ? "Clave guardada en el llavero. Se usará al generar en "
                                  "cualquier proyecto de Genesis."
                                : "Clave eliminada del llavero de Genesis.");
                  });
}
void ApiKeyField::use(std::function<void(QString)> then) {
    if (!key->text().trimmed().isEmpty())
        return then(key->text());
    if (!saved)
        return then(qEnvironmentVariable("OPENAI_API_KEY"));
    busy(true);
    tell("Leyendo la clave del llavero…");
    accessKeyring(this, KeyAction::Load, {}, [this, then](KeyResult result) {
        if (!result.error.isEmpty()) {
            busy(false);
            return tell(result.error);
        }
        then(result.key);
    });
}
} // namespace deylam
