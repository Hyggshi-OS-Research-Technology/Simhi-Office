#include "Core/Csv.h"
#include "Core/FileIO.h"
#include <QTemporaryDir>
#include <QtTest>

class CoreTests : public QObject {
    Q_OBJECT
private slots:
    void csvRoundTrip() {
        Simhi::CsvRows input{{"Name", "Note"}, {"An", "a, b\n\"c\""}, {""}};
        Simhi::CsvRows output; QString error;
        QVERIFY(Simhi::parseCsv(Simhi::writeCsv(input), output, error));
        QCOMPARE(output, input);
    }
    void csvEdgeCases() {
        Simhi::CsvRows rows; QString error;
        QVERIFY(Simhi::parseCsv(QStringLiteral("\ufeffa,b\r\n1,2\r\n"), rows, error));
        QCOMPARE(rows.size(), 2); QCOMPARE(rows[1][1], QStringLiteral("2"));
        QVERIFY(!Simhi::parseCsv(QStringLiteral("\"unfinished"), rows, error));
        QVERIFY(!Simhi::parseCsv(QStringLiteral("\"x\"oops"), rows, error));
        QVERIFY(!Simhi::parseCsv(QStringLiteral("x\"y"), rows, error));
        QVERIFY(Simhi::parseCsv(QStringLiteral("\"\""), rows, error));
        QCOMPARE(rows.size(), 1); QCOMPARE(rows[0].size(), 1); QCOMPARE(rows[0][0], QString());
        QVERIFY(Simhi::parseCsv(QString(), rows, error)); QVERIFY(rows.isEmpty());
    }
    void atomicFileIO() {
        QTemporaryDir dir; QVERIFY(dir.isValid()); QString error; QByteArray data;
        const auto path = dir.filePath("document.txt");
        QVERIFY(Simhi::writeFile(path, QByteArray("first"), error));
        QVERIFY(Simhi::writeFile(path, QByteArray("second"), error));
        QVERIFY(Simhi::readFile(path, data, error)); QCOMPARE(data, QByteArray("second"));
        QVERIFY(!Simhi::readFile(dir.filePath("missing"), data, error)); QVERIFY(!error.isEmpty());
    }
};
QTEST_GUILESS_MAIN(CoreTests)
#include "CoreTests.moc"
