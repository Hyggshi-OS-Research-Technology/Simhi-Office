#pragma once
#include "SimhiExcel/ExcelTypes.h"
#include <QByteArray>
#include <QList>
#include <QString>

namespace Simhi::Excel {

bool encodeWorkbook(const QList<Sheet> &sheets, int activeSheet, QByteArray &out, QString &error);
bool decodeWorkbook(const QByteArray &data, QList<Sheet> &sheets, int &activeSheet, QString &error);

bool importCsvToSheet(const QByteArray &data, Sheet &sheet, QString &error);
QByteArray exportSheetToCsv(const Sheet &sheet, bool exportDisplayValues = true);

} // namespace Simhi::Excel
