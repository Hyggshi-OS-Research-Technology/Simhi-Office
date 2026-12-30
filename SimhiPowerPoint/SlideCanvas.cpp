#include "SimhiPowerPoint/SlideCanvas.h"
#include "SimhiPowerPoint/PptDocument.h"
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QTextEdit>
#include <algorithm>

using namespace Simhi::Ppt;

SlideCanvas::SlideCanvas(QWidget *parent) : QWidget(parent) {
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setMinimumSize(400, 260);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    inlineEdit_ = new QTextEdit(this);
    inlineEdit_->hide();
    inlineEdit_->setFrameShape(QFrame::NoFrame);
    inlineEdit_->setAcceptRichText(false);
    inlineEdit_->installEventFilter(this);
    connect(inlineEdit_, &QTextEdit::textChanged, this, [this] {
        if (slide_ && editingIndex_ >= 0 && editingIndex_ < slide_->elements.size()) {
            slide_->elements[editingIndex_].text = inlineEdit_->toPlainText();
            emit slideModified();
        }
    });
}

void SlideCanvas::setSlide(Slide *slide, const SlideTheme &theme, bool widescreen) {
    commitInlineEdit();
    slide_ = slide;
    theme_ = theme;
    widescreen_ = widescreen;
    if (!slide_ || selectedIndex_ >= slide_->elements.size()) selectedIndex_ = -1;
    update();
}

void SlideCanvas::setSelectedIndex(int idx) {
    if (selectedIndex_ == idx) return;
    commitInlineEdit();
    selectedIndex_ = idx;
    emit selectionChanged(idx);
    update();
}

void SlideCanvas::setZoomPercent(int percent) {
    zoomPercent_ = std::clamp(percent, 50, 200);
    commitInlineEdit();
    update();
}

void SlideCanvas::setShowGuides(bool on) {
    showGuides_ = on;
    update();
}

void SlideCanvas::setDarkDesk(bool on) {
    darkDesk_ = on;
    update();
}

QRectF SlideCanvas::slideRect() const {
    const double aspect = widescreen_ ? (16.0 / 9.0) : (4.0 / 3.0);
    const double availW = std::max(100.0, double(width()) - 48.0);
    const double availH = std::max(100.0, double(height()) - 48.0);
    double w = availW;
    double h = w / aspect;
    if (h > availH) {
        h = availH;
        w = h * aspect;
    }
    const double z = zoomPercent_ / 100.0;
    w *= z;
    h *= z;
    return QRectF((width() - w) / 2.0, (height() - h) / 2.0, w, h);
}

int SlideCanvas::hitTest(const QPointF &pos) const {
    if (!slide_) return -1;
    const QRectF sr = slideRect();
    for (int i = int(slide_->elements.size()) - 1; i >= 0; --i) {
        const auto &el = slide_->elements[i];
        const QRectF r(sr.left() + el.rect.x() * sr.width(),
                       sr.top() + el.rect.y() * sr.height(),
                       el.rect.width() * sr.width(),
                       el.rect.height() * sr.height());
        if (r.adjusted(-6, -6, 6, 6).contains(pos)) return i;
    }
    return -1;
}

bool SlideCanvas::hitResizeHandle(const QPointF &pos, int index) const {
    if (!slide_ || index < 0 || index >= slide_->elements.size()) return false;
    const QRectF sr = slideRect();
    const auto &el = slide_->elements[index];
    const QRectF r(sr.left() + el.rect.x() * sr.width(),
                   sr.top() + el.rect.y() * sr.height(),
                   el.rect.width() * sr.width(),
                   el.rect.height() * sr.height());
    return QRectF(r.right() - 10, r.bottom() - 10, 18, 18).contains(pos);
}

void SlideCanvas::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), darkDesk_ ? QColor("#14171c") : QColor("#e6e6e6"));
    if (!slide_) return;

    const QRectF sr = slideRect();
    // Subtle drop shadow
    p.fillRect(sr.translated(3, 4), QColor(0, 0, 0, darkDesk_ ? 95 : 40));
    renderSlide(p, sr, *slide_, theme_, selectedIndex_, showGuides_);
    p.setPen(QPen(QColor(darkDesk_ ? "#3d424b" : "#c8c6c4"), 1));
    p.setBrush(Qt::NoBrush);
    p.drawRect(sr);
}

