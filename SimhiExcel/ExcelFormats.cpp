#include "SimhiExcel/ExcelFormats.h"
#include "Core/Zip.h"
#include "SimhiExcel/ExcelFormula.h"
#include <QMap>
#include <QStringDecoder>
#include <QXmlStreamReader>
#include <algorithm>

namespace Simhi::Excel {
namespace {

QString xmlEsc(const QString &s) {
    QString out;
    out.reserve(s.size() + 8);
    for (QChar ch : s) {
        switch (ch.unicode()) {
        case '&': out += QStringLiteral("&amp;"); break;
        case '<': out += QStringLiteral("&lt;"); break;
        case '>': out += QStringLiteral("&gt;"); break;
        case '"': out += QStringLiteral("&quot;"); break;
        case '\'': out += QStringLiteral("&apos;"); break;
        default: out += ch; break;
        }
    }
    return out;
}

bool isNumericValue(const Cell &cell) {
    return cell.error.isEmpty() &&
           (cell.value.metaType().id() == QMetaType::Double || cell.value.metaType().id() == QMetaType::Int);
}

QString sanitizeSheetName(const QString &name, int fallbackIndex) {
    QString n = name;
    for (QChar bad : QStringLiteral("[]:*?/\\")) n.replace(bad, QLatin1Char('_'));
    n = n.trimmed().left(31);
    return n.isEmpty() ? QStringLiteral("Sheet%1").arg(fallbackIndex + 1) : n;
}

QByteArray buildXlsxWorksheet(const Sheet &s) {
    QString xml = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<sheetData>");

    int maxRow = -1;
    QMap<int, QMap<int, const Cell *>> grid;
    for (auto it = s.cells.cbegin(); it != s.cells.cend(); ++it) {
        if (it->raw.isEmpty() && !it->value.isValid()) continue;
        grid[it.key().row][it.key().col] = &it.value();
        maxRow = std::max(maxRow, it.key().row);
    }

    for (auto rIt = grid.cbegin(); rIt != grid.cend(); ++rIt) {
        xml += QStringLiteral("<row r=\"%1\">").arg(rIt.key() + 1);
        for (auto cIt = rIt.value().cbegin(); cIt != rIt.value().cend(); ++cIt) {
            const Cell *cell = cIt.value();
            const QString ref = cellAddress(rIt.key(), cIt.key());
            if (cell->isFormula()) {
                const QString formula = cell->raw.mid(1);
                if (isNumericValue(*cell)) {
                    xml += QStringLiteral("<c r=\"%1\"><f>%2</f><v>%3</v></c>")
                               .arg(ref, xmlEsc(formula), QString::number(cell->value.toDouble(), 'g', 15));
                } else {
                    xml += QStringLiteral("<c r=\"%1\" t=\"str\"><f>%2</f><v>%3</v></c>")
                               .arg(ref, xmlEsc(formula), xmlEsc(formatCellValue(*cell)));
                }
            } else if (isNumericValue(*cell)) {
                xml += QStringLiteral("<c r=\"%1\"><v>%2</v></c>")
                           .arg(ref, QString::number(cell->value.toDouble(), 'g', 15));
            } else if (cell->value.metaType().id() == QMetaType::Bool) {
                xml += QStringLiteral("<c r=\"%1\" t=\"b\"><v>%2</v></c>")
                           .arg(ref, cell->value.toBool() ? QStringLiteral("1") : QStringLiteral("0"));
            } else {
                xml += QStringLiteral("<c r=\"%1\" t=\"inlineStr\"><is><t xml:space=\"preserve\">%2</t></is></c>")
                           .arg(ref, xmlEsc(cell->raw));
            }
        }
        xml += QStringLiteral("</row>");
    }
    xml += QStringLiteral("</sheetData>");
    if (!s.merges.isEmpty()) {
        xml += QStringLiteral("<mergeCells count=\"%1\">").arg(s.merges.size());
        for (const auto &m : s.merges) {
            xml += QStringLiteral("<mergeCell ref=\"%1\"/>").arg(rangeAddress(m));
        }
        xml += QStringLiteral("</mergeCells>");
    }
    xml += QStringLiteral("</worksheet>");
    return xml.toUtf8();
}

} // namespace

bool exportXlsx(const QList<Sheet> &sheets, QByteArray &out, QString &error) {
    if (sheets.isEmpty()) {
        error = QObject::tr("Không có trang tính để xuất.");
        return false;
    }

    QList<Simhi::ZipEntry> entries;

    // [Content_Types].xml
    QString ct = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
        "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>");
    for (int i = 0; i < sheets.size(); ++i) {
        ct += QStringLiteral("<Override PartName=\"/xl/worksheets/sheet%1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>")
                  .arg(i + 1);
    }
    ct += QStringLiteral("</Types>");
    entries.append({QStringLiteral("[Content_Types].xml"), ct.toUtf8()});

