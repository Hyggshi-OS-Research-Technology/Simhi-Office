#pragma once
#include <QString>
#include <QList>
#include <QStringList>
namespace Simhi {
using CsvRows = QList<QStringList>;
// RFC 4180-style CSV, including quoted newlines. Rejects malformed quotes.
bool parseCsv(const QString &text, CsvRows &rows, QString &error);
QString writeCsv(const CsvRows &rows);
}
