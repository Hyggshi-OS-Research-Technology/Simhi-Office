#pragma once
#include <QColor>
#include <QIcon>
#include <QString>

namespace Simhi::Word {

// Office-style vector icons drawn with QPainter on a 32-unit grid (no external assets).
// Returns a null icon for unknown ids. `accent` recolours the colour bar of the font colour and
// highlight buttons.
QIcon ribbonIcon(const QString &id, const QColor &accent = QColor());

} // namespace Simhi::Word
