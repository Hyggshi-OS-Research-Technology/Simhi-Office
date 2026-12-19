#include "SimhiWord/WordIcons.h"
#include <QHash>
#include <QIconEngine>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QPolygonF>
#include <QtMath>

namespace Simhi::Word {
namespace {

// Palette of the icons; switched by setIconDarkTheme() so the same drawing code serves the light and dark ribbon.
QColor kInk(0x3b, 0x3a, 0x39), kBlue(0x2b, 0x57, 0x9a), kSky(0x5b, 0x9b, 0xd5), kRed(0xc4, 0x31, 0x4b),
    kYellow(0xff, 0xd3, 0x35), kGreen(0x10, 0x7c, 0x41), kGray(0xa1, 0x9f, 0x9d), kPaper(0xff, 0xff, 0xff), kPale(0xdc, 0xe9, 0xf7),
    kOrange(0xd8, 0x3b, 0x01);
bool gDark = false;
void loadPalette(bool dark) {
    gDark = dark;
    if (dark) { kInk = QColor(0xe4, 0xe4, 0xe4); kBlue = QColor(0x7f, 0xb2, 0xff); kSky = QColor(0x8c, 0xc2, 0xee); kRed = QColor(0xff, 0x6b, 0x81); kGreen = QColor(0x4c, 0xc3, 0x8a);
                kGray = QColor(0x8a, 0x88, 0x86); kPaper = QColor(0x3a, 0x3f, 0x47); kPale = QColor(0x2f, 0x4a, 0x6d); kOrange = QColor(0xff, 0x8a, 0x4c); }
    else { kInk = QColor(0x3b, 0x3a, 0x39); kBlue = QColor(0x2b, 0x57, 0x9a); kSky = QColor(0x5b, 0x9b, 0xd5); kRed = QColor(0xc4, 0x31, 0x4b); kGreen = QColor(0x10, 0x7c, 0x41);
           kGray = QColor(0xa1, 0x9f, 0x9d); kPaper = QColor(0xff, 0xff, 0xff); kPale = QColor(0xdc, 0xe9, 0xf7); kOrange = QColor(0xd8, 0x3b, 0x01); }
}

struct Canvas {
    QPainter &p;
    void pen(const QColor &c, double w = 2.0) { p.setPen(QPen(c, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin)); p.setBrush(Qt::NoBrush); }
    void fill(const QColor &c) { p.setPen(Qt::NoPen); p.setBrush(c); }
    void lines(const QColor &c, double x1, double x2, std::initializer_list<double> ys, double w = 2.0) { pen(c, w); for (double y : ys) p.drawLine(QPointF(x1, y), QPointF(x2, y)); }
    void text(const QString &s, const QRectF &r, int pt, bool bold = false, const QColor &c = kInk, bool italic = false) {
        QFont f(QStringLiteral("Sans Serif")); f.setPixelSize(pt); f.setBold(bold); f.setItalic(italic); p.setFont(f); p.setPen(c); p.drawText(r, Qt::AlignCenter, s);
    }
    void sheet(double x, double y, double w, double h, const QColor &edge = kGray) { pen(edge, 1.6); p.setBrush(kPaper); p.drawRoundedRect(QRectF(x, y, w, h), 2, 2); }
    void arrow(double x1, double y1, double x2, double y2, const QColor &c, double w = 2.2) {
        pen(c, w); p.drawLine(QPointF(x1, y1), QPointF(x2, y2));
        const double dx = x2 - x1, dy = y2 - y1, len = qMax(0.001, qSqrt(dx * dx + dy * dy)), ux = dx / len, uy = dy / len;
        p.drawLine(QPointF(x2, y2), QPointF(x2 - 5 * ux + 3.5 * uy, y2 - 5 * uy - 3.5 * ux));
        p.drawLine(QPointF(x2, y2), QPointF(x2 - 5 * ux - 3.5 * uy, y2 - 5 * uy + 3.5 * ux));
    }
    void table(double x, double y, double w, double h, int rows, int cols, const QColor &c = kBlue, bool headFill = true) {
        if (headFill) { fill(kPale); p.drawRect(QRectF(x, y, w, h / rows)); }
        pen(c, 1.6); p.drawRect(QRectF(x, y, w, h));
        for (int i = 1; i < rows; ++i) p.drawLine(QPointF(x, y + h * i / rows), QPointF(x + w, y + h * i / rows));
        for (int i = 1; i < cols; ++i) p.drawLine(QPointF(x + w * i / cols, y), QPointF(x + w * i / cols, y + h));
    }
    void plus(double cx, double cy, const QColor &c, double r = 4) { pen(c, 2.4); p.drawLine(QPointF(cx - r, cy), QPointF(cx + r, cy)); p.drawLine(QPointF(cx, cy - r), QPointF(cx, cy + r)); }
    void minus(double cx, double cy, const QColor &c, double r = 4) { pen(c, 2.4); p.drawLine(QPointF(cx - r, cy), QPointF(cx + r, cy)); }
    void magnifier(double cx, double cy, double r) { pen(kBlue, 2.4); p.setBrush(kPaper); p.drawEllipse(QPointF(cx, cy), r, r); p.drawLine(QPointF(cx + r * 0.72, cy + r * 0.72), QPointF(cx + r * 1.7, cy + r * 1.7)); }
};

bool draw(Canvas &c, const QString &id, const QColor &accent) {
    auto &p = c.p;
    const QColor acc = accent.isValid() ? accent : kRed;
    // Picture tools: a small picture glyph plus a modifier.
    const auto picture = [&](double x, double y, double w, double h, bool gray = false) {
        c.sheet(x, y, w, h, kBlue); c.fill(gray ? kGray : kGreen); QPolygonF m; m << QPointF(x + w * 0.1, y + h * 0.88) << QPointF(x + w * 0.38, y + h * 0.5) << QPointF(x + w * 0.58, y + h * 0.74) << QPointF(x + w * 0.72, y + h * 0.6) << QPointF(x + w * 0.92, y + h * 0.88); p.drawPolygon(m);
        c.fill(gray ? kGray : kYellow); p.drawEllipse(QPointF(x + w * 0.75, y + h * 0.28), w * 0.1, w * 0.1);
    };
    if (id.startsWith(QLatin1String("wordImg"))) {
        if (id == "wordImgRotateLeft" || id == "wordImgRotateRight") {
            const bool left = id == "wordImgRotateLeft"; picture(7, 11, 18, 17);
            c.pen(kBlue, 2.2); p.drawArc(QRectF(5, 1, 22, 16), left ? 20 * 16 : 40 * 16, left ? 130 * 16 : 130 * 16);
            c.arrow(left ? 8 : 24, 5.5, left ? 8 : 24, 9.5, kBlue, 2.2);
        } else if (id == "wordImgRotate") { p.save(); p.translate(16, 16); p.rotate(-18); p.translate(-16, -16); picture(6, 7, 20, 18); p.restore(); c.arrow(26, 4, 29, 11, kBlue, 2);
        } else if (id == "wordImgFlipH") { picture(2, 8, 11, 16); picture(19, 8, 11, 16); p.setPen(QPen(kBlue, 1.6, Qt::DashLine)); p.drawLine(QPointF(16, 3), QPointF(16, 29));
        } else if (id == "wordImgFlipV") { picture(8, 2, 16, 11); picture(8, 19, 16, 11); p.setPen(QPen(kBlue, 1.6, Qt::DashLine)); p.drawLine(QPointF(3, 16), QPointF(29, 16));
        } else if (id == "wordImgSize") { picture(5, 9, 18, 18); c.arrow(20, 12, 29, 3, kBlue, 2); c.arrow(12, 20, 3, 29, kBlue, 2); c.arrow(20, 12, 28.9, 3, kBlue, 2);
        } else if (id == "wordImgReset") { picture(3, 5, 26, 22); c.text("1:1", QRectF(3, 14, 26, 14), 11, true, kPaper); p.setPen(Qt::NoPen);
        } else if (id == "wordImgFit") { picture(6, 4, 20, 14); c.arrow(4, 25, 28, 25, kBlue, 2); c.arrow(28, 25, 4, 25, kBlue, 2);
        } else if (id == "wordImgCrop") { c.pen(kBlue, 2.6); p.drawLine(QPointF(9, 2), QPointF(9, 23)); p.drawLine(QPointF(9, 23), QPointF(30, 23)); p.drawLine(QPointF(2, 9), QPointF(23, 9)); p.drawLine(QPointF(23, 9), QPointF(23, 30));
        } else if (id == "wordImgGray") { picture(4, 5, 24, 22, true);
        } else if (id == "wordImgInvert") { c.pen(kBlue, 2.2); p.setBrush(kPaper); p.drawEllipse(QPointF(16, 16), 11, 11); c.fill(kBlue); QPainterPath half; half.moveTo(16, 5); half.arcTo(QRectF(5, 5, 22, 22), 90, -180); half.closeSubpath(); p.drawPath(half);
        } else if (id == "wordImgDelete") { picture(4, 5, 22, 20); c.pen(kRed, 3); p.drawLine(QPointF(18, 18), QPointF(29, 29)); p.drawLine(QPointF(29, 18), QPointF(18, 29));
        } else return false;
        return true;
    }
    if (id == "wordSave") {
        c.fill(kBlue); p.drawRoundedRect(QRectF(5, 5, 22, 22), 2.5, 2.5);
        c.fill(kPaper); p.drawRect(QRectF(10, 5, 12, 8)); p.drawRect(QRectF(9, 17, 14, 10));
        c.fill(kBlue); p.drawRect(QRectF(18, 6.5, 2.5, 5));
    } else if (id == "wordOpen") {
        c.fill(kOrange); QPolygonF f; f << QPointF(4, 9) << QPointF(12, 9) << QPointF(14, 12) << QPointF(26, 12) << QPointF(26, 26) << QPointF(4, 26); p.drawPolygon(f);
        c.fill(QColor(0xf2, 0xa3, 0x2a)); p.drawRect(QRectF(4, 15, 24, 11));
    } else if (id == "wordUndo" || id == "wordRedo") {
        const bool undo = id == "wordUndo";
        c.pen(kBlue, 2.6); QPainterPath path; path.moveTo(undo ? 9 : 23, 12); path.cubicTo(undo ? 14 : 18, 6, undo ? 26 : 6, 8, undo ? 25 : 7, 17); path.cubicTo(undo ? 24 : 8, 23, undo ? 18 : 14, 24, undo ? 14 : 18, 24); p.drawPath(path);
        c.pen(kBlue, 2.6); const double x = undo ? 7 : 25; p.drawLine(QPointF(x, 7), QPointF(x, 13)); p.drawLine(QPointF(x, 13), QPointF(undo ? 13 : 19, 13));
    } else if (id == "wordPaste") {
        c.fill(QColor(0xb8, 0x8a, 0x4f)); p.drawRoundedRect(QRectF(4, 5, 17, 22), 2, 2);
        c.fill(kGray); p.drawRoundedRect(QRectF(8, 3, 9, 5), 1.5, 1.5);
        c.sheet(12, 11, 16, 18); c.lines(kSky, 15, 25, {16, 20, 24}, 1.6);
    } else if (id == "wordCut") {
        c.pen(kBlue, 2.2); p.drawLine(QPointF(10, 4), QPointF(21, 20)); p.drawLine(QPointF(22, 4), QPointF(11, 20));
        c.pen(kInk, 2.2); p.drawEllipse(QPointF(9, 24), 3.5, 3.5); p.drawEllipse(QPointF(23, 24), 3.5, 3.5);
    } else if (id == "wordCopy") {
        c.sheet(5, 4, 15, 19); c.sheet(12, 9, 15, 19, kBlue); c.lines(kSky, 15, 24, {15, 19, 23}, 1.6);
    } else if (id == "wordFormatPainter") {
        c.fill(kYellow); p.drawRoundedRect(QRectF(5, 4, 20, 8), 2, 2);
        c.pen(kInk, 1.6); p.drawRoundedRect(QRectF(5, 4, 20, 8), 2, 2); p.drawLine(QPointF(15, 12), QPointF(15, 16)); p.drawLine(QPointF(15, 16), QPointF(22, 16));
        c.fill(kBlue); p.drawRoundedRect(QRectF(19, 16, 5, 11), 1.5, 1.5);
        c.fill(kSky); p.drawRect(QRectF(19.5, 24, 4, 4));
    } else if (id == "wordBold") { c.text("B", QRectF(2, 2, 28, 28), 24, true);
    } else if (id == "wordItalic") { c.text("I", QRectF(2, 2, 28, 28), 24, false, kInk, true);
    } else if (id == "wordUnderline") { c.text("U", QRectF(2, 0, 28, 26), 22); c.lines(kInk, 7, 25, {27}, 2.2);
    } else if (id == "wordStrike") { c.text("abc", QRectF(1, 2, 30, 28), 17); c.lines(kInk, 3, 29, {16}, 2.0);
    } else if (id == "wordSubscript") { c.text("x", QRectF(2, 3, 20, 24), 20); c.text("2", QRectF(18, 14, 12, 16), 13, true, kBlue);
    } else if (id == "wordSuperscript") { c.text("x", QRectF(2, 7, 20, 24), 20); c.text("2", QRectF(18, 1, 12, 16), 13, true, kBlue);
    } else if (id == "wordColor") { c.text("A", QRectF(2, 0, 28, 24), 22, true); c.fill(acc); p.drawRect(QRectF(5, 25, 22, 5));
    } else if (id == "wordHighlight") {
        c.fill(kPale); QPolygonF m; m << QPointF(8, 17) << QPointF(19, 5) << QPointF(26, 11) << QPointF(15, 22); p.drawPolygon(m);
        c.pen(kBlue, 1.8); p.drawPolygon(m); c.fill(acc.isValid() && accent.isValid() ? acc : kYellow); p.drawRect(QRectF(5, 25, 22, 5));
    } else if (id == "wordCase") { c.text("Aa", QRectF(1, 2, 30, 28), 20, true);
    } else if (id == "wordGrow") { c.text("A", QRectF(1, 4, 24, 26), 22, true); c.fill(kBlue); QPolygonF t; t << QPointF(24, 12) << QPointF(30, 12) << QPointF(27, 7); p.drawPolygon(t);
    } else if (id == "wordShrink") { c.text("A", QRectF(1, 6, 20, 24), 16, true); c.fill(kBlue); QPolygonF t; t << QPointF(24, 7) << QPointF(30, 7) << QPointF(27, 12); p.drawPolygon(t);
    } else if (id == "wordClearFormat") {
        c.text("A", QRectF(1, 2, 22, 26), 20, true);
        c.fill(kSky); QPolygonF e; e << QPointF(15, 22) << QPointF(24, 12) << QPointF(30, 17) << QPointF(21, 27); p.drawPolygon(e);
        c.fill(kPaper); QPolygonF e2; e2 << QPointF(15, 22) << QPointF(19, 24.5) << QPointF(21, 27) << QPointF(16, 27); p.drawPolygon(e2);
    } else if (id.startsWith("wordAlign")) {
        const double w[4] = {20, 14, 20, 12};
        for (int i = 0; i < 4; ++i) {
            double len = id == "wordAlignJustify" ? 22 : w[i]; double x = 5;
            if (id == "wordAlignCenter") x = (32 - len) / 2; else if (id == "wordAlignRight") x = 27 - len;
            c.pen(kInk, 2.2); p.drawLine(QPointF(x, 8 + i * 5.5), QPointF(x + len, 8 + i * 5.5));
        }
    } else if (id == "wordBullets") {
        c.fill(kBlue); for (double y : {9.0, 16.0, 23.0}) p.drawEllipse(QPointF(7, y), 2.3, 2.3); c.lines(kInk, 13, 27, {9, 16, 23});
    } else if (id == "wordNumbered") {
        for (int i = 0; i < 3; ++i) c.text(QString::number(i + 1), QRectF(3, 4 + i * 7, 8, 10), 9, true, kBlue); c.lines(kInk, 13, 27, {9, 16, 23});
    } else if (id == "wordIndentLess" || id == "wordIndentMore") {
        c.lines(kInk, 14, 27, {7, 13, 19, 25}); const bool more = id == "wordIndentMore"; c.arrow(more ? 4 : 11, 16, more ? 11 : 4, 16, kBlue, 2.2);
    } else if (id == "wordLineSpacing") {
        c.lines(kInk, 14, 28, {9, 16, 23}); c.arrow(7, 12, 7, 5, kBlue, 2); c.arrow(7, 20, 7, 27, kBlue, 2);
    } else if (id == "wordFormatMarks") { c.text(QString(QChar(0x00B6)), QRectF(2, 2, 28, 28), 26, true, kBlue);
    } else if (id == "wordFind" || id == "wordZoom") { c.magnifier(13, 13, 7.5); if (id == "wordZoom") c.plus(13, 13, kBlue, 3.5);
    } else if (id == "wordReplace") { c.arrow(6, 11, 25, 11, kBlue); c.arrow(26, 21, 7, 21, kBlue);
    } else if (id == "wordPageBreak") {
        c.sheet(7, 3, 18, 10); c.sheet(7, 19, 18, 10); c.pen(kBlue, 1.8); p.setPen(QPen(kBlue, 1.8, Qt::DashLine)); p.drawLine(QPointF(3, 16), QPointF(29, 16));
    } else if (id == "wordInsertTable") { c.table(4, 6, 24, 20, 4, 3);
    } else if (id == "wordInsertImage") {
        c.sheet(4, 6, 24, 20, kBlue); c.fill(kGreen); QPolygonF m; m << QPointF(6, 24) << QPointF(13, 14) << QPointF(18, 20) << QPointF(21, 17) << QPointF(26, 24); p.drawPolygon(m);
        c.fill(kYellow); p.drawEllipse(QPointF(22, 11), 2.8, 2.8);
    } else if (id == "wordInsertLink") {
        c.pen(kBlue, 2.6); p.drawRoundedRect(QRectF(3, 11, 15, 10), 5, 5); p.drawRoundedRect(QRectF(14, 11, 15, 10), 5, 5); c.pen(kPaper, 4); p.drawLine(QPointF(12, 16), QPointF(20, 16)); c.pen(kBlue, 2.4); p.drawLine(QPointF(11, 16), QPointF(21, 16));
    } else if (id == "wordSymbols") { c.text(QString(QChar(0x03A9)), QRectF(2, 2, 28, 28), 26, true, kBlue);
    } else if (id == "wordInsertDate") {
        c.sheet(5, 6, 22, 21, kBlue); c.fill(kBlue); p.drawRoundedRect(QRectF(5, 6, 22, 7), 2, 2); c.text("31", QRectF(5, 13, 22, 14), 11, true);
    } else if (id == "wordHorizontalRule") {
        c.lines(kInk, 4, 28, {16}, 2.4); c.lines(kGray, 6, 26, {8, 24}, 1.6);
    } else if (id == "wordHeader" || id == "wordFooter") {
        c.sheet(7, 3, 18, 26); const bool h = id == "wordHeader"; c.fill(kSky); p.drawRect(QRectF(9, h ? 5 : 22, 14, 5)); c.lines(kGray, 10, 22, h ? std::initializer_list<double>{14, 18} : std::initializer_list<double>{9, 13}, 1.6);
    } else if (id == "wordPageNumber") { c.sheet(7, 3, 18, 26); c.text("#", QRectF(9, 15, 14, 12), 13, true, kBlue);
    } else if (id == "wordTableAddRow") { c.table(5, 4, 22, 16, 3, 3); c.plus(16, 25, kGreen);
    } else if (id == "wordTableAddColumn") { c.table(4, 5, 16, 22, 3, 3); c.plus(25, 16, kGreen);
    } else if (id == "wordTableDeleteRow") { c.table(5, 4, 22, 16, 3, 3); c.minus(16, 25, kRed);
    } else if (id == "wordTableDeleteColumn") { c.table(4, 5, 16, 22, 3, 3); c.minus(25, 16, kRed);
    } else if (id == "wordTableMerge") { c.table(4, 7, 24, 18, 3, 3); c.fill(kPaper); p.drawRect(QRectF(9, 13, 14, 6)); c.pen(kBlue, 1.6); p.drawRect(QRectF(9, 13, 14, 6));
    } else if (id == "wordTableSplit") { c.table(4, 7, 24, 18, 3, 3); c.pen(kBlue, 1.6); p.drawLine(QPointF(16, 13), QPointF(16, 19)); c.arrow(10, 16, 14, 16, kRed, 1.6); c.arrow(22, 16, 18, 16, kRed, 1.6);
    } else if (id == "wordTableHeader") { c.table(4, 6, 24, 20, 4, 3, kBlue, false); c.fill(kBlue); p.drawRect(QRectF(4, 6, 24, 5));
    } else if (id == "wordMargins") {
        c.sheet(6, 3, 20, 26); c.pen(kBlue, 1.4); p.setPen(QPen(kBlue, 1.4, Qt::DashLine)); p.drawRect(QRectF(10, 7, 12, 18));
    } else if (id == "wordPageSize") { c.sheet(7, 3, 18, 26); c.arrow(4, 16, 9, 16, kBlue, 1.6); c.arrow(28, 16, 23, 16, kBlue, 1.6); c.arrow(16, 1.5, 16, 5, kBlue, 1.6);
    } else if (id == "wordOrientation") { c.sheet(4, 7, 15, 20); c.sheet(15, 3, 14, 11, kBlue); c.arrow(21, 22, 28, 22, kBlue, 1.8);
    } else if (id == "wordPageSetup") { c.sheet(7, 3, 18, 26); c.fill(kBlue); p.drawEllipse(QPointF(21, 21), 6, 6); c.fill(kPaper); p.drawEllipse(QPointF(21, 21), 2.4, 2.4);
    } else if (id == "wordInsertToc") {
        c.lines(kInk, 5, 22, {7, 13, 19, 25}, 2); c.lines(kBlue, 24, 28, {7, 13, 19, 25}, 2); c.pen(kGray, 1.2); p.setPen(QPen(kGray, 1.2, Qt::DotLine));
        for (double y : {10.0, 16.0, 22.0}) p.drawLine(QPointF(7, y), QPointF(27, y));
    } else if (id == "wordUpdateToc") { c.lines(kInk, 4, 18, {8, 14, 20, 26}, 2); c.arrow(20, 12, 28, 12, kGreen, 2); c.arrow(28, 20, 20, 20, kGreen, 2);
    } else if (id == "wordCaptionFigure") { c.sheet(5, 4, 22, 16, kBlue); c.fill(kGreen); QPolygonF m; m << QPointF(7, 18) << QPointF(13, 11) << QPointF(17, 15) << QPointF(20, 12) << QPointF(25, 18); p.drawPolygon(m); c.lines(kInk, 8, 24, {26}, 2);
    } else if (id == "wordCaptionTable") { c.table(5, 4, 22, 16, 3, 3); c.lines(kInk, 8, 24, {26}, 2);
    } else if (id == "wordMailList") { c.table(3, 6, 17, 18, 4, 2); c.sheet(15, 15, 14, 11, kBlue); c.pen(kBlue, 1.4); p.drawLine(QPointF(15, 15), QPointF(22, 21)); p.drawLine(QPointF(29, 15), QPointF(22, 21));
    } else if (id == "wordInsertField") { c.text(QString::fromUtf8("\u00AB\u00BB"), QRectF(1, 2, 30, 28), 20, true, kBlue);
    } else if (id == "wordMailMerge") { c.sheet(3, 8, 20, 16, kBlue); c.pen(kBlue, 1.4); p.drawLine(QPointF(3, 8), QPointF(13, 17)); p.drawLine(QPointF(23, 8), QPointF(13, 17)); c.arrow(18, 25, 29, 25, kGreen, 2.2);
    } else if (id == "wordSpellCheck" || id == "wordSpellDialog") {
        c.text("ABC", QRectF(1, 2, 30, 14), 13, true); c.pen(kGreen, 3); p.drawLine(QPointF(8, 23), QPointF(13, 28)); p.drawLine(QPointF(13, 28), QPointF(24, 18));
    } else if (id == "wordStats") { c.text("123", QRectF(1, 2, 30, 14), 13, true, kBlue); c.lines(kInk, 5, 27, {20, 25}, 2);
    } else if (id == "wordGoal") {
        c.pen(kRed, 2); p.drawEllipse(QPointF(16, 16), 11, 11); p.drawEllipse(QPointF(16, 16), 6, 6); c.fill(kRed); p.drawEllipse(QPointF(16, 16), 2, 2);
    } else if (id == "wordToggleNavigation") { c.sheet(3, 4, 26, 24, kBlue); c.fill(kPale); p.drawRect(QRectF(4, 5, 9, 22)); c.lines(kBlue, 6, 11, {10, 15, 20}, 1.6);
    } else if (id == "wordDarkMode") { c.fill(kBlue); QPainterPath m; m.addEllipse(QPointF(15, 16), 11, 11); QPainterPath cut; cut.addEllipse(QPointF(21, 12), 9, 9); p.drawPath(m.subtracted(cut));
    } else if (id == "wordReadMode") {
        c.fill(kPale); p.drawRect(QRectF(3, 7, 13, 19)); p.drawRect(QRectF(16, 7, 13, 19)); c.pen(kBlue, 1.8); p.drawLine(QPointF(16, 7), QPointF(16, 26)); p.drawRect(QRectF(3, 7, 26, 19)); c.lines(kSky, 6, 13, {12, 16, 20}, 1.4); c.lines(kSky, 19, 26, {12, 16, 20}, 1.4);
    } else if (id == "wordPrintLayout") { c.sheet(7, 3, 18, 26, kBlue); c.lines(kSky, 11, 21, {10, 15, 20}, 1.6);
    } else if (id == "wordFocusMode") {
        c.pen(kBlue, 2.4); for (int sx : {0, 1}) for (int sy : {0, 1}) { const double x = sx ? 27 : 5, y = sy ? 27 : 5, dx = sx ? -6 : 6, dy = sy ? -6 : 6; p.drawLine(QPointF(x, y), QPointF(x + dx, y)); p.drawLine(QPointF(x, y), QPointF(x, y + dy)); }
    } else if (id == "wordShowRuler") {
        c.fill(kPale); p.drawRect(QRectF(3, 11, 26, 10)); c.pen(kBlue, 1.6); p.drawRect(QRectF(3, 11, 26, 10)); for (int i = 0; i < 6; ++i) p.drawLine(QPointF(7 + i * 4, 11), QPointF(7 + i * 4, i % 2 ? 15 : 18));
    } else if (id == "wordZoomReset") { c.text("100%", QRectF(0, 2, 32, 28), 12, true, kBlue);
    } else if (id == "wordZoomIn") { c.magnifier(13, 13, 7.5); c.plus(13, 13, kBlue, 3.5);
    } else if (id == "wordZoomOut") { c.magnifier(13, 13, 7.5); c.minus(13, 13, kBlue, 3.5);
    } else if (id == "wordPrint") {
        c.sheet(9, 3, 14, 10); c.fill(kInk); p.drawRoundedRect(QRectF(3, 12, 26, 11), 2.5, 2.5); c.sheet(9, 19, 14, 10); c.fill(kGreen); p.drawEllipse(QPointF(25, 16), 1.4, 1.4);
    } else if (id == "wordSearch") { c.magnifier(13, 13, 7);
    } else { return false; }
    return true;
}

QPixmap render(const QString &id, int logical, const QColor &accent, qreal dpr = 2.0) {
    QPixmap pm(QSize(logical, logical) * dpr); pm.setDevicePixelRatio(dpr); pm.fill(Qt::transparent);
    QPainter p(&pm); p.setRenderHint(QPainter::Antialiasing, true); p.setRenderHint(QPainter::TextAntialiasing, true);
    p.scale(logical / 32.0, logical / 32.0);
    Canvas c{p};
    if (!draw(c, id, accent)) return {};
    return pm;
}

} // namespace

namespace {
// Renders on demand with the current palette, so toggling the theme only needs a repaint.
class ThemedIconEngine : public QIconEngine {
public:
    ThemedIconEngine(QString id, QColor accent) : id_(std::move(id)), accent_(std::move(accent)) {}
    void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State state) override {
        const qreal dpr = painter->device() ? painter->device()->devicePixelRatio() : 1.0;
        painter->drawPixmap(rect, pixmap(rect.size() * dpr, mode, state));
    }
    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State) override {
        const int logical = qMax(8, qMin(size.width(), size.height()));
        const QString key = QStringLiteral("%1|%2|%3|%4").arg(logical).arg(gDark).arg(int(mode == QIcon::Disabled)).arg(accent_.isValid() ? accent_.name() : QString());
        if (const auto it = cache_.constFind(key); it != cache_.constEnd()) return *it;
        const bool wasDark = gDark; (void)wasDark;
        QPixmap pm = render(id_, logical, accent_, 1.0); // exactly `size` device pixels: QIcon sets the pixel ratio itself
        if (mode == QIcon::Disabled && !pm.isNull()) {
            QImage img = pm.toImage().convertToFormat(QImage::Format_ARGB32); 
            for (int y = 0; y < img.height(); ++y) { auto *line = reinterpret_cast<QRgb *>(img.scanLine(y)); for (int x = 0; x < img.width(); ++x) { const int g = qGray(line[x]); line[x] = qRgba(g, g, g, qAlpha(line[x]) * 2 / 5); } }
            pm = QPixmap::fromImage(img);
        }
        if (cache_.size() > 64) cache_.clear();
        cache_.insert(key, pm);
        return pm;
    }
    QSize actualSize(const QSize &size, QIcon::Mode, QIcon::State) override { return size; }
    QIconEngine *clone() const override { return new ThemedIconEngine(id_, accent_); }
    QString key() const override { return QStringLiteral("simhiRibbon"); }
private:
    QString id_; QColor accent_; QHash<QString, QPixmap> cache_;
};
} // namespace

void setIconDarkTheme(bool dark) { loadPalette(dark); }
bool iconDarkTheme() { return gDark; }

QIcon ribbonIcon(const QString &id, const QColor &accent) {
    if (render(id, 16, accent).isNull()) return {};
    return QIcon(new ThemedIconEngine(id, accent));
}

} // namespace Simhi::Word
