#include "SimhiWord/WordDocument.h"
#include "SimhiWord/WordWindow.h"
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QTemporaryDir>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextImageFormat>
#include <QTextList>
#include <QUrl>
#include <QtTest>

class TestWindow : public WordWindow {
public:
    TestWindow() : WordWindow([](const QString &) {}) {}
    using WordWindow::saveDocument;
};
class WordTests : public QObject {
    Q_OBJECT
private slots:
    void richRoundTrip() {
        QTextDocument source; QTextCursor c(&source);
        QTextCharFormat bold; bold.setFontWeight(QFont::Bold); c.insertText(QStringLiteral("Xin chào"), bold);
        c.insertBlock(); c.createList(QTextListFormat::ListDisc); c.insertText(QStringLiteral("mục một"));
        c.insertBlock(); c.insertTable(2, 2); c.insertText(QStringLiteral("ô"));
        QImage image(8, 8, QImage::Format_ARGB32); image.fill(Qt::red);
        const QUrl url(QStringLiteral("simhi-image:/test.png")); source.addResource(QTextDocument::ImageResource, url, image);
        c.movePosition(QTextCursor::End); c.insertImage(url.toString());
        QByteArray data; QString error; QVERIFY2(Simhi::Word::encode(source, data, error), qPrintable(error));
        QTextDocument restored; QVERIFY2(Simhi::Word::decode(data, restored, error), qPrintable(error));
        QVERIFY(restored.toPlainText().contains(QStringLiteral("Xin chào")));
        QVERIFY(restored.toHtml().contains(QStringLiteral("<table")));
        QVERIFY(restored.toHtml().contains(QStringLiteral("<ul")));
        QCOMPARE(qvariant_cast<QImage>(restored.resource(QTextDocument::ImageResource, url)), image);
        QByteArray again; QVERIFY2(Simhi::Word::encode(restored, again, error), qPrintable(error));
    }
    void rejectCorruptWithoutReplacing() {
        QTextDocument doc; doc.setPlainText(QStringLiteral("giữ lại")); QString error;
        const QByteArray invalid = R"({"format":"simhi-word","version":2,"html":"<img src='missing'>","images":{}})";
        QVERIFY(!Simhi::Word::decode(invalid, doc, error)); QVERIFY(!error.isEmpty()); QCOMPARE(doc.toPlainText(), QStringLiteral("giữ lại"));
        QVERIFY(!Simhi::Word::decode("{bad", doc, error)); QCOMPARE(doc.toPlainText(), QStringLiteral("giữ lại"));
    }
    void legacy() {
        QTextDocument doc; QString error;
        const QByteArray v1 = R"({"format":"simhi-word","version":1,"html":"<p>old</p>"})";
        QVERIFY(Simhi::Word::decode(v1, doc, error)); QCOMPARE(doc.toPlainText(), QStringLiteral("old"));
    }
    void replaceAllIsUndoable() {
        TestWindow window; window.show(); auto edit = window.findChild<QTextEdit *>("wordEditor"); QVERIFY(edit);
        edit->setPlainText(QStringLiteral("một hai một"));
        bool ran = false;
        QTimer::singleShot(0, &window, [&] {
            auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) return;
            auto query = dialog->findChild<QLineEdit *>("findQuery");
            auto replace = dialog->findChild<QLineEdit *>("replaceText");
            auto all = dialog->findChild<QPushButton *>("replaceAll");
            if (query && replace && all) { query->setText(QStringLiteral("một")); replace->setText(QStringLiteral("một mới")); all->click(); ran = true; }
            dialog->accept();
        });
        auto find = window.findChild<QAction *>("wordFind"); QVERIFY(find); find->trigger();
        QVERIFY(ran); QCOMPARE(edit->toPlainText(), QStringLiteral("một mới hai một mới"));
        edit->undo(); QCOMPARE(edit->toPlainText(), QStringLiteral("một hai một"));
    }
    void editorActionsAndSave() {
        TestWindow window; auto edit = window.findChild<QTextEdit *>("wordEditor"); QVERIFY(edit);
        edit->setPlainText(QStringLiteral("Xin chào thế giới")); edit->selectAll();
        auto bold = window.findChild<QAction *>("wordBold"); QVERIFY(bold); bold->trigger(); QVERIFY(edit->currentCharFormat().fontWeight() >= QFont::Bold);
        QVERIFY(window.findChild<QLabel *>("wordCount")->text().contains(QStringLiteral("4 từ")));
        QTemporaryDir dir; QVERIFY(dir.isValid()); QString error; const auto path = dir.filePath("test.simhiword");
        QVERIFY2(window.saveDocument(path, error), qPrintable(error));
        TestWindow loaded; QVERIFY(loaded.openPath(path)); QCOMPARE(loaded.findChild<QTextEdit *>("wordEditor")->toPlainText(), QStringLiteral("Xin chào thế giới"));
    }
};
QTEST_MAIN(WordTests)
#include "WordTests.moc"
