#pragma once
#include "SimhiExcel/ExcelTypes.h"
#include <QByteArray>
#include <QList>
#include <QString>

namespace Simhi::Excel {

// Export workbook to Microsoft Excel OOXML (.xlsx)
bool exportXlsx(const QList<Sheet> &sheets, QByteArray &out, QString &error);
// Export workbook to LibreOffice OpenDocument Spreadsheet (.ods)
bool exportOds(const QList<Sheet> &sheets, QByteArray &out, QString &error);
// Export workbook to legacy Excel SpreadsheetML 2003 (.xls)
bool exportXlsXml(const QList<Sheet> &sheets, QByteArray &out, QString &error);
// Export single sheet to Tab-Separated Values UTF-8 (.tsv)
QByteArray exportSheetToTsv(const Sheet &sheet, bool exportDisplayValues = true);

// Import helpers
bool importXlsx(const QByteArray &data, QList<Sheet> &sheets, QString &error);
bool importTsvToSheet(const QByteArray &data, Sheet &sheet, QString &error);

} // namespace Simhi::Excel
