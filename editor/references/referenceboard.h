#pragma once
#include "references/turnaround.h"
#include <QElapsedTimer>
#include <QWidget>
#include <functional>
namespace deylam {
// Three pages of two strips: hair and body, face and expressions, garments. The heights of the model cross the views of each strip.
class ReferenceBoard final : public QWidget {
  public:
    struct Cell {
        QString row, view;
        QImage model, drawing;
        ViewFrame place;    // Where the drawing goes in the scene
        QString note;       // Waiting, outdated...
        bool busy = false;
        float progress = -1;  // Estimated, from 0 to 1. Negative while there is nothing to compare with
        int seconds = -1;     // Since it was asked. Negative while it waits for its turn
    };
    QList<Cell> cells;
    int selected = 0, page = 0;
    float mix = 0; // Model over the drawing
    std::function<void(int)> chosen, opened;
    void updateBusy(); // Moves the circles
    explicit ReferenceBoard(const Scene &);
    void setDrawing(int cell, const QImage &);
    int cellOf(const QString &row, const QString &view = {}) const; // The first one of the row without a view
    static int pageOf(const QString &row);
    QRect cellRect(int cell) const; // In its own page
    QSize minimumSizeHint() const override { return {620, 380}; }

  private:
    const Scene &scene;
    QMap<QString, ViewFrame> frames;
    QMap<QString, QList<HeightLine>> lines;
    QElapsedTimer spin;
    static QList<QStringList> strips(int page); // The garments go two to a strip
    int cellAt(QPoint) const;
    void paintCircle(QPainter &, const QRectF &, const Cell &) const;
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
};
// One image to look at closely. Dragging leaves a numbered mark on what has to change.
class MarkPlate final : public QWidget {
  public:
    QImage image;
    QString notice;
    QList<QRectF> marks; // From 0 to 1
    bool marking = true;
    std::function<void()> changed;
    std::function<void(QString)> dropped;
    MarkPlate();
    QImage annotated() const;
    QRectF target() const;

  private:
    std::optional<QPointF> start;
    QPointF last;
    QPointF inside(QPointF) const;
    static void draw(QPainter &, const QList<QRectF> &, const QRectF &);
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void dragEnterEvent(QDragEnterEvent *) override;
    void dropEvent(QDropEvent *) override;
};
QString viewLabel(const QString &view);
QString stripLabel(const QString &row);
} // namespace deylam
