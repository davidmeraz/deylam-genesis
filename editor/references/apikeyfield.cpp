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
    store = new QPushButton("Save to keyring");
    store->setObjectName("saveKey");
    store->setToolTip("Save the key to your system keyring for all Genesis projects.");
    forget = new QPushButton("Forget");
    forget->setObjectName("forgetKey");
    forget->setToolTip("Remove the local key from the keyring. It will remain active at OpenAI.");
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
    store->setText(saved ? "Replace" : "Save to keyring");
    forget->setVisible(saved);
    key->setPlaceholderText(saved ? "Key saved to keyring"
                            : qEnvironmentVariable("OPENAI_API_KEY").trimmed().isEmpty()
                                ? "OpenAI API key"
                                : "Using OPENAI_API_KEY");
}
void ApiKeyField::change(bool save) {
    if (save && !validApiKey(key->text()))
        return;
    if ((saved || !save) &&
        QMessageBox::question(this, "Genesis keyring",
                              save ? "Replace the local key for all Genesis projects?"
                                   : "Remove the key from the keyring for all Genesis projects? "
                                     "It will remain active at OpenAI.",
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    busy(true);
    tell("Accessing system keyring…");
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
                      tell(save ? "Key saved to the keyring for use in "
                                  "all Genesis projects."
                                : "Key removed from the Genesis keyring.");
                  });
}
void ApiKeyField::use(std::function<void(QString)> then) {
    if (!key->text().trimmed().isEmpty())
        return then(key->text());
    if (!saved)
        return then(qEnvironmentVariable("OPENAI_API_KEY"));
    busy(true);
    tell("Reading key from keyring…");
    accessKeyring(this, KeyAction::Load, {}, [this, then](KeyResult result) {
        if (!result.error.isEmpty()) {
            busy(false);
            return tell(result.error);
        }
        then(result.key);
    });
}
} // namespace deylam