void SlideCanvas::mousePressEvent(QMouseEvent *event) {
    commitInlineEdit();
    setFocus();
    const QPointF pos = event->position();

    if (event->button() == Qt::RightButton) {
        const int hit = hitTest(pos);
        setSelectedIndex(hit);
        emit contextMenuRequestedAt(event->globalPosition().toPoint(), hit);
        return;
    }

    if (event->button() == Qt::LeftButton) {
        if (selectedIndex_ >= 0 && hitResizeHandle(pos, selectedIndex_)) {
            dragMode_ = DragMode::Resize;
            dragStartPos_ = pos;
            dragStartRect_ = slide_->elements[selectedIndex_].rect;
            return;
        }
        const int hit = hitTest(pos);
        setSelectedIndex(hit);
        if (hit >= 0) {
            dragMode_ = DragMode::Move;
            dragStartPos_ = pos;
            dragStartRect_ = slide_->elements[hit].rect;
        }
    }
}

void SlideCanvas::mouseMoveEvent(QMouseEvent *event) {
    const QPointF pos = event->position();
    if (!slide_) return;
    if (dragMode_ == DragMode::None) {
        if (selectedIndex_ >= 0 && hitResizeHandle(pos, selectedIndex_))
            setCursor(Qt::SizeFDiagCursor);
        else if (hitTest(pos) >= 0)
            setCursor(Qt::SizeAllCursor);
        else
            unsetCursor();
        return;
    }

    const QRectF sr = slideRect();
    const double dx = (pos.x() - dragStartPos_.x()) / std::max(1.0, sr.width());
    const double dy = (pos.y() - dragStartPos_.y()) / std::max(1.0, sr.height());
    auto &el = slide_->elements[selectedIndex_];

    if (dragMode_ == DragMode::Move) {
        el.rect.moveTo(std::clamp(dragStartRect_.x() + dx, 0.0, 1.0 - dragStartRect_.width()),
                       std::clamp(dragStartRect_.y() + dy, 0.0, 1.0 - dragStartRect_.height()));
    } else if (dragMode_ == DragMode::Resize) {
        el.rect.setWidth(std::clamp(dragStartRect_.width() + dx, 0.05, 1.0 - dragStartRect_.x()));
        el.rect.setHeight(std::clamp(dragStartRect_.height() + dy, 0.04, 1.0 - dragStartRect_.y()));
    }
    update();
}

void SlideCanvas::mouseReleaseEvent(QMouseEvent *) {
    if (dragMode_ != DragMode::None) {
        dragMode_ = DragMode::None;
        emit slideModified();
    }
}

void SlideCanvas::mouseDoubleClickEvent(QMouseEvent *event) {
    if (!slide_ || event->button() != Qt::LeftButton) return;
    const int hit = hitTest(event->position());
    if (hit >= 0 && slide_->elements[hit].kind == ElementKind::TextBox) {
        startInlineEdit(hit);
    }
}

void SlideCanvas::startInlineEdit(int index) {
    if (!slide_ || index < 0 || index >= slide_->elements.size()) return;
    editingIndex_ = index;
    selectedIndex_ = index;
    const auto &el = slide_->elements[index];
    const QRectF sr = slideRect();
    const QRectF r(sr.left() + el.rect.x() * sr.width(),
                   sr.top() + el.rect.y() * sr.height(),
                   el.rect.width() * sr.width(),
                   el.rect.height() * sr.height());
    const double scale = sr.width() / 960.0;
    QFont f(el.fontFamily);
    f.setPixelSize(std::max(8, int(el.fontSize * scale * 1.25)));
    f.setBold(el.bold);
    f.setItalic(el.italic);
    inlineEdit_->setFont(f);
    inlineEdit_->setStyleSheet(QStringLiteral(
        "QTextEdit { background: %1; color: %2; border: 2px solid #c43e1c; padding: 2px; }")
        .arg(slide_->customBg.isValid() ? slide_->customBg.name() : theme_.background.name(),
             el.textColor.isValid() ? el.textColor.name() : theme_.bodyColor.name()));
    inlineEdit_->setPlainText(el.text);
    inlineEdit_->setGeometry(r.toRect());
    inlineEdit_->show();
    inlineEdit_->setFocus();
}

void SlideCanvas::commitInlineEdit() {
    if (editingIndex_ < 0) return;
    if (slide_ && editingIndex_ < slide_->elements.size()) {
        slide_->elements[editingIndex_].text = inlineEdit_->toPlainText();
    }
    inlineEdit_->hide();
    editingIndex_ = -1;
    update();
}

void SlideCanvas::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Escape) {
        commitInlineEdit();
        return;
    }
    if ((event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) &&
        slide_ && selectedIndex_ >= 0 && selectedIndex_ < slide_->elements.size() && editingIndex_ < 0) {
        slide_->elements.removeAt(selectedIndex_);
        selectedIndex_ = -1;
        emit selectionChanged(-1);
        emit slideModified();
        update();
        return;
    }
    QWidget::keyPressEvent(event);
}
