#include "session.h"
#include <QCoreApplication>
#include <QDir>
#include <iostream>
using namespace deylam;
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() != 3 || args[1] != "--root" || !QFileInfo(args[2]).isDir() ||
        QDir(args[2]).canonicalPath().size() <= 1) {
        std::cerr << "Uso: deylam-genesis-mcp --root CARPETA\n";
        return 2;
    }
    auto server = mcpSession(args[2]);
    std::string line;
    while (std::getline(std::cin, line)) {
        auto response = server(QByteArray::fromStdString(line));
        if (!response.isEmpty())
            std::cout << response.toStdString() << std::endl;
    }
}
