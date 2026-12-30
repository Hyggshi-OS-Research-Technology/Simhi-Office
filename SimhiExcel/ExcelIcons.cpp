#include "SimhiExcel/ExcelIcons.h"
#include "SimhiWord/WordIcons.h"
#include <QIconEngine>
#include <QPainter>
#include <QPen>
#include <QPolygonF>

namespace Simhi::Excel {
namespace {

QColor kInk(0x3b, 0x3a, 0x39), kGreen(0x21, 0x73, 0x46), kLightGreen(0xd8, 0xee, 0xe1),
    kRed(0xc4, 0x31, 0x4b), kBlue(0x2b, 0x57, 0x9a), kOrange(0xd8, 0x3b, 0x01),
    kGray(0x8a, 0x88, 0x86), kPaper(0xff, 0xff, 0xff), kYellow(0xff, 0xd3, 0x35);
bool gDark = false;

void loadPalette(bool dark) {
    gDark = dark;
    if (dark) {
        kInk = QColor(0xe4, 0xe4, 0xe4);
        kGreen = QColor(0x4c, 0xc3, 0x8a);
        kLightGreen = QColor(0x1f, 0x4a, 0x35);
        kRed = QColor(0xff, 0x6b, 0x81);
        kBlue = QColor(0x7f, 0xb2, 0xff);
        kOrange = QColor(0xff, 0x8a, 0x4c);
        kGray = QColor(0x8a, 0x88, 0x86);
        kPaper = QColor(0x3a, 0x3f, 0x47);
    } else {
        kInk = QColor(0x3b, 0x3a, 0x39);
        kGreen = QColor(0x21, 0x73, 0x46);
        kLightGreen = QColor(0xd8, 0xee, 0xe1);
        kRed = QColor(0xc4, 0x31, 0x4b);
        kBlue = QColor(0x2b, 0x57, 0x9a);
        kOrange = QColor(0xd8, 0x3b, 0x01);
        kGray = QColor(0x8a, 0x88, 0x86);
        kPaper = QColor(0xff, 0xff, 0xff);
    }
}

void drawText(QPainter &p, const QString &s, const QRectF &r, int px, bool bold, bool italic, const QColor &c) {
    QFont f(QStringLiteral("Sans Serif"));
    f.setPixelSize(px);
    f.setBold(bold);
    f.setItalic(italic);
    p.setFont(f);
    p.setPen(c);
    p.drawText(r, Qt::AlignCenter, s);
}

void drawPen(QPainter &p, const QColor &c, double w = 1.8) {
    p.setPen(QPen(c, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
}

bool drawExcel(QPainter &p, const QString &id, const QColor &accent) {
    const QColor acc = accent.isValid() ? accent : kYellow;

    if (id == "xlAlignTop" || id == "xlAlignMiddle" || id == "xlAlignBottom") {
        drawPen(p, kInk, 1.9);
        const double yOff = (id == "xlAlignTop") ? 6.0 : (id == "xlAlignMiddle" ? 11.5 : 17.0);
        p.drawLine(QPointF(6, yOff), QPointF(26, yOff));
        p.drawLine(QPointF(6, yOff + 4.5), QPointF(20, yOff + 4.5));
        p.drawLine(QPointF(6, yOff + 9.0), QPointF(24, yOff + 9.0));
        return true;
    }
    if (id == "xlWrapText") {
        drawPen(p, kInk, 1.8);
        p.drawLine(QPointF(5, 8), QPointF(27, 8));
        p.drawLine(QPointF(5, 16), QPointF(22, 16));
        p.drawLine(QPointF(5, 24), QPointF(15, 24));
        drawPen(p, kGreen, 2.0);
        p.drawArc(QRectF(17, 16, 10, 8), -90 * 16, 180 * 16);
        p.drawLine(QPointF(18, 24), QPointF(21, 21));
        p.drawLine(QPointF(18, 24), QPointF(21, 27));
        return true;
    }
    if (id == "xlMerge") {
        p.setPen(Qt::NoPen); p.setBrush(kLightGreen);
        p.drawRect(QRectF(5, 8, 22, 16));
        drawPen(p, kGreen, 1.7);
        p.drawRect(QRectF(5, 8, 22, 16));
        drawPen(p, kGray, 1.1);
        p.drawLine(QPointF(5, 13), QPointF(27, 13));
        p.drawLine(QPointF(5, 19), QPointF(27, 19));
        drawPen(p, kGreen, 2.0);
        p.drawLine(QPointF(8, 16), QPointF(14, 16));
        p.drawLine(QPointF(12, 13.5), QPointF(14.5, 16));
        p.drawLine(QPointF(12, 18.5), QPointF(14.5, 16));
        p.drawLine(QPointF(24, 16), QPointF(18, 16));
        p.drawLine(QPointF(20, 13.5), QPointF(17.5, 16));
        p.drawLine(QPointF(20, 18.5), QPointF(17.5, 16));
        return true;
    }
    if (id == "xlBorders") {
        drawPen(p, kInk, 1.6);
        p.setBrush(kPaper);
        p.drawRect(QRectF(5, 5, 22, 22));
        drawPen(p, kGray, 1.3);
        p.drawLine(QPointF(5, 16), QPointF(27, 16));
        p.drawLine(QPointF(16, 5), QPointF(16, 27));
        drawPen(p, kGreen, 2.6);
        p.drawLine(QPointF(5, 27), QPointF(27, 27));
        return true;
    }
    if (id == "xlFill") {
        drawPen(p, kInk, 1.8);
        p.drawRoundedRect(QRectF(7, 7, 16, 15), 2, 2);
        p.setPen(Qt::NoPen); p.setBrush(acc);
        p.drawRect(QRectF(4, 24, 24, 5));
        p.setBrush(kBlue);
        p.drawEllipse(QPointF(24, 18), 2.5, 3.2);
        return true;
    }
    if (id == "xlAutoSum") {
        drawText(p, QStringLiteral("Σ"), QRectF(2, 2, 28, 28), 24, true, false, kGreen);
        return true;
    }
    if (id == "xlFx") {
        drawText(p, QStringLiteral("fx"), QRectF(1, 2, 30, 28), 20, true, true, kGreen);
        return true;
    }
    if (id == "xlCurrency") {
        drawText(p, QStringLiteral("₫"), QRectF(2, 2, 28, 28), 20, true, false, kGreen);
        return true;
    }
    if (id == "xlPercent") {
        drawText(p, QStringLiteral("%"), QRectF(2, 2, 28, 28), 21, true, false, kInk);
        return true;
    }
    if (id == "xlComma") {
        drawText(p, QStringLiteral(",00"), QRectF(1, 2, 30, 28), 16, true, false, kInk);
        return true;
    }
    if (id == "xlDecInc") {
        drawText(p, QStringLiteral(".0"), QRectF(2, 3, 22, 16), 14, true, false, kInk);
        drawPen(p, kGreen, 2.0);
        p.drawLine(QPointF(10, 23), QPointF(24, 23));
        p.drawLine(QPointF(20, 19), QPointF(24, 23));
        p.drawLine(QPointF(20, 27), QPointF(24, 23));
        return true;
    }
    if (id == "xlDecDec") {
        drawText(p, QStringLiteral(".00"), QRectF(1, 3, 28, 16), 13, true, false, kInk);
        drawPen(p, kOrange, 2.0);
        p.drawLine(QPointF(22, 23), QPointF(8, 23));
        p.drawLine(QPointF(12, 19), QPointF(8, 23));
        p.drawLine(QPointF(12, 27), QPointF(8, 23));
        return true;
    }
    if (id == "xlSortAZ" || id == "xlSortZA") {
        drawText(p, id == "xlSortAZ" ? QStringLiteral("A") : QStringLiteral("Z"), QRectF(3, 3, 14, 14), 13, true, false, kGreen);
        drawText(p, id == "xlSortAZ" ? QStringLiteral("Z") : QStringLiteral("A"), QRectF(3, 16, 14, 14), 13, true, false, kInk);
        drawPen(p, kGreen, 2.2);
        p.drawLine(QPointF(23, 6), QPointF(23, 25));
        p.drawLine(QPointF(18.5, 20.5), QPointF(23, 25));
        p.drawLine(QPointF(27.5, 20.5), QPointF(23, 25));
        return true;
    }
    if (id == "xlFilter") {
        QPolygonF poly;
        poly << QPointF(5, 6) << QPointF(27, 6) << QPointF(19, 16) << QPointF(19, 26)
             << QPointF(13, 23) << QPointF(13, 16);
        drawPen(p, kGreen, 1.8);
        p.setBrush(kLightGreen);
        p.drawPolygon(poly);
        return true;
    }
    if (id == "xlClear") {
        drawPen(p, kInk, 1.8);
        QPolygonF poly;
        poly << QPointF(6, 20) << QPointF(16, 8) << QPointF(26, 16) << QPointF(16, 26) << QPointF(10, 26);
        p.setBrush(kPaper);
        p.drawPolygon(poly);
        drawPen(p, kRed, 2.2);
        p.drawLine(QPointF(6, 26), QPointF(26, 26));
        return true;
    }
    if (id == "xlChart") {
        drawPen(p, kInk, 1.8);
        p.drawLine(QPointF(5, 26), QPointF(27, 26));
        p.drawLine(QPointF(5, 26), QPointF(5, 5));
        p.setPen(Qt::NoPen);
        p.setBrush(kGreen); p.drawRect(QRectF(8, 16, 4.5, 9.5));
        p.setBrush(kBlue);  p.drawRect(QRectF(14.5, 9, 4.5, 16.5));
        p.setBrush(kOrange); p.drawRect(QRectF(21, 13, 4.5, 12.5));
        return true;
    }
    if (id == "xlComment") {
        drawPen(p, kOrange, 1.8);
        p.setBrush(gDark ? QColor(0x4f, 0x3f, 0x20) : QColor(0xff, 0xf4, 0xc2));
        p.drawRoundedRect(QRectF(4, 5, 24, 17), 3, 3);
        QPolygonF tail; tail << QPointF(9, 22) << QPointF(14, 22) << QPointF(8, 28);
        p.drawPolygon(tail);
        return true;
    }
    if (id == "xlFreeze") {
        p.setPen(Qt::NoPen);
        p.setBrush(kLightGreen); p.drawRect(QRectF(5, 5, 22, 8));
        p.drawRect(QRectF(5, 5, 8, 22));
        drawPen(p, kGray, 1.4); p.drawRect(QRectF(5, 5, 22, 22));
        drawPen(p, kBlue, 2.2);
        p.drawLine(QPointF(5, 13), QPointF(27, 13));
        p.drawLine(QPointF(13, 5), QPointF(13, 27));
        return true;
    }
    if (id == "xlGridlines") {
        drawPen(p, kGreen, 1.5);
        p.drawRect(QRectF(5, 5, 22, 22));
        p.drawLine(QPointF(5, 12), QPointF(27, 12));
        p.drawLine(QPointF(5, 20), QPointF(27, 20));
        p.drawLine(QPointF(12, 5), QPointF(12, 27));
        p.drawLine(QPointF(20, 5), QPointF(20, 27));
        return true;
    }
    if (id == "xlHeadings") {
        p.setPen(Qt::NoPen); p.setBrush(kLightGreen);
        p.drawRect(QRectF(5, 5, 22, 7));
        p.drawRect(QRectF(5, 5, 7, 22));
        drawPen(p, kGreen, 1.6); p.drawRect(QRectF(5, 5, 22, 22));
        p.drawLine(QPointF(5, 12), QPointF(27, 12));
        p.drawLine(QPointF(12, 5), QPointF(12, 27));
        return true;
    }
    if (id == "xlInsertRow" || id == "xlInsertCol" || id == "xlDeleteRow" || id == "xlDeleteCol") {
        const bool isRow = id.contains("Row");
        const bool isDel = id.contains("Delete");
        drawPen(p, kGray, 1.5);
        p.setBrush(kPaper);
        p.drawRect(QRectF(5, 5, 22, 22));
        p.setPen(Qt::NoPen);
        p.setBrush(isDel ? QColor(0xf9, 0xd4, 0xd9) : kLightGreen);
        if (isRow) p.drawRect(QRectF(5, 12, 22, 8));
        else p.drawRect(QRectF(12, 5, 8, 22));
        drawPen(p, isDel ? kRed : kGreen, 2.2);
        if (isDel) {
            p.drawLine(QPointF(20, 20), QPointF(28, 28));
            p.drawLine(QPointF(28, 20), QPointF(20, 28));
        } else {
            p.drawLine(QPointF(24, 19), QPointF(24, 28));
            p.drawLine(QPointF(19.5, 23.5), QPointF(28.5, 23.5));
        }
        return true;
    }
    if (id == "xlCondFormat") {
        drawPen(p, kGray, 1.4); p.drawRect(QRectF(5, 5, 22, 22));
        p.setPen(Qt::NoPen);
        p.setBrush(kGreen); p.drawRect(QRectF(7, 8, 12, 4));
        p.setBrush(kYellow); p.drawRect(QRectF(7, 14, 18, 4));
        p.setBrush(kRed); p.drawRect(QRectF(7, 20, 8, 4));
        return true;
    }
    if (id == "xlRecalc") {
        drawPen(p, kGreen, 2.2);
        p.drawArc(QRectF(6, 6, 20, 20), 40 * 16, 280 * 16);
        p.drawLine(QPointF(22, 7), QPointF(26, 12));
        p.drawLine(QPointF(20, 12), QPointF(26, 12));
        return true;
    }
    if (id == "xlShowFormulas") {
        drawText(p, QStringLiteral("=f"), QRectF(2, 2, 28, 28), 18, true, true, kGreen);
        return true;
    }
    if (id == "xlFormatCells") {
        drawPen(p, kGreen, 1.7); p.setBrush(kPaper);
        p.drawRect(QRectF(5, 6, 22, 20));
        p.drawLine(QPointF(5, 13), QPointF(27, 13));
        p.drawLine(QPointF(15, 6), QPointF(15, 26));
        return true;
    }
    if (id == "xlDedupe") {
        drawPen(p, kGreen, 1.7);
        p.drawLine(QPointF(5, 9), QPointF(27, 9));
        drawPen(p, kRed, 1.7);
        p.drawLine(QPointF(5, 16), QPointF(27, 16));
        drawPen(p, kGreen, 1.7);
        p.drawLine(QPointF(5, 23), QPointF(27, 23));
        return true;
    }
    if (id == "xlCsv") {
        drawPen(p, kGreen, 1.7); p.setBrush(kPaper);
        p.drawRoundedRect(QRectF(6, 4, 20, 24), 2, 2);
        drawText(p, QStringLiteral("CSV"), QRectF(6, 10, 20, 14), 8, true, false, kGreen);
        return true;
    }
    if (id == "xlPdf") {
        drawPen(p, kRed, 1.7); p.setBrush(kPaper);
        p.drawRoundedRect(QRectF(6, 4, 20, 24), 2, 2);
        drawText(p, QStringLiteral("PDF"), QRectF(6, 10, 20, 14), 8, true, false, kRed);
        return true;
    }
    if (id == "xlFormatTable") {
        p.setPen(Qt::NoPen);
        p.setBrush(kGreen); p.drawRect(QRectF(5, 6, 22, 6));
        p.setBrush(kLightGreen); p.drawRect(QRectF(5, 16, 22, 5));
        drawPen(p, kGreen, 1.4); p.drawRect(QRectF(5, 6, 22, 20));
        return true;
    }
    if (id == "xlFontGrow") {
        drawText(p, QStringLiteral("A"), QRectF(2, 6, 20, 22), 20, true, false, kInk);
        p.setPen(Qt::NoPen); p.setBrush(kGreen);
        QPolygonF tri; tri << QPointF(24, 6) << QPointF(29, 13) << QPointF(19, 13);
        p.drawPolygon(tri);
        return true;
    }
    if (id == "xlFontShrink") {
        drawText(p, QStringLiteral("A"), QRectF(2, 9, 18, 19), 15, true, false, kInk);
        p.setPen(Qt::NoPen); p.setBrush(kOrange);
        QPolygonF tri; tri << QPointF(24, 15) << QPointF(29, 8) << QPointF(19, 8);
        p.drawPolygon(tri);
        return true;
    }
    if (id == "xlDate") {
        drawPen(p, kGreen, 1.7); p.setBrush(kPaper);
        p.drawRoundedRect(QRectF(5, 7, 22, 20), 2, 2);
        p.setPen(Qt::NoPen); p.setBrush(kGreen);
        p.drawRect(QRectF(5, 7, 22, 6));
        drawPen(p, kInk, 1.8);
        p.drawLine(QPointF(11, 4), QPointF(11, 9));
        p.drawLine(QPointF(21, 4), QPointF(21, 9));
        drawText(p, QStringLiteral("20"), QRectF(5, 13, 22, 14), 11, true, false, kInk);
        return true;
    }
    if (id == "xlZoom100") {
        drawPen(p, kGreen, 2.0); p.setBrush(kPaper);
        p.drawEllipse(QPointF(14, 14), 9, 9);
        p.drawLine(QPointF(20.5, 20.5), QPointF(27, 27));
        drawText(p, QStringLiteral("1:1"), QRectF(5, 5, 18, 18), 8, true, false, kGreen);
        return true;
    }
    return false;
}

class ExcelIconEngine : public QIconEngine {
public:
    ExcelIconEngine(QString id, QColor accent) : id_(std::move(id)), accent_(accent) {}
    void paint(QPainter *p, const QRect &rect, QIcon::Mode mode, QIcon::State) override {
        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        p->setRenderHint(QPainter::TextAntialiasing, true);
        if (mode == QIcon::Disabled) p->setOpacity(0.4);
        p->translate(rect.topLeft());
        p->scale(rect.width() / 32.0, rect.height() / 32.0);
        drawExcel(*p, id_, accent_);
        p->restore();
    }
    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override {
        QPixmap pm(size * 2);
        pm.setDevicePixelRatio(2.0);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        paint(&p, QRect(QPoint(0, 0), size), mode, state);
        return pm;
    }
    QIconEngine *clone() const override { return new ExcelIconEngine(id_, accent_); }
private:
    QString id_;
    QColor accent_;
};

} // namespace

void setExcelIconDarkTheme(bool dark) {
    loadPalette(dark);
    Simhi::Word::setIconDarkTheme(dark);
}

QIcon excelIcon(const QString &id, const QColor &accent) {
    if (id.startsWith(QStringLiteral("xl"))) {
        return QIcon(new ExcelIconEngine(id, accent));
    }
    return Simhi::Word::ribbonIcon(id, accent);
}

} // namespace Simhi::Excel
