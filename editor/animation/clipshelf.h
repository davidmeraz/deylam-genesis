#pragma once
#include "animation/motion.h"
#include <QFutureWatcher>
#include <QListWidget>
#include <QPixmap>
#include <QTimer>

namespace deylam {
// Animated pictures of the clips of a scene, drawn in the background one clip at a time.
// The clip without a name uses an empty one.
class ClipPictures final : public QObject {
    struct Strip {
        Motion clip;
        size_t body = 0;
        QList<QPixmap> frames;
    };
    QHash<QString, Strip> strips;
    QMap<QString, Motion> wanted;
    QString first, current;
    Scene scene;
    size_t body = 0;
    QTimer delay;
    QFutureWatcher<QList<QImage>> worker;
    Strip job;
    bool fresh(const QString &) const;
    void advance();

  public:
    static constexpr int count = 24;
    static constexpr QSize size{132, 150};
    ClipPictures();
    ~ClipPictures() override;
    void request(const Scene &);
    QList<QPixmap> frames(const QString &name) const { return strips.value(name).frames; }
    std::function<void(const QString &)> ready;
};
// Cards of the saved clips. The one under the pointer moves.
class ClipShelf final : public QListWidget {
    const ClipPictures &pictures;
    QTimer clock;
    int step = 0;
    void resizeEvent(QResizeEvent *) override;
    void paintEvent(QPaintEvent *) override;
    void leaveEvent(QEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;

  public:
    struct Card {
        QString name, title, time, hint;
        bool operator==(const Card &) const = default;
    };
    explicit ClipShelf(const ClipPictures &);
    void show(const QList<Card> &, const QString &active, const QString &empty);
    std::function<void(const QString &)> choose, remove;

  private:
    QList<Card> cards;
    QString notice;
};
} // namespace deylam
