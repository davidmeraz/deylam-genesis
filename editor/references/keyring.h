#pragma once
#include <QObject>
#include <functional>

namespace deylam {
enum class KeyAction { Save, Load, Forget };
struct KeyResult {
    QString key;
    QString error;
};
bool keyringSupported();
void accessKeyring(QObject *owner, KeyAction action, QString value, std::function<void(KeyResult)> done);
} // namespace deylam
