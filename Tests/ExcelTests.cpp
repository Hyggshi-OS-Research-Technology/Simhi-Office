#include "SimhiExcel/ExcelFormula.h"
#include "SimhiExcel/ExcelFormats.h"
#include "SimhiExcel/ExcelTypes.h"
#include "SimhiExcel/ExcelWorkbook.h"
#include "SimhiExcel/SheetWindow.h"
#include <QtTest/QtTest>
#include <cmath>

using namespace Simhi::Excel;

class ExcelTests : public QObject {
    Q_OBJECT
private slots:
    void addressHelpers() {
        QCOMPARE(colToName(0), QStringLiteral("A"));
        QCOMPARE(colToName(25), QStringLiteral("Z"));
        QCOMPARE(colToName(26), QStringLiteral("AA"));
        QCOMPARE(colToName(27), QStringLiteral("AB"));
        QCOMPARE(nameToCol("A"), 0);
        QCOMPARE(nameToCol("Z"), 25);
        QCOMPARE(nameToCol("AA"), 26);

        int r = -1, c = -1;
        QVERIFY(parseAddress("$B$12", r, c));
        QCOMPARE(r, 11);
        QCOMPARE(c, 1);
        QCOMPARE(cellAddress(r, c), QStringLiteral("B12"));
        QCOMPARE(cellAddress(r, c, true, true), QStringLiteral("$B$12"));

        CellRange rng;
        QVERIFY(parseRange("A1:C5", rng));
        QCOMPARE(rng.r1, 0);
        QCOMPARE(rng.c1, 0);
        QCOMPARE(rng.r2, 4);
        QCOMPARE(rng.c2, 2);
        QCOMPARE(rangeAddress(rng), QStringLiteral("A1:C5"));
    }

    void formulaArithmeticAndPrecedence() {
        Sheet s;
        s.name = QStringLiteral("Sheet1");
        s.cells[{0, 0}].raw = QStringLiteral("=2+3*4");
        s.cells[{0, 1}].raw = QStringLiteral("=(2+3)*4");
        s.cells[{0, 2}].raw = QStringLiteral("=2^3+1");
        s.cells[{0, 3}].raw = QStringLiteral("=10/0");
        s.cells[{0, 4}].raw = QStringLiteral("=50%");
        QList<Sheet> sheets{s};
        recalculateWorkbook(sheets);

        QCOMPARE(sheets[0].cells[CellPos(0, 0)].value.toDouble(), 14.0);
        QCOMPARE(sheets[0].cells[CellPos(0, 1)].value.toDouble(), 20.0);
        QCOMPARE(sheets[0].cells[CellPos(0, 2)].value.toDouble(), 9.0);
        QCOMPARE(sheets[0].cells[CellPos(0, 3)].error, QStringLiteral("#DIV/0!"));
        QCOMPARE(sheets[0].cells[CellPos(0, 4)].value.toDouble(), 0.5);
    }

    void formulaFunctionsAndCrossSheet() {
        Sheet s1, s2;
        s1.name = QStringLiteral("Data");
        s1.cells[{0, 0}].raw = QStringLiteral("10");
        s1.cells[{1, 0}].raw = QStringLiteral("20");
        s1.cells[{2, 0}].raw = QStringLiteral("30");
        s1.cells[{3, 0}].raw = QStringLiteral("=SUM(A1:A3)");
        s1.cells[{4, 0}].raw = QStringLiteral("=AVERAGE(A1:A3)");
        s1.cells[{5, 0}].raw = QStringLiteral("=MIN(A1:A3)");
        s1.cells[{6, 0}].raw = QStringLiteral("=MAX(A1:A3)");
        s1.cells[{7, 0}].raw = QStringLiteral("=COUNT(A1:A3)");
        s1.cells[{8, 0}].raw = QStringLiteral("=IF(A4>50,\"Cao\",\"Thấp\")");
        s1.cells[{9, 0}].raw = QStringLiteral("=IFERROR(1/0,99)");
        s1.cells[{10, 0}].raw = QStringLiteral("=CONCAT(\"Simhi\",\"-\",\"Excel\")");
        s1.cells[{11, 0}].raw = QStringLiteral("=ROUND(3.14159,2)");

        s2.name = QStringLiteral("Summary");
        s2.cells[{0, 0}].raw = QStringLiteral("=Data!A4*2");

        QList<Sheet> sheets{s1, s2};
        recalculateWorkbook(sheets);

        QCOMPARE(sheets[0].cells[CellPos(3, 0)].value.toDouble(), 60.0);
        QCOMPARE(sheets[0].cells[CellPos(4, 0)].value.toDouble(), 20.0);
        QCOMPARE(sheets[0].cells[CellPos(5, 0)].value.toDouble(), 10.0);
        QCOMPARE(sheets[0].cells[CellPos(6, 0)].value.toDouble(), 30.0);
        QCOMPARE(sheets[0].cells[CellPos(7, 0)].value.toDouble(), 3.0);
        QCOMPARE(sheets[0].cells[CellPos(8, 0)].value.toString(), QStringLiteral("Cao"));
        QCOMPARE(sheets[0].cells[CellPos(9, 0)].value.toDouble(), 99.0);
        QCOMPARE(sheets[0].cells[CellPos(10, 0)].value.toString(), QStringLiteral("Simhi-Excel"));
        QCOMPARE(sheets[0].cells[CellPos(11, 0)].value.toDouble(), 3.14);
        QCOMPARE(sheets[1].cells[CellPos(0, 0)].value.toDouble(), 120.0);
    }

