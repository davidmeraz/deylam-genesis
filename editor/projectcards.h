#pragma once
#include "projects.h"
#include <QListWidget>
class QLabel;
class QPushButton;
namespace deylam {
// Row of cards as tall as its content. The page around it does the scrolling.
class Shelf final : public QListWidget {
  public:
    explicit Shelf(const char *id, bool grows = true);
    QListWidgetItem *add(const QString &name, const QString &scene, const QString &below, int step = ModelingStep);
    void picture(const QString &scene, const QImage &);
    QString scene(int row) const;

  private:
    bool grows;
    void fit();
    void resizeEvent(QResizeEvent *) override;
};
// The four steps of a character, with the one where it is.
class JourneyPath final : public QWidget {
  public:
    int step = ModelingStep;
    QSize sizeHint() const override { return {430, 30}; }

  private:
    void paintEvent(QPaintEvent *) override;
};
QString dateText(const QDateTime &);
QLabel *plainLabel(const QString &, bool quiet = true);
QPushButton *plainButton(const QString &, const char *id, bool primary = false);
} // namespace deylam
