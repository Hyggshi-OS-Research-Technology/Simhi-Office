#include "SimhiWord/WordPageEdit.h"
#include <QAbstractTextDocumentLayout>
#include <QAbstractTextDocumentLayout>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QTextBlock>
#include <QTextLayout>
#include <QPainter>
#include <QSignalBlocker>
#include <QTextDocument>
#include <QTextFrame>
#include <QtMath>

WordPageEdit::WordPageEdit(QWidget *parent) : QTextEdit(parent) {
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setFrameShape(QFrame::NoFrame);
    // Qt resets the margins when the content is replaced (setHtml, setPlainText, clear, ...): put ours back.
    connect(document(), &QTextDocument::contentsChanged, this, [this] { applyLayout(); });
    applyLayout();
}
WordPageEdit::~WordPageEdit() {
    if (auto layout = document()->documentLayout()) layout->setPaintDevice(viewport()); // dpiDevice_ dies before the document
}
void WordPageEdit::setPageGeometry(const Geometry &geometry) { g_ = geometry; applyLayout(); }
void WordPageEdit::setDecor(const QString &header, const QString &footer, bool pageNumbers) {
    header_ = header; footer_ = footer; pageNumbers_ = pageNumbers; viewport()->update();
}
void WordPageEdit::setColors(const QColor &desk, const QColor &edge, const QColor &ink) { desk_ = desk; edge_ = edge; ink_ = ink; viewport()->update(); }
void WordPageEdit::setPagePlaceholder(const QString &text) { placeholder_ = text; QTextEdit::setPlaceholderText(QString()); viewport()->update(); }
int WordPageEdit::pages() const { return qMax(1, document()->pageCount()); }
double WordPageEdit::pageHeightPx() const { return g_.pageHeight * g_.zoom; }
double WordPageEdit::pageWidthPx() const { return g_.pageWidth * g_.zoom; }

void WordPageEdit::applyLayout() {
    if (applying_) return;
    applying_ = true;
    auto *doc = document();
    const double dpi = g_.baseDpi * g_.zoom;
    const int dpm = qRound(dpi / 0.0254);
    const bool dpiChanged = dpiDevice_.dotsPerMeterX() != dpm;
    dpiDevice_.setDotsPerMeterX(dpm); dpiDevice_.setDotsPerMeterY(dpm);
    if (doc->documentLayout()->paintDevice() != &dpiDevice_) doc->documentLayout()->setPaintDevice(&dpiDevice_);
    // Page margins live in the root frame (the layout scales them with the paint device). Changing them
    // is an undoable edit in Qt, so do it silently and start a fresh history: it only happens when a
    // document is replaced or the page setup changes.
    QTextFrame *root = doc->rootFrame(); QTextFrameFormat ff = root->frameFormat();
    const auto same = [](double a, double b) { return qAbs(a - b) < 0.01; };
    if (!same(ff.topMargin(), g_.top) || !same(ff.bottomMargin(), g_.bottom) || !same(ff.leftMargin(), g_.left) || !same(ff.rightMargin(), g_.right)) {
        const bool modified = doc->isModified();
        { QSignalBlocker block(doc);
          ff.setTopMargin(g_.top); ff.setBottomMargin(g_.bottom); ff.setLeftMargin(g_.left); ff.setRightMargin(g_.right);
          root->setFrameFormat(ff); doc->clearUndoRedoStacks(); doc->setModified(modified); }
        viewport()->update();
    }
    const QSizeF page(g_.pageWidth * g_.zoom, g_.pageHeight * g_.zoom);
    if (doc->pageSize() != page) doc->setPageSize(page);
    else if (dpiChanged) doc->markContentsDirty(0, doc->characterCount());
    applying_ = false;
}
void WordPageEdit::resizeEvent(QResizeEvent *event) {
    QTextEdit::resizeEvent(event); // resets the page height to "unlimited"
    applyLayout();
}

namespace { constexpr double kHandle = 9.0; }

