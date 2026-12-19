#include "SimhiWord/WordPageEdit.h"
#include <QAbstractTextDocumentLayout>
#include <QPaintEvent>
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

void WordPageEdit::paintEvent(QPaintEvent *event) {
    QTextEdit::paintEvent(event);
    QPainter p(viewport()); p.setClipRegion(event->region()); p.setRenderHint(QPainter::TextAntialiasing);
    const double z = g_.zoom, pageW = pageWidthPx(), pageH = pageHeightPx(), gap = qMax(8.0, 14.0 * z);
    const double mt = g_.top * z, mb = g_.bottom * z, ml = g_.left * z, mr = g_.right * z;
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
}
