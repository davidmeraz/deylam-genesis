#pragma once
#include "session.h"
#include <QLocalServer>
#include <QLockFile>
namespace deylam {
// One local endpoint per projects directory, shared by all stdio clients.
class EditorServer {
    QString endpoint;
    QLockFile lock;
    QLocalServer server;

  public:
    explicit EditorServer(QString root);
    bool listen(McpHandler handle);
};
QByteArray editorRequest(QString root, QByteArray line);
} // namespace deylam
