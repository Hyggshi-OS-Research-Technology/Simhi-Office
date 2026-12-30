#pragma once
#include <QColor>
#include <QIcon>
#include <QString>

namespace Simhi::Excel {

QIcon excelIcon(const QString &id, const QColor &accent = QColor());
void setExcelIconDarkTheme(bool dark);

} // namespace Simhi::Excel
