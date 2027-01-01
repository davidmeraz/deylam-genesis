#pragma once
#include <QWidget>
#include <functional>
class QLineEdit;
class QPushButton;
namespace deylam {
// OpenAI key typed for one use, kept in the system keyring or taken from OPENAI_API_KEY.
class ApiKeyField final : public QWidget {
    QLineEdit *key;
    QPushButton *store, *forget;
    bool saved = false;
    std::function<void(QString)> tell;
    std::function<void(bool)> busy;
    void updateControls();
    void change(bool save);

  public:
    ApiKeyField(std::function<void(QString)> tell, std::function<void(bool)> busy);
    // Calls back with the key. Errors of the keyring go to tell.
    void use(std::function<void(QString)> then);
};
} // namespace deylam
