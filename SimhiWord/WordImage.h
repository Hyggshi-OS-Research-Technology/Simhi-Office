#pragma once
#include <QImage>

namespace Simhi::Word {

// Pixel transforms behind the picture tools. All keep transparency; an empty or null input gives a null image.
QImage rotateImage(const QImage &image, double degrees);              // clockwise, any angle; the canvas grows to hold the result
QImage flipImage(const QImage &image, bool horizontal, bool vertical);
QImage cropImage(const QImage &image, double left, double top, double right, double bottom); // each side as a fraction 0..0.9 of the size
QImage grayscaleImage(const QImage &image);
QImage invertImage(const QImage &image);

} // namespace Simhi::Word
