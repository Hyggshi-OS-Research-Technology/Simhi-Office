#include "SimhiWord/WordImage.h"
#include <QPainter>
#include <QTransform>
#include <QtMath>

namespace Simhi::Word {

QImage rotateImage(const QImage &image, double degrees) {
    if (image.isNull()) return {};
    const QImage src = image.convertToFormat(QImage::Format_ARGB32);
    const double d = std::fmod(std::fmod(degrees, 360.0) + 360.0, 360.0);
    if (qFuzzyIsNull(d)) return src;
    // Exact quarter turns never resample.
    if (qFuzzyCompare(d, 90.0) || qFuzzyCompare(d, 180.0) || qFuzzyCompare(d, 270.0)) return src.transformed(QTransform().rotate(d), Qt::FastTransformation);
    return src.transformed(QTransform().rotate(d), Qt::SmoothTransformation);
}

QImage flipImage(const QImage &image, bool horizontal, bool vertical) {
    if (image.isNull()) return {};
    return image.convertToFormat(QImage::Format_ARGB32).mirrored(horizontal, vertical); // Qt 6.4 has no flipped()
}

QImage cropImage(const QImage &image, double left, double top, double right, double bottom) {
    if (image.isNull()) return {};
    const auto clamp = [](double v) { return qBound(0.0, v, 0.9); };
    left = clamp(left); top = clamp(top); right = clamp(right); bottom = clamp(bottom);
    if (left + right > 0.95) right = 0.95 - left;
    if (top + bottom > 0.95) bottom = 0.95 - top;
    const int x = qRound(image.width() * left), y = qRound(image.height() * top);
    const int w = qMax(1, image.width() - x - qRound(image.width() * right)), h = qMax(1, image.height() - y - qRound(image.height() * bottom));
    return image.copy(x, y, w, h).convertToFormat(QImage::Format_ARGB32);
}

QImage grayscaleImage(const QImage &image) {
    if (image.isNull()) return {};
    QImage out = image.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < out.height(); ++y) {
        auto *line = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < out.width(); ++x) { const int g = qGray(line[x]); line[x] = qRgba(g, g, g, qAlpha(line[x])); }
    }
    return out;
}

QImage invertImage(const QImage &image) {
    if (image.isNull()) return {};
    QImage out = image.convertToFormat(QImage::Format_ARGB32);
    out.invertPixels(QImage::InvertRgb);
    return out;
}

} // namespace Simhi::Word