bool WordPageEdit::imageRectAt(int position, QRectF *rect) const {
    // The picture sits on the baseline of its line, left edge at the caret x of its position.
    auto *doc = document(); const QTextBlock block = doc->findBlock(position); if (!block.isValid() || !block.layout()) return false;
    const QTextLine line = block.layout()->lineForTextPosition(position - block.position()); if (!line.isValid()) return false;
    QTextCursor after(doc); after.setPosition(position + 1); const QTextCharFormat cf = after.charFormat(); if (!cf.isImageFormat()) return false;
    const QTextImageFormat image = cf.toImageFormat();
    const QRectF blockRect = doc->documentLayout()->blockBoundingRect(block);
    const double w = image.width() * g_.zoom, h = image.height() * g_.zoom;
    const double x = blockRect.x() + line.cursorToX(position - block.position());
    const double bottom = blockRect.y() + line.y() + line.ascent();
    if (rect) *rect = QRectF(x, bottom - h, w, h);
    return true;
}

bool WordPageEdit::selectedImage(QTextCursor *cursor, QTextImageFormat *format, QRectF *rect) const {
    QTextCursor c = textCursor();
    if (!c.hasSelection() || c.selectionEnd() - c.selectionStart() != 1) return false;
    const int start = c.selectionStart();
    if (document()->characterAt(start) != QChar::ObjectReplacementCharacter) return false;
    QTextCursor probe(document()); probe.setPosition(start + 1); if (!probe.charFormat().isImageFormat()) return false;
    if (cursor) *cursor = c; if (format) *format = probe.charFormat().toImageFormat();
    if (rect && !imageRectAt(start, rect)) return false;
    return true;
}

bool WordPageEdit::resizeSelectedImage(double width) {
    QTextCursor c; QTextImageFormat f; if (!selectedImage(&c, &f) || f.width() <= 0 || f.height() <= 0) return false;
    width = qBound(8.0, width, 6000.0);
    f.setHeight(width * f.height() / f.width()); f.setWidth(width);
    c.setCharFormat(f); setTextCursor(c); return true;
}

int WordPageEdit::handleAt(const QPointF &position) const {
    QRectF r; if (!selectedImage(nullptr, nullptr, &r)) return 0;
    const QPointF corners[4] = {r.topLeft(), r.topRight(), r.bottomRight(), r.bottomLeft()};
    for (int i = 0; i < 4; ++i) if (QRectF(corners[i].x() - kHandle / 2 - 2, corners[i].y() - kHandle / 2 - 2, kHandle + 4, kHandle + 4).contains(position)) return i + 1;
    return 0;
}

void WordPageEdit::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton && !isReadOnly()) {
        const QPointF pos = event->position();
        if (const int handle = handleAt(pos)) {
            QTextImageFormat f; QRectF r; selectedImage(nullptr, &f, &r);
            dragHandle_ = handle; dragSteps_ = 0; dragStart_ = pos; dragWidth0_ = f.width(); dragRatio_ = f.width() > 0 ? f.height() / f.width() : 1;
            event->accept(); return;
        }
        // A click on a picture selects it, like in Word.
        const QTextCursor hit = cursorForPosition(pos.toPoint());
        for (const int p : {hit.position() - 1, hit.position()}) {
            if (p < 0 || document()->characterAt(p) != QChar::ObjectReplacementCharacter) continue;
            QRectF r; if (!imageRectAt(p, &r) || !r.adjusted(-2, -2, 2, 2).contains(pos)) continue;
            QTextCursor c(document()); c.setPosition(p); c.setPosition(p + 1, QTextCursor::KeepAnchor); setTextCursor(c); viewport()->update(); event->accept(); return;
        }
    }
    QTextEdit::mousePressEvent(event);
}
void WordPageEdit::mouseMoveEvent(QMouseEvent *event) {
    if (dragHandle_) {
        const double dx = (event->position().x() - dragStart_.x()) / g_.zoom;
        const double signedDx = (dragHandle_ == 1 || dragHandle_ == 4) ? -dx : dx; // dragging a left corner outwards grows the picture
        QTextCursor c; QTextImageFormat f; if (selectedImage(&c, &f)) {
            const double width = qBound(16.0, dragWidth0_ + signedDx, 6000.0);
            f.setWidth(width); f.setHeight(width * dragRatio_);
            // One undo step for the whole drag.
            if (dragSteps_++ == 0) c.beginEditBlock(); else c.joinPreviousEditBlock();
            c.setCharFormat(f); c.endEditBlock(); setTextCursor(c);
        }
        event->accept(); return;
    }
    const int handle = handleAt(event->position());
    viewport()->setCursor(handle == 1 || handle == 3 ? Qt::SizeFDiagCursor : handle ? Qt::SizeBDiagCursor : Qt::IBeamCursor);
    QTextEdit::mouseMoveEvent(event);
}
void WordPageEdit::mouseReleaseEvent(QMouseEvent *event) {
    if (dragHandle_) { dragHandle_ = 0; event->accept(); return; }
    QTextEdit::mouseReleaseEvent(event);
}