    // _rels/.rels
    entries.append({QStringLiteral("_rels/.rels"), QByteArray(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
        "</Relationships>")});

    // xl/workbook.xml
    QString wb = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
        "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
        "<sheets>");
    QString wbRels = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rIdStyles\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>");

    for (int i = 0; i < sheets.size(); ++i) {
        const QString sName = sanitizeSheetName(sheets[i].name, i);
        wb += QStringLiteral("<sheet name=\"%1\" sheetId=\"%2\" r:id=\"rId%2\"/>").arg(xmlEsc(sName)).arg(i + 1);
        wbRels += QStringLiteral("<Relationship Id=\"rId%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet%1.xml\"/>").arg(i + 1);
        entries.append({QStringLiteral("xl/worksheets/sheet%1.xml").arg(i + 1), buildXlsxWorksheet(sheets[i])});
    }
    wb += QStringLiteral("</sheets></workbook>");
    wbRels += QStringLiteral("</Relationships>");

    entries.append({QStringLiteral("xl/workbook.xml"), wb.toUtf8()});
    entries.append({QStringLiteral("xl/_rels/workbook.xml.rels"), wbRels.toUtf8()});

    // Minimal valid xl/styles.xml
    entries.append({QStringLiteral("xl/styles.xml"), QByteArray(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts>"
        "<fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill></fills>"
        "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
        "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
        "<cellXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/></cellXfs>"
        "</styleSheet>")});

    return Simhi::ZipArchive::write(entries, out, error);
}

bool exportOds(const QList<Sheet> &sheets, QByteArray &out, QString &error) {
    if (sheets.isEmpty()) {
        error = QObject::tr("Không có trang tính để xuất.");
        return false;
    }

    QString content = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<office:document-content "
        "xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" "
        "xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" "
        "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
        "office:version=\"1.2\">"
        "<office:body><office:spreadsheet>");

    for (int i = 0; i < sheets.size(); ++i) {
        const Sheet &s = sheets[i];
        content += QStringLiteral("<table:table table:name=\"%1\">").arg(xmlEsc(sanitizeSheetName(s.name, i)));
        int lastRow = -1, lastCol = -1;
        for (auto it = s.cells.cbegin(); it != s.cells.cend(); ++it) {
            if (it->raw.isEmpty() && !it->value.isValid()) continue;
            lastRow = std::max(lastRow, it.key().row);
            lastCol = std::max(lastCol, it.key().col);
        }
        for (int r = 0; r <= lastRow; ++r) {
            content += QStringLiteral("<table:table-row>");
            for (int c = 0; c <= lastCol; ++c) {
                const Cell *cell = s.findCell(r, c);
                if (!cell || (cell->raw.isEmpty() && !cell->value.isValid())) {
                    content += QStringLiteral("<table:table-cell/>");
                } else if (isNumericValue(*cell)) {
                    const QString numStr = QString::number(cell->value.toDouble(), 'g', 15);
                    content += QStringLiteral("<table:table-cell office:value-type=\"float\" office:value=\"%1\"><text:p>%2</text:p></table:table-cell>")
                                   .arg(numStr, xmlEsc(formatCellValue(*cell)));
                } else {
                    content += QStringLiteral("<table:table-cell office:value-type=\"string\"><text:p>%1</text:p></table:table-cell>")
                                   .arg(xmlEsc(formatCellValue(*cell)));
                }
            }
            content += QStringLiteral("</table:table-row>");
        }
        content += QStringLiteral("</table:table>");
    }
    content += QStringLiteral("</office:spreadsheet></office:body></office:document-content>");

    QList<Simhi::ZipEntry> entries;
    entries.append({QStringLiteral("mimetype"), QByteArray("application/vnd.oasis.opendocument.spreadsheet")});
    entries.append({QStringLiteral("content.xml"), content.toUtf8()});
    entries.append({QStringLiteral("META-INF/manifest.xml"), QByteArray(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\" manifest:version=\"1.2\">"
        "<manifest:file-entry manifest:full-path=\"/\" manifest:media-type=\"application/vnd.oasis.opendocument.spreadsheet\"/>"
        "<manifest:file-entry manifest:full-path=\"content.xml\" manifest:media-type=\"text/xml\"/>"
        "</manifest:manifest>")});

    return Simhi::ZipArchive::write(entries, out, error);
}

