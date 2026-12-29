#include "connection.h"
#include "session.h"
#include <QCoreApplication>
#include <QDir>
#include <iostream>
using namespace deylam;
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    auto args = app.arguments();
    if (args.size() == 2 && (args[1] == "--root" || args[1] == "--attach"))
        try {
            args << projectsDirectory();
        } catch (const std::exception &e) {
            std::cerr << e.what() << '\n';
            return 1;
        }
    if (args.size() != 3 || (args[1] != "--root" && args[1] != "--attach") ||
        !QFileInfo(args[2]).isDir() || QDir(args[2]).canonicalPath().size() <= 1) {
        std::cerr << "Uso: deylam-genesis-mcp (--root | --attach) [CARPETA]\n";
        return 2;
    }
    McpHandler forward;
    if (args[1] == "--attach")
        forward = [root = args[2]](const QByteArray &line) { return editorRequest(root, line); };
    auto server = mcpSession(args[2], {}, forward);
    std::string line;
    while (std::getline(std::cin, line)) {
        auto response = server(QByteArray::fromStdString(line));
        if (!response.isEmpty())
            std::cout << response.toStdString() << std::endl;
    }
}
