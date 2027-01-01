#pragma once
#include "project/pieces.h"
#include <QDialog>
#include <functional>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

namespace deylam {
// Parts of finished characters, one file each, to build the next one.
class PieceLibrary final : public QDialog {
    const Scene &scene;
    QString folder;
    std::function<bool(J)> dispatch;
    std::function<QImage()> capture;
    QComboBox *filter, *kind;
    QListWidget *list;
    QLineEdit *name;
    QPushButton *apply, *remove, *store;
    QLabel *note;
    QString selected() const;
    void updateButtons();
    void showEvent(QShowEvent *) override;

  public:
    PieceLibrary(QWidget *parent, const Scene &, QString folder, std::function<bool(J)> dispatch,
                 std::function<QImage()> capture);
    // The question before replacing or deleting a file. Tests answer it.
    std::function<bool(QString)> confirm;
    void reload();
    void sync();
    void savePiece();
    void applySelected();
    void removeSelected();
};
} // namespace deylam
