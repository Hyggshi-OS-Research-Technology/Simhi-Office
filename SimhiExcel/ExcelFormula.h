#pragma once
#include "SimhiExcel/ExcelTypes.h"
#include <QList>
#include <QString>

namespace Simhi::Excel {

struct FunctionInfo {
    QString name;
    QString category;
    QString signature;
    QString description;
};

// List of built-in functions for the Insert Function (fx) dialog and autocomplete.
const QList<FunctionInfo> &builtinFunctions();

// Evaluate a single cell's formula (or parse literal if not a formula) within the workbook context.
void recalculateWorkbook(QList<Sheet> &sheets);
void recalculateSheet(QList<Sheet> &sheets, int sheetIndex);

// Adjust relative cell references when copying/moving a formula by (dr, dc).
QString shiftFormulaReferences(const QString &formula, int dr, int dc);

} // namespace Simhi::Excel
