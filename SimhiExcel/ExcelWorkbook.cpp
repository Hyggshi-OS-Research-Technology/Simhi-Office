#include "SimhiExcel/ExcelWorkbook.h"
#include "Core/Csv.h"
#include "SimhiExcel/ExcelFormula.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringDecoder>
#include <algorithm>

namespace Simhi::Excel {
namespace {

QJsonObject encodeBorders(const CellBorders &b) {
    QJsonObject o;
    if (b.top) o["t"] = true;
    if (b.bottom) o["b"] = true;
    if (b.left) o["l"] = true;
    if (b.right) o["r"] = true;
    if (b.color.isValid() && b.color != QColor(Qt::black)) o["c"] = b.color.name();
    if (b.width != 1) o["w"] = b.width;
    return o;
}

CellBorders decodeBorders(const QJsonObject &o) {
    CellBorders b;
    b.top = o["t"].toBool();
    b.bottom = o["b"].toBool();
    b.left = o["l"].toBool();
    b.right = o["r"].toBool();
    if (o.contains("c")) b.color = QColor(o["c"].toString());
    if (o.contains("w")) b.width = o["w"].toInt(1);
    return b;
}

QJsonObject encodeFormat(const CellFormat &f) {
    QJsonObject o;
    if (!f.fontFamily.isEmpty()) o["ff"] = f.fontFamily;
    if (f.fontSize != 10) o["fs"] = f.fontSize;
    if (f.bold) o["b"] = true;
    if (f.italic) o["i"] = true;
    if (f.underline) o["u"] = true;
    if (f.strikethrough) o["s"] = true;
    if (f.textColor.isValid()) o["tc"] = f.textColor.name();
    if (f.bgColor.isValid()) o["bg"] = f.bgColor.name();
    if (f.hAlign != HAlign::General) o["ha"] = int(f.hAlign);
    if (f.vAlign != VAlign::Middle) o["va"] = int(f.vAlign);
    if (f.wrapText) o["wrap"] = true;
    if (f.numFormat != NumberFormat::General) o["nf"] = int(f.numFormat);
    if (f.decimals != 2) o["dec"] = f.decimals;
    if (!f.useThousands) o["th"] = false;
    if (f.currencySymbol != QStringLiteral("₫")) o["cur"] = f.currencySymbol;
    if (f.borders.any()) o["bd"] = encodeBorders(f.borders);
    return o;
}

CellFormat decodeFormat(const QJsonObject &o) {
    CellFormat f;
    f.fontFamily = o["ff"].toString();
    f.fontSize = o["fs"].toInt(10);
    f.bold = o["b"].toBool();
    f.italic = o["i"].toBool();
    f.underline = o["u"].toBool();
    f.strikethrough = o["s"].toBool();
    if (o.contains("tc")) f.textColor = QColor(o["tc"].toString());
    if (o.contains("bg")) f.bgColor = QColor(o["bg"].toString());
    f.hAlign = static_cast<HAlign>(o["ha"].toInt(int(HAlign::General)));
    f.vAlign = static_cast<VAlign>(o["va"].toInt(int(VAlign::Middle)));
    f.wrapText = o["wrap"].toBool();
    f.numFormat = static_cast<NumberFormat>(o["nf"].toInt(int(NumberFormat::General)));
    f.decimals = o["dec"].toInt(2);
    f.useThousands = o.contains("th") ? o["th"].toBool(true) : true;
    if (o.contains("cur")) f.currencySymbol = o["cur"].toString();
    if (o.contains("bd")) f.borders = decodeBorders(o["bd"].toObject());
    return f;
}

} // namespace

bool encodeWorkbook(const QList<Sheet> &sheets, int activeSheet, QByteArray &out, QString &error) {
    Q_UNUSED(error);
    QJsonObject root;
    root["format"] = QStringLiteral("simhiexcel");
    root["version"] = 1;
    root["activeSheet"] = std::clamp(activeSheet, 0, std::max(0, int(sheets.size()) - 1));

    QJsonArray sheetArr;
    for (const auto &s : sheets) {
        QJsonObject so;
        so["name"] = s.name;
        so["rows"] = s.rowCount;
        so["cols"] = s.colCount;
        if (s.freezeRows > 0) so["freezeRows"] = s.freezeRows;
        if (s.freezeCols > 0) so["freezeCols"] = s.freezeCols;
        if (!s.showGridlines) so["grid"] = false;
        if (!s.showHeadings) so["head"] = false;
        if (s.tabColor.isValid()) so["tabColor"] = s.tabColor.name();

        QJsonObject page;
        page["paper"] = s.pageSettings.paperSize;
        page["landscape"] = s.pageSettings.landscape;
        page["margin"] = s.pageSettings.marginMm;
        page["gridPrint"] = s.pageSettings.showGridlinesOnPrint;
        so["page"] = page;

        QJsonObject cw;
        for (auto it = s.colWidths.cbegin(); it != s.colWidths.cend(); ++it)
            cw[QString::number(it.key())] = it.value();
        if (!cw.isEmpty()) so["colWidths"] = cw;

        QJsonObject rh;
        for (auto it = s.rowHeights.cbegin(); it != s.rowHeights.cend(); ++it)
            rh[QString::number(it.key())] = it.value();
        if (!rh.isEmpty()) so["rowHeights"] = rh;

        QJsonArray merges;
        for (const auto &m : s.merges) {
            merges.append(QJsonArray{m.r1, m.c1, m.r2, m.c2});
        }
        if (!merges.isEmpty()) so["merges"] = merges;

        QJsonObject cellsObj;
        for (auto it = s.cells.cbegin(); it != s.cells.cend(); ++it) {
            if (it->isEmpty()) continue;
            QJsonObject co;
            if (!it->raw.isEmpty()) co["v"] = it->raw;
            if (!it->comment.isEmpty()) co["n"] = it->comment;
            if (!it->format.isDefault()) co["f"] = encodeFormat(it->format);
            cellsObj[cellAddress(it.key().row, it.key().col)] = co;
        }
        so["cells"] = cellsObj;
        sheetArr.append(so);
    }
    root["sheets"] = sheetArr;
    out = QJsonDocument(root).toJson(QJsonDocument::Compact);
    return true;
}

bool decodeWorkbook(const QByteArray &data, QList<Sheet> &sheets, int &activeSheet, QString &error) {
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        error = QObject::tr("Tệp .simhiexcel không hợp lệ: %1").arg(pe.errorString());
        return false;
    }
    const QJsonObject root = doc.object();
    if (root["format"].toString() != QStringLiteral("simhiexcel")) {
        error = QObject::tr("Định dạng tệp bảng tính không được nhận dạng.");
        return false;
    }
    const QJsonArray sheetArr = root["sheets"].toArray();
    if (sheetArr.isEmpty()) {
        error = QObject::tr("Tệp bảng tính không có trang tính nào.");
        return false;
    }

