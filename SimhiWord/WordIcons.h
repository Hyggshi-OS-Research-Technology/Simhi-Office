#pragma once
#include <QIcon>
#include <QString>

namespace Simhi::Word {

// Generates crisp Microsoft Office-style vector icons using QPainter (no external assets needed).
QIcon ribbonIcon(const QString &id);

} // namespace Simhi::Word
