#pragma once
#include <QColor>
#include <QIcon>
#include <QString>

namespace Simhi::Ppt {

QIcon pptIcon(const QString &id, const QColor &accent = QColor());
void setPptIconDarkTheme(bool dark);

} // namespace Simhi::Ppt
