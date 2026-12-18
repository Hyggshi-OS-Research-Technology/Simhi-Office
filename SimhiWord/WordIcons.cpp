#include "SimhiWord/WordIcons.h"
#include <QPainter>
#include <QPen>
#include <QPixmap>

namespace Simhi::Word {

QIcon ribbonIcon(const QString &id) {
    QPixmap pm(24, 24);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QColor ink(QStringLiteral("#323130"));
    const QColor blue(QStringLiteral("#2B579A"));
    const QColor accentRed(QStringLiteral("#C4314B"));
    const QColor yellow(QStringLiteral("#F7E043"));
    const QColor green(QStringLiteral("#107C41"));

    auto drawLetter = [&](const QString &ch, bool bold, bool italic, bool underline, bool strike) {
        QFont f(QStringLiteral("Serif"), 13);
        f.setBold(bold);
        f.setItalic(italic);
        f.setUnderline(underline);
        f.setStrikeOut(strike);
        p.setFont(f);
        p.setPen(ink);
        p.drawText(pm.rect(), Qt::AlignCenter, ch);
    };

    if (id == QLatin1String("wordBold")) {
        drawLetter(QStringLiteral("B"), true, false, false, false);
    } else if (id == QLatin1String("wordItalic")) {
        drawLetter(QStringLiteral("I"), false, true, false, false);
    } else if (id == QLatin1String("wordUnderline")) {
        drawLetter(QStringLiteral("U"), false, false, true, false);
    } else if (id == QLatin1String("wordStrike")) {
        drawLetter(QStringLiteral("S"), false, false, false, true);
    } else if (id == QLatin1String("wordColor")) {
        QFont f(QStringLiteral("Sans Serif"), 12, QFont::Bold);
        p.setFont(f);
        p.setPen(ink);
        p.drawText(QRect(0, 0, 24, 18), Qt::AlignCenter, QStringLiteral("A"));
        p.fillRect(4, 18, 16, 3, accentRed);
    } else if (id == QLatin1String("wordHighlight")) {
        QFont f(QStringLiteral("Sans Serif"), 10, QFont::Bold);
        p.setFont(f);
        p.setPen(ink);
        p.drawText(QRect(0, 1, 24, 16), Qt::AlignCenter, QStringLiteral("ab"));
        p.fillRect(3, 17, 18, 4, yellow);
    } else if (id == QLatin1String("wordUndo")) {
        p.setPen(QPen(blue, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawArc(5, 8, 14, 10, 0, 160 * 16);
        p.drawLine(5, 11, 5, 6);
        p.drawLine(5, 11, 10, 11);
    } else if (id == QLatin1String("wordRedo")) {
        p.setPen(QPen(blue, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawArc(5, 8, 14, 10, 20 * 16, 160 * 16);
        p.drawLine(19, 11, 19, 6);
        p.drawLine(19, 11, 14, 11);
    } else if (id.startsWith(QLatin1String("wordAlign"))) {
        p.setPen(QPen(ink, 1.8, Qt::SolidLine, Qt::RoundCap));
        const int ys[4] = {5, 10, 15, 20};
        const int ws[4] = {16, 11, 16, 13};
        for (int i = 0; i < 4; ++i) {
            int w = (id == QLatin1String("wordAlignJustify")) ? 16 : ws[i];
            int x = 4;
            if (id == QLatin1String("wordAlignCenter")) x = (24 - w) / 2;
            else if (id == QLatin1String("wordAlignRight")) x = 20 - w;
            p.drawLine(x, ys[i], x + w, ys[i]);
        }
    } else if (id == QLatin1String("wordBullets")) {
        p.setPen(Qt::NoPen);
        p.setBrush(blue);
        for (int y : {6, 12, 18}) p.drawEllipse(3, y - 1, 3, 3);
        p.setPen(QPen(ink, 1.8, Qt::SolidLine, Qt::RoundCap));
        for (int y : {6, 12, 18}) p.drawLine(9, y, 20, y);
    } else if (id == QLatin1String("wordNumbered")) {
        p.setPen(blue);
        QFont f(QStringLiteral("Sans Serif"), 7, QFont::Bold);
        p.setFont(f);
        p.drawText(2, 8, QStringLiteral("1"));
        p.drawText(2, 14, QStringLiteral("2"));
        p.drawText(2, 20, QStringLiteral("3"));
        p.setPen(QPen(ink, 1.8, Qt::SolidLine, Qt::RoundCap));
        for (int y : {6, 12, 18}) p.drawLine(9, y, 20, y);
    } else if (id == QLatin1String("wordInsertTable")) {
        p.setPen(QPen(blue, 1.4));
        p.drawRect(3, 4, 18, 16);
        p.drawLine(3, 9, 21, 9);
        p.drawLine(3, 15, 21, 15);
        p.drawLine(9, 4, 9, 20);
        p.drawLine(15, 4, 15, 20);
    } else if (id == QLatin1String("wordInsertImage")) {
        p.setPen(QPen(blue, 1.5));
        p.drawRect(3, 4, 18, 16);
        p.setBrush(green);
        p.setPen(Qt::NoPen);
        QPolygon poly;
        poly << QPoint(4, 19) << QPoint(10, 11) << QPoint(14, 15) << QPoint(17, 12) << QPoint(20, 19);
        p.drawPolygon(poly);
        p.setBrush(yellow);
        p.drawEllipse(14, 6, 4, 4);
    } else if (id == QLatin1String("wordInsertLink")) {
        p.setPen(QPen(blue, 1.8, Qt::SolidLine, Qt::RoundCap));
        p.drawRoundedRect(3, 9, 9, 6, 3, 3);
        p.drawRoundedRect(12, 9, 9, 6, 3, 3);
        p.drawLine(8, 12, 16, 12);
    } else if (id == QLatin1String("wordFind")) {
        p.setPen(QPen(blue, 1.8, Qt::SolidLine, Qt::RoundCap));
        p.drawEllipse(4, 4, 11, 11);
        p.drawLine(14, 14, 20, 20);
    } else if (id == QLatin1String("wordSpellCheck") || id == QLatin1String("wordSpellDialog")) {
        QFont f(QStringLiteral("Sans Serif"), 8, QFont::Bold);
        p.setFont(f);
        p.setPen(ink);
        p.drawText(QRect(2, 2, 20, 12), Qt::AlignCenter, QStringLiteral("ABC"));
        p.setPen(QPen(green, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawLine(6, 17, 10, 20);
        p.drawLine(10, 20, 18, 13);
    } else if (id == QLatin1String("wordPageBreak")) {
        p.setPen(QPen(ink, 1.4));
        p.drawRect(5, 3, 14, 7);
        p.drawRect(5, 14, 14, 7);
        p.setPen(QPen(blue, 1.5, Qt::DashLine));
        p.drawLine(3, 12, 21, 12);
    } else {
        return {};
    }

    return QIcon(pm);
}

} // namespace Simhi::Word