    void formulaCircularRef() {
        Sheet s;
        s.name = QStringLiteral("Sheet1");
        s.cells[{0, 0}].raw = QStringLiteral("=B1+1");
        s.cells[{0, 1}].raw = QStringLiteral("=A1+1");
        QList<Sheet> sheets{s};
        recalculateWorkbook(sheets);
        QCOMPARE(sheets[0].cells[CellPos(0, 0)].error, QStringLiteral("#CIRCULAR!"));
    }

    void formulaVlookupAndCountIf() {
        Sheet s;
        s.name = QStringLiteral("Sheet1");
        s.cells[{0, 0}].raw = QStringLiteral("Tao"); s.cells[{0, 1}].raw = QStringLiteral("15");
        s.cells[{1, 0}].raw = QStringLiteral("Cam"); s.cells[{1, 1}].raw = QStringLiteral("25");
        s.cells[{2, 0}].raw = QStringLiteral("Le");  s.cells[{2, 1}].raw = QStringLiteral("30");
        s.cells[{0, 2}].raw = QStringLiteral("=VLOOKUP(\"Cam\",A1:B3,2)");
        s.cells[{1, 2}].raw = QStringLiteral("=COUNTIF(B1:B3,\">=25\")");
        s.cells[{2, 2}].raw = QStringLiteral("=SUMIF(B1:B3,\">=25\")");
        QList<Sheet> sheets{s};
        recalculateWorkbook(sheets);

        QCOMPARE(sheets[0].cells[CellPos(0, 2)].value.toDouble(), 25.0);
        QCOMPARE(sheets[0].cells[CellPos(1, 2)].value.toDouble(), 2.0);
        QCOMPARE(sheets[0].cells[CellPos(2, 2)].value.toDouble(), 55.0);
    }

    void workbookRoundTrip() {
        Sheet s;
        s.name = QStringLiteral("DoanhThu");
        Cell c1;
        c1.raw = QStringLiteral("1250000");
        c1.comment = QStringLiteral("Tháng 1");
        c1.format.bold = true;
        c1.format.numFormat = NumberFormat::Currency;
        c1.format.decimals = 0;
        c1.format.bgColor = QColor("#e9f3ee");
        s.cells[{0, 0}] = c1;
        s.cells[{1, 0}].raw = QStringLiteral("=A1*2");
        s.merges.append({3, 0, 3, 2});
        s.colWidths[0] = 160;
        s.freezeRows = 1;

        QByteArray data;
        QString err;
        QVERIFY(encodeWorkbook({s}, 0, data, err));

        QList<Sheet> loaded;
        int active = -1;
        QVERIFY(decodeWorkbook(data, loaded, active, err));
        QCOMPARE(active, 0);
        QCOMPARE(loaded.size(), 1);
        QCOMPARE(loaded[0].name, QStringLiteral("DoanhThu"));
        QCOMPARE(loaded[0].cells[CellPos(0, 0)].comment, QStringLiteral("Tháng 1"));
        QVERIFY(loaded[0].cells[CellPos(0, 0)].format.bold);
        QCOMPARE(loaded[0].cells[CellPos(0, 0)].format.numFormat, NumberFormat::Currency);
        QCOMPARE(loaded[0].cells[CellPos(1, 0)].value.toDouble(), 2500000.0);
        QCOMPARE(loaded[0].merges.size(), 1);
        QCOMPARE(loaded[0].colWidths[0], 160);
        QCOMPARE(loaded[0].freezeRows, 1);
    }