bool exportXlsXml(const QList<Sheet> &sheets, QByteArray &out, QString &error) {
    if (sheets.isEmpty()) {
        error = QObject::tr("Không có trang tính để xuất.");
        return false;
    }

    QString xml = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<?mso-application progid=\"Excel.Sheet\"?>\n"
        "<Workbook xmlns=\"urn:schemas-microsoft-com:office:spreadsheet\"\n"
        " xmlns:ss=\"urn:schemas-microsoft-com:office:spreadsheet\">\n");

    for (int i = 0; i < sheets.size(); ++i) {
        const Sheet &s = sheets[i];
        xml += QStringLiteral(" <Worksheet ss:Name=\"%1\">\n  <Table>\n").arg(xmlEsc(sanitizeSheetName(s.name, i)));
        int lastRow = -1, lastCol = -1;
        for (auto it = s.cells.cbegin(); it != s.cells.cend(); ++it) {
            if (it->raw.isEmpty() && !it->value.isValid()) continue;
            lastRow = std::max(lastRow, it.key().row);
            lastCol = std::max(lastCol, it.key().col);
        }
        for (int r = 0; r <= lastRow; ++r) {
            xml += QStringLiteral("   <Row>\n");
            for (int c = 0; c <= lastCol; ++c) {
                const Cell *cell = s.findCell(r, c);
                if (!cell || (cell->raw.isEmpty() && !cell->value.isValid())) {
                    xml += QStringLiteral("    <Cell/>\n");
                } else if (isNumericValue(*cell)) {
                    xml += QStringLiteral("    <Cell><Data ss:Type=\"Number\">%1</Data></Cell>\n")
                               .arg(QString::number(cell->value.toDouble(), 'g', 15));
                } else {
                    xml += QStringLiteral("    <Cell><Data ss:Type=\"String\">%1</Data></Cell>\n")
                               .arg(xmlEsc(formatCellValue(*cell)));
                }
            }
            xml += QStringLiteral("   </Row>\n");
        }
        xml += QStringLiteral("  </Table>\n </Worksheet>\n");
    }
    xml += QStringLiteral("</Workbook>\n");
    out = xml.toUtf8();
    return true;
}

QByteArray exportSheetToTsv(const Sheet &sheet, bool exportDisplayValues) {
    int lastRow = 0, lastCol = 0;
    for (auto it = sheet.cells.cbegin(); it != sheet.cells.cend(); ++it) {
        if (it->raw.isEmpty()) continue;
        lastRow = std::max(lastRow, it.key().row + 1);
        lastCol = std::max(lastCol, it.key().col + 1);
    }
    QStringList lines;
    lines.reserve(lastRow);
    for (int r = 0; r < lastRow; ++r) {
        QStringList cols;
        cols.reserve(lastCol);
        for (int c = 0; c < lastCol; ++c) {
            const Cell *cell = sheet.findCell(r, c);
            QString val;
            if (cell) val = exportDisplayValues ? formatCellValue(*cell) : cell->raw;
            val.replace(QLatin1Char('\t'), QLatin1Char(' '));
            val.replace(QLatin1Char('\n'), QLatin1Char(' '));
            cols << val;
        }
        lines << cols.join(QLatin1Char('\t'));
    }
    return lines.join(QLatin1Char('\n')).toUtf8();
}

bool importTsvToSheet(const QByteArray &data, Sheet &sheet, QString &error) {
    const QByteArray clean = data.startsWith("\xef\xbb\xbf") ? data.mid(3) : data;
    QStringDecoder decoder(QStringDecoder::Utf8);
    const QString text = decoder.decode(clean);
    if (decoder.hasError()) {
        error = QObject::tr("TSV phải sử dụng mã hóa UTF-8.");
        return false;
    }
    sheet.cells.clear();
    sheet.merges.clear();
    const QStringList lines = text.split(QLatin1Char('\n'));
    int maxCol = 0;
    for (int r = 0; r < lines.size(); ++r) {
        QString line = lines[r];
        if (line.endsWith(QLatin1Char('\r'))) line.chop(1);
        if (r == lines.size() - 1 && line.isEmpty()) continue;
        const QStringList cols = line.split(QLatin1Char('\t'));
        maxCol = std::max(maxCol, int(cols.size()));
        for (int c = 0; c < cols.size(); ++c) {
            if (!cols[c].isEmpty()) {
                Cell cell;
                cell.raw = cols[c];
                cell.value = parseLiteralValue(cell.raw);
                sheet.cells[{r, c}] = cell;
            }
        }
    }
    sheet.rowCount = std::max(kDefaultRows, int(lines.size()));
    sheet.colCount = std::max(kDefaultCols, maxCol);
    return true;
}

