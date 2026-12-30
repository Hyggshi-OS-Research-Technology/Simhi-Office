#include "SimhiPowerPoint/PptIcons.h"
#include "SimhiWord/WordIcons.h"
#include <QIconEngine>
#include <QPainter>
#include <QPen>
#include <QPolygonF>

namespace Simhi::Ppt {
namespace {

QColor kInk(0x3b, 0x3a, 0x39), kAccent(0xc4, 0x3e, 0x1c), kLightAccent(0xfa, 0xe2, 0xdb),
    kBlue(0x2b, 0x57, 0x9a), kGreen(0x21, 0x73, 0x46), kGray(0x8a, 0x88, 0x86),
    kPaper(0xff, 0xff, 0xff), kYellow(0xff, 0xb9, 0x00);

void loadPalette(bool dark) {
    if (dark) {
        kInk = QColor(0xe4, 0xe4, 0xe4);
        kAccent = QColor(0xf4, 0x7c, 0x5a);
        kLightAccent = QColor(0x4f, 0x26, 0x1c);
        kBlue = QColor(0x7f, 0xb2, 0xff);
        kGreen = QColor(0x4c, 0xc3, 0x8a);
        kGray = QColor(0x8a, 0x88, 0x86);
        kPaper = QColor(0x3a, 0x3f, 0x47);
    } else {
        kInk = QColor(0x3b, 0x3a, 0x39);
        kAccent = QColor(0xc4, 0x3e, 0x1c);
        kLightAccent = QColor(0xfa, 0xe2, 0xdb);
        kBlue = QColor(0x2b, 0x57, 0x9a);
        kGreen = QColor(0x21, 0x73, 0x46);
        kGray = QColor(0x8a, 0x88, 0x86);
        kPaper = QColor(0xff, 0xff, 0xff);
    }
}

void drawPen(QPainter &p, const QColor &c, double w = 1.8) {
    p.setPen(QPen(c, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
}

bool drawPpt(QPainter &p, const QString &id, const QColor &accent) {
    const QColor acc = accent.isValid() ? accent : kAccent;

    if (id == "ppNewSlide") {
        drawPen(p, kGray, 1.5); p.setBrush(kPaper);
        p.drawRoundedRect(QRectF(4, 6, 24, 18), 2, 2);
        p.setPen(Qt::NoPen); p.setBrush(kLightAccent);
        p.drawRect(QRectF(6, 9, 14, 4));
        drawPen(p, kGreen, 2.4);
        p.drawLine(QPointF(23, 18), QPointF(23, 28));
        p.drawLine(QPointF(18, 23), QPointF(28, 23));
        return true;
    }
    if (id == "ppDupSlide") {
        drawPen(p, kGray, 1.4); p.setBrush(kPaper);
        p.drawRoundedRect(QRectF(4, 5, 19, 14), 2, 2);
        drawPen(p, kAccent, 1.6); p.setBrush(kPaper);
        p.drawRoundedRect(QRectF(9, 12, 19, 14), 2, 2);
        return true;
    }
    if (id == "ppDelSlide") {
        drawPen(p, kGray, 1.5); p.setBrush(kPaper);
        p.drawRoundedRect(QRectF(4, 6, 24, 18), 2, 2);
        drawPen(p, QColor(0xd1, 0x34, 0x38), 2.4);
        p.drawLine(QPointF(19, 19), QPointF(27, 27));
        p.drawLine(QPointF(27, 19), QPointF(19, 27));
        return true;
    }
    if (id == "ppLayout") {
        drawPen(p, kAccent, 1.6); p.setBrush(kPaper);
        p.drawRoundedRect(QRectF(4, 6, 24, 20), 2, 2);
        p.setPen(Qt::NoPen); p.setBrush(kLightAccent);
        p.drawRect(QRectF(6, 8, 20, 5));
        p.drawRect(QRectF(6, 15, 9, 9));
        p.drawRect(QRectF(17, 15, 9, 9));
        return true;
    }
    if (id == "ppTextBox") {
        drawPen(p, kAccent, 1.6); p.setBrush(kPaper);
        p.drawRect(QRectF(5, 5, 22, 22));
        QFont f(QStringLiteral("Sans Serif")); f.setPixelSize(16); f.setBold(true);
        p.setFont(f); p.setPen(kInk);
        p.drawText(QRectF(5, 5, 22, 22), Qt::AlignCenter, QStringLiteral("A"));
        return true;
    }
    if (id == "ppRect") {
        drawPen(p, kAccent, 1.8); p.setBrush(kLightAccent);
        p.drawRect(QRectF(5, 8, 22, 16));
        return true;
    }
    if (id == "ppRounded") {
        drawPen(p, kAccent, 1.8); p.setBrush(kLightAccent);
        p.drawRoundedRect(QRectF(5, 8, 22, 16), 5, 5);
        return true;
    }
    if (id == "ppEllipse") {
        drawPen(p, kBlue, 1.8); p.setBrush(QColor(kBlue.red(), kBlue.green(), kBlue.blue(), 45));
        p.drawEllipse(QRectF(5, 7, 22, 18));
        return true;
    }
    if (id == "ppTriangle") {
        drawPen(p, kGreen, 1.8); p.setBrush(QColor(kGreen.red(), kGreen.green(), kGreen.blue(), 45));
        QPolygonF tri; tri << QPointF(16, 6) << QPointF(27, 26) << QPointF(5, 26);
        p.drawPolygon(tri);
        return true;
    }
    if (id == "ppLine") {
        drawPen(p, kInk, 2.4);
        p.drawLine(QPointF(5, 26), QPointF(27, 6));
        return true;
    }
    if (id == "ppPicture") {
        drawPen(p, kBlue, 1.7); p.setBrush(kPaper);
        p.drawRoundedRect(QRectF(4, 6, 24, 20), 2, 2);
        p.setPen(Qt::NoPen); p.setBrush(kGreen);
        QPolygonF m; m << QPointF(6, 24) << QPointF(13, 15) << QPointF(18, 20) << QPointF(22, 16) << QPointF(26, 24);
        p.drawPolygon(m);
        p.setBrush(kYellow);
        p.drawEllipse(QPointF(21, 11), 2.5, 2.5);
        return true;
    }
    if (id == "ppTheme") {
        p.setPen(Qt::NoPen);
        p.setBrush(kAccent); p.drawRoundedRect(QRectF(4, 5, 11, 10), 2, 2);
        p.setBrush(kBlue);   p.drawRoundedRect(QRectF(17, 5, 11, 10), 2, 2);
        p.setBrush(kGreen);  p.drawRoundedRect(QRectF(4, 17, 11, 10), 2, 2);
        p.setBrush(kYellow); p.drawRoundedRect(QRectF(17, 17, 11, 10), 2, 2);
        return true;
    }
    if (id == "ppBgColor") {
        drawPen(p, kInk, 1.6); p.setBrush(acc);
        p.drawRoundedRect(QRectF(5, 6, 22, 16), 2, 2);
        p.setPen(Qt::NoPen); p.setBrush(acc);
        p.drawRect(QRectF(4, 24, 24, 4));
        return true;
    }
    if (id == "ppAspect") {
        drawPen(p, kAccent, 1.8); p.setBrush(kLightAccent);
        p.drawRect(QRectF(3, 9, 26, 14));
        QFont f(QStringLiteral("Sans Serif")); f.setPixelSize(8); f.setBold(true);
        p.setFont(f); p.setPen(kAccent);
        p.drawText(QRectF(3, 9, 26, 14), Qt::AlignCenter, QStringLiteral("16:9"));
        return true;
    }
    if (id == "ppTransition") {
        drawPen(p, kGray, 1.5); p.setBrush(kPaper);
        p.drawRect(QRectF(4, 7, 14, 18));
        drawPen(p, kAccent, 1.8); p.setBrush(kLightAccent);
        p.drawRect(QRectF(14, 7, 14, 18));
        p.drawLine(QPointF(9, 16), QPointF(21, 16));
        p.drawLine(QPointF(18, 12), QPointF(22, 16));
        p.drawLine(QPointF(18, 20), QPointF(22, 16));
        return true;
    }
    if (id == "ppPlay") {
        p.setPen(Qt::NoPen); p.setBrush(kAccent);
        QPolygonF tri; tri << QPointF(8, 5) << QPointF(27, 16) << QPointF(8, 27);
        p.drawPolygon(tri);
        return true;
    }
    if (id == "ppPlayCur") {
        drawPen(p, kGray, 1.5); p.setBrush(kPaper);
        p.drawRoundedRect(QRectF(3, 5, 22, 18), 2, 2);
        p.setPen(Qt::NoPen); p.setBrush(kAccent);
        QPolygonF tri; tri << QPointF(12, 9) << QPointF(22, 14) << QPointF(12, 19);
        p.drawPolygon(tri);
        return true;
    }
    if (id == "ppNotes") {
        drawPen(p, kAccent, 1.6); p.setBrush(kPaper);
        p.drawRoundedRect(QRectF(5, 5, 22, 22), 2, 2);
        drawPen(p, kInk, 1.5);
        p.drawLine(QPointF(9, 11), QPointF(23, 11));
        p.drawLine(QPointF(9, 16), QPointF(23, 16));
        p.drawLine(QPointF(9, 21), QPointF(18, 21));
        return true;
    }
    if (id == "ppGrid") {
        drawPen(p, kAccent, 1.4);
        p.drawRect(QRectF(5, 5, 22, 22));
        p.drawLine(QPointF(5, 12), QPointF(27, 12));
        p.drawLine(QPointF(5, 20), QPointF(27, 20));
        p.drawLine(QPointF(12, 5), QPointF(12, 27));
        p.drawLine(QPointF(20, 5), QPointF(20, 27));
        return true;
    }
    if (id == "ppPdf") {
        drawPen(p, QColor(0xc4, 0x31, 0x4b), 1.7); p.setBrush(kPaper);
        p.drawRoundedRect(QRectF(6, 4, 20, 24), 2, 2);
        QFont f(QStringLiteral("Sans Serif")); f.setPixelSize(8); f.setBold(true);
        p.setFont(f); p.setPen(QColor(0xc4, 0x31, 0x4b));
        p.drawText(QRectF(6, 10, 20, 14), Qt::AlignCenter, QStringLiteral("PDF"));
        return true;
    }
    if (id == "ppPptx") {
        drawPen(p, kAccent, 1.7); p.setBrush(kPaper);
        p.drawRoundedRect(QRectF(6, 4, 20, 24), 2, 2);
        QFont f(QStringLiteral("Sans Serif")); f.setPixelSize(7); f.setBold(true);
        p.setFont(f); p.setPen(kAccent);
        p.drawText(QRectF(6, 10, 20, 14), Qt::AlignCenter, QStringLiteral("PPTX"));
        return true;
    }
    if (id == "ppBringFront") {
        drawPen(p, kGray, 1.4); p.setBrush(kPaper); p.drawRect(QRectF(5, 5, 15, 15));
        drawPen(p, kAccent, 1.8); p.setBrush(kLightAccent); p.drawRect(QRectF(12, 12, 15, 15));
        return true;
    }
    if (id == "ppSendBack") {
        drawPen(p, kAccent, 1.8); p.setBrush(kLightAccent); p.drawRect(QRectF(5, 5, 15, 15));
        drawPen(p, kGray, 1.4); p.setBrush(kPaper); p.drawRect(QRectF(12, 12, 15, 15));
        return true;
    }
    return false;
}

class PptIconEngine : public QIconEngine {
public:
    PptIconEngine(QString id, QColor accent) : id_(std::move(id)), accent_(accent) {}
    void paint(QPainter *p, const QRect &rect, QIcon::Mode mode, QIcon::State) override {
        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        p->setRenderHint(QPainter::TextAntialiasing, true);
        if (mode == QIcon::Disabled) p->setOpacity(0.4);
        p->translate(rect.topLeft());
        p->scale(rect.width() / 32.0, rect.height() / 32.0);
        drawPpt(*p, id_, accent_);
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
    QIconEngine *clone() const override { return new PptIconEngine(id_, accent_); }
private:
    QString id_;
    QColor accent_;
};

} // namespace

void setPptIconDarkTheme(bool dark) {
    loadPalette(dark);
    Simhi::Word::setIconDarkTheme(dark);
}

QIcon pptIcon(const QString &id, const QColor &accent) {
    if (id.startsWith(QStringLiteral("pp"))) return QIcon(new PptIconEngine(id, accent));
    return Simhi::Word::ribbonIcon(id, accent);
}

} // namespace Simhi::Ppt
