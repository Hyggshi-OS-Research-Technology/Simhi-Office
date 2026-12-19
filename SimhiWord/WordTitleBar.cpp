#include "SimhiWord/WordTitleBar.h"
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QWindow>

namespace {
class CaptionButton : public QAbstractButton {
public:
    enum Kind { Minimize, Maximize, Close };
    CaptionButton(Kind kind, QWidget *parent) : QAbstractButton(parent), kind_(kind) {
        setFixedSize(46, 34); setFocusPolicy(Qt::NoFocus); setCursor(Qt::ArrowCursor); setAttribute(Qt::WA_Hover);
        setObjectName(kind == Minimize ? "wordMinimize" : kind == Maximize ? "wordMaximize" : "wordClose");
    }
    void setRestore(bool restore) { restore_ = restore; update(); }
    bool isRestore() const { return restore_; }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        if (underMouse() || isDown()) p.fillRect(rect(), kind_ == Close ? QColor(isDown() ? 0xb0 : 0xe8, isDown() ? 0x0e : 0x11, isDown() ? 0x1c : 0x23) : QColor(255, 255, 255, isDown() ? 70 : 40));
        p.setPen(QPen(Qt::white, 1.1)); p.setBrush(Qt::NoBrush); p.setRenderHint(QPainter::Antialiasing, false);
        const int cx = width() / 2, cy = height() / 2;
        if (kind_ == Minimize) p.drawLine(cx - 5, cy, cx + 5, cy);
        else if (kind_ == Maximize) {
            if (!restore_) p.drawRect(QRect(cx - 5, cy - 5, 10, 10));
            else { p.drawRect(QRect(cx - 5, cy - 2, 7, 7)); p.drawLine(cx - 2, cy - 5, cx + 5, cy - 5); p.drawLine(cx + 5, cy - 5, cx + 5, cy + 2); p.drawLine(cx - 2, cy - 5, cx - 2, cy - 2); p.drawLine(cx + 2, cy + 2, cx + 5, cy + 2); }
        } else { p.setRenderHint(QPainter::Antialiasing, true); p.setPen(QPen(Qt::white, 1.2)); p.drawLine(QPointF(cx - 5, cy - 5), QPointF(cx + 5, cy + 5)); p.drawLine(QPointF(cx + 5, cy - 5), QPointF(cx - 5, cy + 5)); }
    }
private:
    Kind kind_; bool restore_ = false;
};
} // namespace

WordTitleBar::WordTitleBar(QWidget *parent) : QWidget(parent) { setObjectName("wordTitleBar"); setAttribute(Qt::WA_StyledBackground, true); }

void WordTitleBar::addCaptionButtons(QHBoxLayout *row) {
    auto min = new CaptionButton(CaptionButton::Minimize, this), max = new CaptionButton(CaptionButton::Maximize, this), close = new CaptionButton(CaptionButton::Close, this);
    minimize_ = min; maximize_ = max; close_ = close;
    min->setToolTip(tr("Thu nhỏ")); close->setToolTip(tr("Đóng")); max->setToolTip(tr("Phóng to"));
    row->addWidget(min); row->addWidget(max); row->addWidget(close);
    connect(min, &QAbstractButton::clicked, this, [this] { window()->showMinimized(); });
    connect(max, &QAbstractButton::clicked, this, [this] { window()->isMaximized() ? window()->showNormal() : window()->showMaximized(); });
    connect(close, &QAbstractButton::clicked, this, [this] { window()->close(); });
}
void WordTitleBar::refreshMaximizeState() {
    if (auto max = static_cast<CaptionButton *>(maximize_)) { const bool maxed = window()->isMaximized() || window()->isFullScreen(); max->setRestore(maxed); max->setToolTip(maxed ? tr("Khôi phục") : tr("Phóng to")); }
}
void WordTitleBar::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton && !window()->isFullScreen()) {
        if (auto handle = window()->windowHandle()) handle->startSystemMove();
        event->accept(); return;
    }
    QWidget::mousePressEvent(event);
}
void WordTitleBar::mouseDoubleClickEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) { window()->isMaximized() ? window()->showNormal() : window()->showMaximized(); event->accept(); return; }
    QWidget::mouseDoubleClickEvent(event);
}
