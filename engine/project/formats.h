#pragma once
#include <QFileInfo>
#include <QStringList>

namespace deylam {
// The order also determines which document is the primary one in a project folder.
inline const QStringList documentSuffixes{"dgp", "dgc", "dgs", "dgx", "dgo", "dgen"};
inline const QStringList pieceSuffixes{"dgm", "dga", "dgr", "dgt", "dgh", "dgw", "dgpiece"};
inline QStringList patterns(const QStringList &suffixes) {
    QStringList result;
    for (const auto &suffix : suffixes)
        result << "*." + suffix;
    return result;
}
inline bool isDocument(const QString &file) {
    return documentSuffixes.contains(QFileInfo(file).suffix().toLower());
}
inline QString documentFilter() {
    return "Genesis (" + patterns(documentSuffixes).join(' ') + ")";
}
} // namespace deylam