void WordPageEdit::paintEvent(QPaintEvent *event) {
    QTextEdit::paintEvent(event);
    QPainter p(viewport()); p.setClipRegion(event->region()); p.setRenderHint(QPainter::TextAntialiasing);
    const double z = g_.zoom, pageW = pageWidthPx(), pageH = pageHeightPx(), gap = qMax(8.0, 14.0 * z);
    const double mt = g_.top * z, mb = g_.bottom * z, ml = g_.left * z, mr = g_.right * z;
    if (document()->isEmpty() && !placeholder_.isEmpty()) {
        const QRect cr = cursorRect();
        const double x = cr.isValid() && cr.x() >= ml * 0.5 ? cr.x() + 2.0 : ml + 2.0;
        const double y = cr.isValid() && cr.y() >= mt * 0.5 ? cr.y() : mt;
        QFont pf = currentFont();
        pf.setPointSizeF(pf.pointSizeF() > 0 ? pf.pointSizeF() * z : 12.0 * z);
        p.setFont(pf);
        QColor pc = palette().color(QPalette::PlaceholderText);
        if (!pc.isValid() || pc.alpha() == 0) pc = QColor(0x9a, 0x9a, 0x9a);
        p.setPen(pc);
        p.drawText(QRectF(x, y, qMax(40.0, pageW - x - mr), qMax(24.0, double(cr.height()))),
                   Qt::AlignLeft | Qt::AlignVCenter, placeholder_);
    }
    QFont f = font(); f.setPointSizeF(9 * z); p.setFont(f);
    const int count = pages();
    for (int n = 0; n < count; ++n) {
        const double top = n * pageH;
        if (top > event->rect().bottom() + gap || top + pageH < event->rect().top() - gap) continue;
        p.setPen(ink_);
        if (!header_.isEmpty()) p.drawText(QRectF(ml, top + gap / 2, pageW - ml - mr, mt - gap / 2), Qt::AlignCenter, header_);
        const QRectF foot(ml, top + pageH - mb, pageW - ml - mr, mb - gap / 2);
        if (!footer_.isEmpty()) p.drawText(foot, Qt::AlignVCenter | Qt::AlignLeft, footer_);
        if (pageNumbers_) p.drawText(foot, Qt::AlignVCenter | Qt::AlignRight, QString::number(n + 1));
        p.setPen(edge_);
        if (n == 0) p.drawLine(QPointF(0, 0), QPointF(pageW, 0));
        if (n + 1 < count) {
            const QRectF band(0, top + pageH - gap / 2, pageW, gap);
            p.fillRect(band, desk_); p.setPen(edge_);
            p.drawLine(band.topLeft(), band.topRight()); p.drawLine(band.bottomLeft(), band.bottomRight());
        } else p.drawLine(QPointF(0, top + pageH - 1), QPointF(pageW, top + pageH - 1));
        p.drawLine(QPointF(0, top + (n ? gap / 2 : 0)), QPointF(0, top + pageH - (n + 1 < count ? gap / 2 : 0)));
        p.drawLine(QPointF(pageW - 1, top + (n ? gap / 2 : 0)), QPointF(pageW - 1, top + pageH - (n + 1 < count ? gap / 2 : 0)));
    }
    QRectF image; QTextImageFormat imageFormat;
    if (selectedImage(nullptr, &imageFormat, &image)) {
        p.setClipping(false); p.setRenderHint(QPainter::Antialiasing, false);
        // Qt tints a selected picture with the selection colour; redraw it untouched, as Word does.
        const QVariant resource = document()->resource(QTextDocument::ImageResource, QUrl(imageFormat.name()));
        if (resource.userType() == QMetaType::QImage) { p.setRenderHint(QPainter::SmoothPixmapTransform, true); p.drawImage(image, resource.value<QImage>()); }
        const QColor accent(0x2b, 0x79, 0xd8);
        p.setPen(QPen(accent, 1.5)); p.setBrush(Qt::NoBrush); p.drawRect(image);
        p.setBrush(Qt::white);
        for (const QPointF &pt : {image.topLeft(), image.topRight(), image.bottomRight(), image.bottomLeft()}) p.drawRect(QRectF(pt.x() - kHandle / 2, pt.y() - kHandle / 2, kHandle, kHandle));
    }
}
