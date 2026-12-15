#include "connection.h"
#include <QCryptographicHash>
#include <QDir>
#include <QLocalSocket>
#include <QStandardPaths>
#include <QTimer>
namespace deylam {
namespace {
QString socketName(QString root) {
    auto dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    auto path = QDir(root).canonicalPath();
    require(!dir.isEmpty() && path.size() > 1, "Directorio de sesión no disponible");
    auto hash = QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha256).toHex().left(16);
    return dir + "/deylam-" + hash + ".sock";
}
} // namespace
EditorServer::EditorServer(QString root) : endpoint(socketName(root)), lock(endpoint + ".lock") {}
bool EditorServer::listen(McpHandler handle) {
    lock.setStaleLockTime(0);
    if (!lock.tryLock()) {
        require(lock.error() == QLockFile::LockFailedError, "No se pudo reservar el editor");
        return false;
    }
    QLocalServer::removeServer(endpoint);
    server.setSocketOptions(QLocalServer::UserAccessOption);
    require(server.listen(endpoint), server.errorString());
    QObject::connect(&server, &QLocalServer::newConnection, &server, [this, handle] {
        while (auto *peer = server.nextPendingConnection()) {
            peer->setReadBufferSize(1024 * 1024);
            QObject::connect(peer, &QLocalSocket::disconnected, peer, &QObject::deleteLater);
            QTimer::singleShot(30000, peer, &QLocalSocket::abort);
            auto receive = [peer, handle] {
                if (!peer->canReadLine()) {
                    if (peer->bytesAvailable() >= peer->readBufferSize())
                        peer->abort();
                    return;
                }
                // A single tool call per connection. No persistent copy of the document.
                auto line = peer->readLine();
                peer->write(handle(line) + '\n');
                peer->disconnectFromServer();
            };
            QObject::connect(peer, &QLocalSocket::readyRead, peer, receive);
            receive();
        }
    });
    return true;
}
QByteArray editorRequest(QString root, QByteArray line) {
    QLocalSocket peer;
    peer.connectToServer(socketName(root));
    require(peer.waitForConnected(1500), "Abre Deylam Genesis y vuelve a intentarlo");
    require(peer.write(line + '\n') == line.size() + 1, "No se pudo enviar el comando");
    while (!peer.canReadLine())
        require(peer.waitForReadyRead(30000), "El editor dejó de responder. Revisa la escena");
    return peer.readLine().trimmed();
}
} // namespace deylam