bool importXlsx(const QByteArray &data, QList<Sheet> &sheets, QString &error) {
    QHash<QString, QByteArray> entries;
    if (!Simhi::ZipArchive::read(data, entries, error)) return false;

    // 1. Shared strings table (optional)
    QStringList sharedStrings;
    if (entries.contains(QStringLiteral("xl/sharedStrings.xml"))) {
        QXmlStreamReader xr(entries.value(QStringLiteral("xl/sharedStrings.xml")));
        QString cur;
        bool inSi = false;
        while (!xr.atEnd()) {
            xr.readNext();
            if (xr.isStartElement() && xr.name() == QLatin1String("si")) { inSi = true; cur.clear(); }
            else if (xr.isStartElement() && inSi && xr.name() == QLatin1String("t")) cur += xr.readElementText();
            else if (xr.isEndElement() && xr.name() == QLatin1String("si")) { sharedStrings.append(cur); inSi = false; }
        }
    }

    // 2. Sheet names from xl/workbook.xml
    QStringList sheetNames;
    if (entries.contains(QStringLiteral("xl/workbook.xml"))) {
        QXmlStreamReader xr(entries.value(QStringLiteral("xl/workbook.xml")));
        while (!xr.atEnd()) {
            xr.readNext();
            if (xr.isStartElement() && xr.name() == QLatin1String("sheet")) {
                sheetNames.append(xr.attributes().value(QLatin1String("name")).toString());
            }
        }
    }

    // 3. Parse worksheets
    QList<Sheet> loaded;
    for (int i = 1; i <= 100; ++i) {
        const QString key = QStringLiteral("xl/worksheets/sheet%1.xml").arg(i);
        if (!entries.contains(key)) break;
        Sheet s;
        s.name = (i - 1 < sheetNames.size() && !sheetNames[i - 1].isEmpty())
                     ? sheetNames[i - 1]
                     : QStringLiteral("Sheet%1").arg(i);
        QXmlStreamReader xr(entries.value(key));
        int curR = 0, curC = 0;
        QString cellType, formulaText, valueText;
        bool inCell = false;
        while (!xr.atEnd()) {
            xr.readNext();
            if (xr.isStartElement() && xr.name() == QLatin1String("c")) {
                inCell = true;
                cellType = xr.attributes().value(QLatin1String("t")).toString();
                const QString ref = xr.attributes().value(QLatin1String("r")).toString();
                parseAddress(ref, curR, curC);
                formulaText.clear();
                valueText.clear();
            } else if (inCell && xr.isStartElement() && xr.name() == QLatin1String("f")) {
                formulaText = xr.readElementText();
            } else if (inCell && xr.isStartElement() && xr.name() == QLatin1String("v")) {
                valueText = xr.readElementText();
            } else if (inCell && xr.isStartElement() && xr.name() == QLatin1String("t")) {
                valueText += xr.readElementText();
            } else if (inCell && xr.isEndElement() && xr.name() == QLatin1String("c")) {
                Cell cell;
                if (!formulaText.isEmpty()) {
                    cell.raw = QLatin1Char('=') + formulaText;
                } else if (cellType == QLatin1String("s")) {
                    bool ok = false;
                    const int idx = valueText.toInt(&ok);
                    if (ok && idx >= 0 && idx < sharedStrings.size()) cell.raw = sharedStrings[idx];
                } else if (cellType == QLatin1String("b")) {
                    cell.raw = (valueText == QLatin1String("1")) ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
                } else {
                    cell.raw = valueText;
                }
                if (!cell.raw.isEmpty()) {
                    s.cells[{curR, curC}] = cell;
                    s.rowCount = std::max(s.rowCount, curR + 1);
                    s.colCount = std::max(s.colCount, curC + 1);
                }
                inCell = false;
            }
        }
        loaded.append(s);
    }

    if (loaded.isEmpty()) {
        error = QObject::tr("Tệp .xlsx không có trang tính hợp lệ.");
        return false;
    }
    recalculateWorkbook(loaded);
    sheets = std::move(loaded);
    return true;
}

} // namespace Simhi::Excel
