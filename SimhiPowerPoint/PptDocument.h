#pragma once
#include "SimhiPowerPoint/PptTypes.h"
#include <QByteArray>
#include <QPainter>
#include <QString>

namespace Simhi::Ppt {

bool encodePresentation(const Presentation &pres, QByteArray &out, QString &error);
bool decodePresentation(const QByteArray &data, Presentation &pres, QString &error);

// Export to Microsoft PowerPoint OOXML (.pptx)
bool exportPptx(const Presentation &pres, QByteArray &out, QString &error);

// Export to LibreOffice OpenDocument Presentation (.odp)
bool exportOdp(const Presentation &pres, QByteArray &out, QString &error);

// Export slides as individual PNG or JPG images into `dirPath`.
bool exportSlidesAsImages(const Presentation &pres, const QString &dirPath, const QString &format, QString &error);

// Render a slide into `target` rectangle using `painter`.
// If `animElapsedMs >= 0`, elements with animations animate in based on elapsed ms.
void renderSlide(QPainter &painter, const QRectF &target, const Slide &slide, const SlideTheme &theme,
                 int selectedIndex = -1, bool showGuides = false, int animElapsedMs = -1);

// Render a crisp thumbnail pixmap for the left slide strip.
QPixmap renderThumbnail(const Slide &slide, const SlideTheme &theme, const QSize &size, int slideNumber);

} // namespace Simhi::Ppt