    void csvRoundTrip() {
        Sheet s;
        s.name = QStringLiteral("CSV");
        s.cells[{0, 0}].raw = QStringLiteral("Tên");
        s.cells[{0, 1}].raw = QStringLiteral("Điểm");
        s.cells[{1, 0}].raw = QStringLiteral("Nguyễn A");
        s.cells[{1, 1}].raw = QStringLiteral("9.5");
        QList<Sheet> sheets{s};
        recalculateWorkbook(sheets);

        const QByteArray csv = exportSheetToCsv(sheets[0], true);
        Sheet imported;
        QString err;
        QVERIFY(importCsvToSheet(csv, imported, err));
        QCOMPARE(imported.cells[CellPos(0, 0)].raw, QStringLiteral("Tên"));
        QCOMPARE(imported.cells[CellPos(1, 1)].value.toDouble(), 9.5);
    }

    void numberFormatting() {
        Cell c;
        c.raw = QStringLiteral("1234567.89");
        c.value = 1234567.89;
        c.format.numFormat = NumberFormat::Number;
        c.format.decimals = 2;
        c.format.useThousands = true;
        QCOMPARE(formatCellValue(c), QStringLiteral("1,234,567.89"));

        c.format.numFormat = NumberFormat::Currency;
        c.format.decimals = 0;
        QCOMPARE(formatCellValue(c), QStringLiteral("1,234,568 ₫"));

        c.value = 0.256;
        c.format.numFormat = NumberFormat::Percentage;
        c.format.decimals = 1;
        QCOMPARE(formatCellValue(c), QStringLiteral("25.6%"));
    }

    void shiftReferences() {
        QCOMPARE(shiftFormulaReferences("=A1+$B$2+C$3+$D4", 2, 1), QStringLiteral("=B3+$B$2+D$3+$D6"));
    }

    void windowSmokeTest() {
        SheetWindow win([](const QString &) {});
        QCOMPARE(win.sheetCount(), 1);
        win.setCellRaw(0, 0, QStringLiteral("10"));
        win.setCellRaw(1, 0, QStringLiteral("20"));
        win.setCellRaw(2, 0, QStringLiteral("=SUM(A1:A2)"));
        QCOMPARE(win.cellDisplay(2, 0), QStringLiteral("30"));
        QCOMPARE(win.cellRaw(2, 0), QStringLiteral("=SUM(A1:A2)"));
    }

    void multiFormatExports() {
        Sheet s;
        s.name = QStringLiteral("BaoCao");
        s.cells[CellPos(0, 0)].raw = QStringLiteral("Hạng mục");
        s.cells[CellPos(0, 1)].raw = QStringLiteral("Giá trị");
        s.cells[CellPos(1, 0)].raw = QStringLiteral("Doanh thu");
        s.cells[CellPos(1, 1)].raw = QStringLiteral("1500");
        s.cells[CellPos(2, 0)].raw = QStringLiteral("Tổng");
        s.cells[CellPos(2, 1)].raw = QStringLiteral("=B2*2");
        QList<Sheet> sheets{s};
        recalculateWorkbook(sheets);

        QByteArray xlsx, ods, xls;
        QString err;
        QVERIFY(exportXlsx(sheets, xlsx, err));
        QVERIFY(!xlsx.isEmpty());
        QList<Sheet> reimported;
        QVERIFY(importXlsx(xlsx, reimported, err));
        QCOMPARE(reimported.size(), 1);
        QCOMPARE(reimported[0].name, QStringLiteral("BaoCao"));
        QCOMPARE(reimported[0].cells[CellPos(2, 1)].value.toDouble(), 3000.0);

        QVERIFY(exportOds(sheets, ods, err));
        QVERIFY(!ods.isEmpty());

        QVERIFY(exportXlsXml(sheets, xls, err));
        QVERIFY(xls.contains("BaoCao"));
        QVERIFY(xls.contains("3000"));

        const QByteArray tsv = exportSheetToTsv(sheets[0], true);
        Sheet fromTsv;
        QVERIFY(importTsvToSheet(tsv, fromTsv, err));
        QCOMPARE(fromTsv.cells[CellPos(2, 1)].value.toDouble(), 3000.0);
    }
};

QTEST_MAIN(ExcelTests)
#include "ExcelTests.moc"
