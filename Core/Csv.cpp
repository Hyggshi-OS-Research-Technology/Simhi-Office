#include "Core/Csv.h"
namespace Simhi {
bool parseCsv(const QString &input, CsvRows &rows, QString &error) {
    rows.clear(); error.clear();
    QString text = input;
    if (text.startsWith(QChar(0xfeff))) text.remove(0, 1);
    if (text.isEmpty()) return true;
    QString field; QStringList row;
    bool quoted = false, closed = false, atStart = true, endedRow = false;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text.at(i); endedRow = false;
        if (quoted) {
            if (c == u'"') {
                if (i + 1 < text.size() && text.at(i + 1) == u'"') { field += u'"'; ++i; }
                else { quoted = false; closed = true; }
            } else field += c;
            continue;
        }
        if (c == u',' || c == u'\n' || c == u'\r') {
            row.append(field); field.clear(); atStart = true; closed = false;
            if (c != u',') {
                if (c == u'\r' && i + 1 < text.size() && text.at(i + 1) == u'\n') ++i;
                rows.append(row); row.clear(); endedRow = true;
            }
        } else if (c == u'"' && atStart && !closed) { quoted = true; atStart = false; }
        else if (c == u'"' || closed) { error = QStringLiteral("Dấu ngoặc kép CSV không hợp lệ."); rows.clear(); return false; }
        else { field += c; atStart = false; }
    }
    if (quoted) { error = QStringLiteral("Trường CSV chưa đóng dấu ngoặc kép."); rows.clear(); return false; }
    if (!endedRow) { row.append(field); rows.append(row); }
    return true;
}
QString writeCsv(const CsvRows &rows) {
    QStringList lines;
    for (const auto &row : rows) {
        QStringList fields;
        for (QString field : row) {
            if (field.contains(u'"') || field.contains(u',') || field.contains(u'\r') || field.contains(u'\n')) {
                field.replace(QStringLiteral("\""), QStringLiteral("\"\""));
                field = u'"' + field + u'"';
            }
            fields.append(field);
        }
        // A single empty cell must be quoted: otherwise the final empty row
        // is indistinguishable from a terminal line break (or an empty file).
        if (fields.size() == 1 && fields.first().isEmpty()) fields[0] = QStringLiteral("\"\"");
        lines.append(fields.join(u','));
    }
    return lines.join(QStringLiteral("\r\n"));
}
}
