#include "SimhiWord/WordRuler.h"
#include <QPainter>
#include <QPaintEvent>

WordRuler::WordRuler(Qt::Orientation orientation, QWidget *parent)
    : QWidget(parent), orientation_(orientation) {
    if (orientation_ == Qt::Horizontal) {
        setFixedHeight(22);
    } else {
        setFixedWidth(22);
    }
}

void WordRuler::setMarginsPx(int startMarginPx, int endMarginPx) {
    startMarginPx_ = qMax(0, startMarginPx);
    endMarginPx_ = qMax(0, endMarginPx);
    update();
}

void WordRuler::setZoomPercent(int zoomPercent) {
    zoomPercent_ = qBound(50, zoomPercent, 250);
    update();
}

void WordRuler::setBaseDpi(double dpi) {
    baseDpi_ = qBound(48.0, dpi, 400.0);
    update();
}

void WordRuler::setDarkMode(bool dark) {
    darkMode_ = dark;
    update();
}

void WordRuler::paintEvent(QPaintEvent *event) {
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, false);

    const QColor marginBg = darkMode_ ? QColor("#334155") : QColor("#e5e7eb");
    const QColor activeBg = darkMode_ ? QColor("#1e293b") : QColor("#ffffff");
    const QColor tickColor = darkMode_ ? QColor("#94a3b8") : QColor("#64748b");
    const QColor borderColor = darkMode_ ? QColor("#475569") : QColor("#cbd5e1");

    const int span = (orientation_ == Qt::Horizontal) ? width() : height();
    const int activeStart = qMin(startMarginPx_, span);
    const int activeEnd = qMax(activeStart, span - endMarginPx_);

    p.fillRect(rect(), marginBg);
    if (orientation_ == Qt::Horizontal) {
        p.fillRect(QRect(activeStart, 2, activeEnd - activeStart, height() - 4), activeBg);
        p.setPen(borderColor);
        p.drawLine(0, height() - 1, width(), height() - 1);
    } else {
        p.fillRect(QRect(2, activeStart, width() - 4, activeEnd - activeStart), activeBg);
        p.setPen(borderColor);
        p.drawLine(width() - 1, 0, width() - 1, height());
    }

    // 1 cm ≈ 37.8 px at 96 dpi, scaled by zoomPercent_
    const double pxPerCm = baseDpi_ / 2.54 * (zoomPercent_ / 100.0);
    const double step = pxPerCm / 4.0;
    if (step < 4.0) return;

    QFont f = font();
    f.setPointSize(7);
    p.setFont(f);
    p.setPen(tickColor);

    int tickIndex = 0;
    for (double pos = activeStart; pos <= activeEnd; pos += step, ++tickIndex) {
        const int ipos = qRound(pos);
        const bool isMajor = (tickIndex % 4 == 0);
        const bool isHalf = (tickIndex % 2 == 0);
        const int tickLen = isMajor ? 8 : (isHalf ? 5 : 3);

        if (orientation_ == Qt::Horizontal) {
            p.drawLine(ipos, height() - 1, ipos, height() - 1 - tickLen);
            if (isMajor && tickIndex > 0) {
                p.drawText(ipos + 2, 11, QString::number(tickIndex / 4));
            }
        } else {
            p.drawLine(width() - 1, ipos, width() - 1 - tickLen, ipos);
            if (isMajor && tickIndex > 0) {
                p.drawText(3, ipos + 9, QString::number(tickIndex / 4));
            }
        }
    }
}