    QList<Sheet> loaded;
    for (const auto &sv : sheetArr) {
        const QJsonObject so = sv.toObject();
        Sheet s;
        s.name = so["name"].toString(QStringLiteral("Sheet1"));
        s.rowCount = std::clamp(so["rows"].toInt(kDefaultRows), kDefaultRows, kMaxRows);
        s.colCount = std::clamp(so["cols"].toInt(kDefaultCols), kDefaultCols, kMaxCols);
        s.freezeRows = so["freezeRows"].toInt(0);
        s.freezeCols = so["freezeCols"].toInt(0);
        s.showGridlines = so.contains("grid") ? so["grid"].toBool(true) : true;
        s.showHeadings = so.contains("head") ? so["head"].toBool(true) : true;
        if (so.contains("tabColor")) s.tabColor = QColor(so["tabColor"].toString());

        if (so.contains("page")) {
            const QJsonObject page = so["page"].toObject();
            s.pageSettings.paperSize = page["paper"].toString(QStringLiteral("A4"));
            s.pageSettings.landscape = page["landscape"].toBool(false);
            s.pageSettings.marginMm = page["margin"].toInt(12);
            s.pageSettings.showGridlinesOnPrint = page.contains("gridPrint") ? page["gridPrint"].toBool(true) : true;
        }

        const QJsonObject cw = so["colWidths"].toObject();
        for (auto it = cw.constBegin(); it != cw.constEnd(); ++it)
            s.colWidths[it.key().toInt()] = it.value().toInt(kDefaultColWidth);
        const QJsonObject rh = so["rowHeights"].toObject();
        for (auto it = rh.constBegin(); it != rh.constEnd(); ++it)
            s.rowHeights[it.key().toInt()] = it.value().toInt(kDefaultRowHeight);

        for (const auto &mv : so["merges"].toArray()) {
            const QJsonArray a = mv.toArray();
            if (a.size() == 4) s.merges.append(CellRange{a[0].toInt(), a[1].toInt(), a[2].toInt(), a[3].toInt()}.normalized());
        }

        const QJsonObject cellsObj = so["cells"].toObject();
        for (auto it = cellsObj.constBegin(); it != cellsObj.constEnd(); ++it) {
            int r = 0, c = 0;
            if (!parseAddress(it.key(), r, c)) continue;
            const QJsonObject co = it.value().toObject();
            Cell cell;
            cell.raw = co["v"].toString();
            cell.comment = co["n"].toString();
            if (co.contains("f")) cell.format = decodeFormat(co["f"].toObject());
            s.cells[{r, c}] = cell;
            s.rowCount = std::max(s.rowCount, r + 1);
            s.colCount = std::max(s.colCount, c + 1);
        }
        loaded.append(s);
    }

