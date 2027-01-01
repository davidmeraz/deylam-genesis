#pragma once
#include <QLabel>
#include <QPainter>
#include <QToolButton>
#include <QVBoxLayout>
namespace deylam {
// Name of a control. Every section of a panel starts its sliders at the same column.
inline QLabel *rowLabel(const QString &text) {
    auto *label = new QLabel(text);
    label->setFixedWidth(112);
    return label;
}
// Sample of a colour with its own outline, so a dark one stays visible, and room before the text.
inline QPixmap colorChip(const QColor &color) {
    QPixmap chip(26, 16);
    chip.fill(Qt::transparent);
    QPainter p(&chip);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QColor("#737781"));
    p.setBrush(color);
    p.drawRoundedRect(QRectF(.5, .5, 20, 15), 3, 3);
    return chip;
}
// Titled block of a tool panel. Its header folds the content and can carry a short note.
class Section : public QWidget {
    QLabel *note = new QLabel;

  public:
    QToolButton *header = new QToolButton;
    QVBoxLayout *content;
    // The window remembers the state of every header called section_*.
    Section(const QString &name, const QString &title, bool open = true) {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(7);
        header->setObjectName("section_" + name);
        header->setProperty("section", true);
        header->setText(title);
        header->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        header->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        header->setCheckable(true);
        note->setObjectName("sub");
        note->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *row = new QHBoxLayout(header);
        row->setContentsMargins(0, 3, 4, 0);
        row->addWidget(note, 0, Qt::AlignRight | Qt::AlignVCenter);
        layout->addWidget(header);
        auto *body = new QWidget;
        content = new QVBoxLayout(body);
        content->setContentsMargins(2, 0, 2, 8);
        content->setSpacing(7);
        layout->addWidget(body);
        auto fold = [this, body](bool on) {
            header->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
            body->setVisible(on);
        };
        header->setChecked(open);
        fold(open);
        connect(header, &QToolButton::toggled, this, fold);
    }
    void setNote(const QString &text) { note->setText(text); }
};
} // namespace deylam