    recalculateWorkbook(loaded);
    sheets = std::move(loaded);
    activeSheet = std::clamp(root["activeSheet"].toInt(0), 0, int(sheets.size()) - 1);
    return true;
}

bool importCsvToSheet(const QByteArray &data, Sheet &sheet, QString &error) {
    const QByteArray clean = data.startsWith("\xef\xbb\xbf") ? data.mid(3) : data;
    QStringDecoder decoder(QStringDecoder::Utf8);
    const QString text = decoder.decode(clean);
    if (decoder.hasError()) {
        error = QObject::tr("CSV phải sử dụng mã hóa UTF-8.");
        return false;
    }
    Simhi::CsvRows rows;
    if (!Simhi::parseCsv(text, rows, error)) return false;
    int maxCol = 0;
    for (const auto &r : rows) maxCol = std::max(maxCol, int(r.size()));
    if (rows.size() > kMaxRows || maxCol > kMaxCols) {
        error = QObject::tr("CSV vượt giới hạn 10.000 hàng hoặc 256 cột.");
        return false;
    }
    sheet.cells.clear();
    sheet.merges.clear();
    sheet.rowCount = std::max(kDefaultRows, int(rows.size()));
    sheet.colCount = std::max(kDefaultCols, maxCol);
    for (int r = 0; r < rows.size(); ++r) {
        for (int c = 0; c < rows[r].size(); ++c) {
            if (!rows[r][c].isEmpty()) {
                Cell cell;
                cell.raw = rows[r][c];
                cell.value = parseLiteralValue(cell.raw);
                sheet.cells[{r, c}] = cell;
            }
        }
    }
    return true;
}

QByteArray exportSheetToCsv(const Sheet &sheet, bool exportDisplayValues) {
    int lastRow = 0;
    int lastCol = 0;
    for (auto it = sheet.cells.cbegin(); it != sheet.cells.cend(); ++it) {
        if (it->raw.isEmpty()) continue;
        lastRow = std::max(lastRow, it.key().row + 1);
        lastCol = std::max(lastCol, it.key().col + 1);
    }
    Simhi::CsvRows rows;
    rows.reserve(lastRow);
    for (int r = 0; r < lastRow; ++r) {
        int width = 1;
        for (int c = 0; c < lastCol; ++c) {
            if (const Cell *cell = sheet.findCell(r, c); cell && !cell->raw.isEmpty())
                width = std::max(width, c + 1);
        }
        QStringList row;
        row.reserve(width);
        for (int c = 0; c < width; ++c) {
            const Cell *cell = sheet.findCell(r, c);
            if (!cell) row << QString();
            else if (exportDisplayValues) row << formatCellValue(*cell);
            else row << cell->raw;
        }
        rows.append(row);
    }
    return Simhi::writeCsv(rows).toUtf8();
}

} // namespace Simhi::Excel
