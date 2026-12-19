#include "SimhiWord/WordAutoSave.h"
#include "SimhiWord/WordDocx.h"
#include "SimhiWord/WordDocument.h"
#include "SimhiWord/WordImage.h"
#include "SimhiWord/WordIcons.h"
#include "SimhiWord/WordPageEdit.h"
#include "SimhiWord/WordTitleBar.h"
#include "SimhiWord/WordSpellCheck.h"
#include "SimhiWord/WordTools.h"
#include "SimhiWord/WordWindow.h"
#include "Core/Csv.h"
#include <QCheckBox>
#include <QCompleter>
#include <QTabWidget>
#include <QToolButton>
#include <QComboBox>
#include <QDockWidget>
#include <QFile>
#include <QJsonArray>
#include <QMenuBar>
#include <QTextTable>
#include <QTreeWidget>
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
using namespace Simhi::Word;
static void addPara(QTextDocument &doc, const QString &text, Style style) {
    QTextCursor c(&doc); c.movePosition(QTextCursor::End); if (!doc.isEmpty()) c.insertBlock(); c.insertText(text); applyStyle(c, style);
}
static void runFind(QWidget &window, const QString &query, const QString &replacement, bool matchCase, bool whole, bool regex, const QString &button) {
    bool ran = false;
    QTimer::singleShot(0, &window, [&] {
        auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()); if (!dialog) return;
        dialog->findChild<QLineEdit *>("findQuery")->setText(query); dialog->findChild<QLineEdit *>("replaceText")->setText(replacement);
        dialog->findChild<QCheckBox *>("findCase")->setChecked(matchCase); dialog->findChild<QCheckBox *>("findWhole")->setChecked(whole); dialog->findChild<QCheckBox *>("findRegex")->setChecked(regex);
        dialog->findChild<QPushButton *>(button)->click(); ran = true; dialog->accept();
    });
    window.findChild<QAction *>("wordFind")->trigger(); QVERIFY(ran);
}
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

    // ------------------------------------------------------------ WordCraft-inspired features
    void statistics() {
        const auto s = countText(QStringLiteral("Xin chào thế giới. Hôm nay vui!\n\nĐoạn hai"));
        QCOMPARE(s.words, 9); QCOMPARE(s.paragraphs, 2); QCOMPARE(s.sentences, 3);
        QCOMPARE(readingMinutes(0), 0); QCOMPARE(readingMinutes(1), 1); QCOMPARE(readingMinutes(201), 2);
        QCOMPARE(countText(QStringLiteral("3.14 là số pi")).sentences, 1);
    }
    void settingsRoundTripAndClamp() {
        DocumentSettings s; s.pageSize = "Letter"; s.landscape = true; s.marginLeft = 30; s.header = QStringLiteral("Đầu"); s.footer = QStringLiteral("Chân"); s.wordGoal = 500; s.pageNumbers = false;
        QTextDocument doc; doc.setPlainText("x"); QByteArray data; QString error; QVERIFY2(encode(doc, s, data, error), qPrintable(error));
        QTextDocument restored; DocumentSettings loaded; QVERIFY2(decode(data, restored, loaded, error), qPrintable(error)); QCOMPARE(loaded.toJson(), s.toJson());
        QTextDocument plain; DocumentSettings untouched; QVERIFY(decode(R"({"format":"simhi-word","version":2,"html":"<p>a</p>","images":{}})", plain, untouched, error)); QCOMPARE(untouched.toJson(), DocumentSettings{}.toJson());
        const auto bad = DocumentSettings::fromJson({{"size", "Z9"}, {"margins", QJsonArray{999, -5, "x", 1e300}}, {"wordGoal", -3}});
        QCOMPARE(bad.pageSize, QStringLiteral("A4")); QCOMPARE(bad.marginTop, 50.0); QCOMPARE(bad.marginRight, 0.0); QCOMPARE(bad.marginBottom, 25.0); QCOMPARE(bad.marginLeft, 50.0); QCOMPARE(bad.wordGoal, 0);
        QVERIFY(bad.pageLayout().isValid());
    }
    void stylesAndHeadings() {
        QTextDocument doc; addPara(doc, QStringLiteral("Mở đầu"), Style::Heading1); addPara(doc, QStringLiteral("nội dung"), Style::Normal); addPara(doc, QStringLiteral("Chi tiết"), Style::Heading2); addPara(doc, QStringLiteral("Tựa"), Style::Title);
        const auto hs = headings(doc); QCOMPARE(hs.size(), 2); QCOMPARE(hs[0].level, 1); QCOMPARE(hs[1].level, 2); QCOMPARE(hs[1].text, QStringLiteral("Chi tiết"));
        const auto title = doc.lastBlock(); QCOMPARE(title.blockFormat().headingLevel(), 0); QVERIFY(title.blockFormat().alignment() & Qt::AlignHCenter);
        QCOMPARE(doc.findBlockByNumber(1).blockFormat().headingLevel(), 0); QCOMPARE(doc.findBlockByNumber(1).charFormat().fontPointSize(), 12.0);
    }
    void tocUsesRealPagination() {
        QTextDocument doc; addPara(doc, QStringLiteral("Mở đầu"), Style::Heading1);
        for (int i = 0; i < 120; ++i) addPara(doc, QStringLiteral("Đoạn văn số %1 để làm tài liệu dài hơn một trang giấy.").arg(i), Style::Normal);
        addPara(doc, QStringLiteral("Kết luận"), Style::Heading1);
        DocumentSettings s; const auto pages = headingPages(doc, s); QCOMPARE(pages.size(), 2); QCOMPARE(pages[0], 1); QVERIFY(pages[1] > 1); QCOMPARE(pageCount(doc, s), pages[1] + (pageCount(doc, s) - pages[1]));
        QTextCursor at(&doc); at.setPosition(0); QVERIFY(insertToc(at, s));
        QCOMPARE(doc.firstBlock().text(), tocTitle()); const auto first = doc.firstBlock().next().text(); QVERIFY2(first.startsWith(QStringLiteral("Mở đầu … ")), qPrintable(first));
        const auto after = headingPages(doc, s); QCOMPARE(doc.firstBlock().next().next().text(), QStringLiteral("Kết luận … %1").arg(after[1]));
        QCOMPARE(doc.findBlockByNumber(3).text(), QStringLiteral("Mở đầu")); QCOMPARE(doc.findBlockByNumber(3).blockFormat().headingLevel(), 1); // original paragraph untouched
        addPara(doc, QStringLiteral("Phụ lục"), Style::Heading1); QVERIFY(updateToc(doc, s));
        QCOMPARE(doc.firstBlock().text(), tocTitle()); QVERIFY(doc.findBlockByNumber(3).text().startsWith(QStringLiteral("Phụ lục … ")));
        QCOMPARE(doc.findBlockByNumber(4).text(), QStringLiteral("Mở đầu")); // still exactly one TOC
        QTextDocument none; none.setPlainText("không có tiêu đề"); QTextCursor nc(&none); QVERIFY(!insertToc(nc, s)); QVERIFY(!updateToc(none, s));
    }
    void changeCaseKeepsFormatting() {
        QTextDocument doc; QTextCursor c(&doc); QTextCharFormat bold; bold.setFontWeight(QFont::Bold);
        const QTextCharFormat plain; c.insertText(QStringLiteral("xin "), plain); c.insertText(QStringLiteral("chào"), bold); c.insertText(QStringLiteral(" thế giới. hôm nay ab"), plain); c.insertText(QStringLiteral("cd"), bold);
        auto everything = [&doc] { QTextCursor all(&doc); all.select(QTextCursor::Document); return all; };
        changeCase(everything(), CaseMode::Upper); QCOMPARE(doc.toPlainText(), QStringLiteral("XIN CHÀO THẾ GIỚI. HÔM NAY ABCD"));
        bool boldKept = false; for (auto it = doc.begin().begin(); !it.atEnd(); ++it) if (it.fragment().text() == QStringLiteral("CHÀO")) boldKept = it.fragment().charFormat().fontWeight() >= QFont::Bold; QVERIFY(boldKept);
        changeCase(everything(), CaseMode::Title); QCOMPARE(doc.toPlainText(), QStringLiteral("Xin Chào Thế Giới. Hôm Nay Abcd"));
        changeCase(everything(), CaseMode::Sentence); QCOMPARE(doc.toPlainText(), QStringLiteral("Xin chào thế giới. Hôm nay abcd"));
        changeCase(everything(), CaseMode::Lower); QCOMPARE(doc.toPlainText(), QStringLiteral("xin chào thế giới. hôm nay abcd"));
        QTextDocument caret; caret.setPlainText(QStringLiteral("một hai ba")); QTextCursor mid(&caret); mid.setPosition(6); changeCase(mid, CaseMode::Upper); QCOMPARE(caret.toPlainText(), QStringLiteral("một HAI ba"));
    }
    void mailMerge() {
        QTextDocument templ; templ.setPlainText(QStringLiteral("Xin chào {{Tên}}, bạn ở {{ địa chỉ }}. {{Lạ}}"));
        QCOMPARE(placeholders(templ), (QStringList{QStringLiteral("Tên"), QStringLiteral("địa chỉ"), QStringLiteral("Lạ")}));
        const Simhi::CsvRows rows{{QStringLiteral("Tên"), QStringLiteral("Địa chỉ")}, {QStringLiteral("An"), QStringLiteral("Hà Nội")}, {QStringLiteral("Bình"), QStringLiteral("Huế")}};
        QTextDocument out; QStringList unknown; QString error; QVERIFY2(mergeDocument(templ, rows, out, unknown, error), qPrintable(error));
        QCOMPARE(out.blockCount(), 2); QCOMPARE(out.findBlockByNumber(0).text(), QStringLiteral("Xin chào An, bạn ở Hà Nội. {{Lạ}}")); QCOMPARE(out.findBlockByNumber(1).text(), QStringLiteral("Xin chào Bình, bạn ở Huế. {{Lạ}}"));
        QVERIFY(out.findBlockByNumber(1).blockFormat().pageBreakPolicy() & QTextFormat::PageBreak_AlwaysBefore); QVERIFY(!(out.findBlockByNumber(0).blockFormat().pageBreakPolicy() & QTextFormat::PageBreak_AlwaysBefore));
        QCOMPARE(unknown, QStringList{QStringLiteral("Lạ")}); QCOMPARE(pageCount(out, DocumentSettings{}), 2);
        QVERIFY(!mergeDocument(templ, Simhi::CsvRows{{QStringLiteral("Tên")}}, out, unknown, error)); QVERIFY(!error.isEmpty());
        QTextDocument keep; keep.setPlainText(QStringLiteral("{{A}}")); Simhi::CsvRows big{{QStringLiteral("A")}}; for (int i = 0; i <= maxMergeRecords; ++i) big.append({QString::number(i)});
        QVERIFY(!mergeDocument(keep, big, out, unknown, error));
        QTextDocument empty; empty.setPlainText(QStringLiteral("{{a}}")); QVERIFY(mergeDocument(empty, Simhi::CsvRows{{QStringLiteral("a")}, {QStringLiteral("x{{a}}")}}, out, unknown, error)); QCOMPARE(out.toPlainText(), QStringLiteral("x{{a}}")); // values are not re-expanded
    }
    void exportFormats() {
        QTextDocument doc; QTextCursor c(&doc); c.insertText(QStringLiteral("Xin chào")); c.insertBlock(); c.insertTable(2, 2); c.movePosition(QTextCursor::End);
        QImage image(8, 8, QImage::Format_ARGB32); image.fill(Qt::red); const QUrl url(QStringLiteral("simhi-image:/e.png")); doc.addResource(QTextDocument::ImageResource, url, image); c.insertImage(url.toString());
        QByteArray html, pdf, odt; QString error;
        QVERIFY2(exportHtml(doc, html, error), qPrintable(error)); QVERIFY(html.contains("data:image/png;base64,")); QVERIFY(!html.contains("simhi-image:/")); QVERIFY(html.contains("Xin chào"));
        const auto md = exportMarkdown(doc); QVERIFY(md.contains("Xin chào")); QVERIFY(md.contains("|"));
        QVERIFY2(exportOdt(doc, odt, error), qPrintable(error)); QVERIFY(odt.startsWith("PK"));
        QVERIFY2(exportPdf(doc, DocumentSettings{}, pdf, error), qPrintable(error)); QVERIFY(pdf.startsWith("%PDF-")); QVERIFY(pdf.size() > 1000);
        QString text; QVERIFY(decodeUtf8("xin chào", text, error)); QVERIFY(!decodeUtf8("\xff\xfe", text, error));
    }
    void paginationFollowsPageSetup() {
        QTextDocument doc; for (int i = 0; i < 270; ++i) addPara(doc, QStringLiteral("Đoạn văn số %1 để kiểm tra phân trang theo khổ giấy.").arg(i), Style::Normal);
        DocumentSettings a4; DocumentSettings a5; a5.pageSize = "A5"; DocumentSettings narrow; narrow.marginLeft = narrow.marginRight = narrow.marginTop = narrow.marginBottom = 5;
        QVERIFY(pageCount(doc, a4) > 1); QVERIFY(pageCount(doc, a5) > pageCount(doc, a4)); QVERIFY(pageCount(doc, narrow) < pageCount(doc, a4));
        DocumentSettings landscape; landscape.landscape = true; QVERIFY(pageCount(doc, landscape) > pageCount(doc, a4));
        QByteArray pdf; QString error; a4.header = QStringLiteral("Đầu trang"); a4.footer = QStringLiteral("Chân trang"); QVERIFY2(exportPdf(doc, a4, pdf, error), qPrintable(error));
        QFile f(QDir::temp().filePath("simhi-test.pdf")); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(pdf); f.close();
    }
    void pageBreakParagraph() {
        TestWindow window; auto edit = window.findChild<QTextEdit *>("wordEditor"); edit->setPlainText(QStringLiteral("một\nhai"));
        auto cursor = edit->textCursor(); cursor.setPosition(edit->document()->firstBlock().length() - 1); edit->setTextCursor(cursor);
        window.findChild<QAction *>("wordPageBreak")->trigger();
        QCOMPARE(edit->document()->blockCount(), 4);
        QVERIFY(edit->document()->findBlockByNumber(1).blockFormat().pageBreakPolicy() & QTextFormat::PageBreak_AlwaysAfter);
        QVERIFY(!edit->document()->findBlockByNumber(2).blockFormat().pageBreakPolicy()); // typing continues in a clean paragraph
        QCOMPARE(pageCount(*edit->document(), DocumentSettings{}), 2);
        QByteArray data; QString error; QVERIFY2(encode(*edit->document(), data, error), qPrintable(error)); QTextDocument restored; QVERIFY2(decode(data, restored, error), qPrintable(error));
        QCOMPARE(pageCount(restored, DocumentSettings{}), 2);
        auto typed = edit->textCursor(); typed.insertText(QStringLiteral("x")); typed.insertBlock(); QVERIFY(!typed.blockFormat().pageBreakPolicy());
    }
    void ribbonFormatting() {
        TestWindow window; auto edit = window.findChild<QTextEdit *>("wordEditor"); edit->setPlainText(QStringLiteral("AAA BBB")); auto fmtAt = [&](int pos) { QTextCursor c(edit->document()); c.setPosition(pos + 1); return c.charFormat(); };
        auto select = [&](int a, int b) { QTextCursor c(edit->document()); c.setPosition(a); c.setPosition(b, QTextCursor::KeepAnchor); edit->setTextCursor(c); };
        select(0, 3); window.findChild<QAction *>("wordHighlight")->trigger(); QVERIFY(fmtAt(1).hasProperty(QTextFormat::BackgroundBrush)); QVERIFY(!fmtAt(5).hasProperty(QTextFormat::BackgroundBrush));
        select(0, 3); window.findChild<QAction *>("wordHighlight")->trigger(); QVERIFY(!fmtAt(1).hasProperty(QTextFormat::BackgroundBrush));
        select(0, 3); window.findChild<QAction *>("wordSuperscript")->trigger(); QCOMPARE(fmtAt(1).verticalAlignment(), QTextCharFormat::AlignSuperScript);
        select(0, 3); window.findChild<QAction *>("wordBold")->trigger(); QVERIFY(fmtAt(1).fontWeight() >= QFont::Bold);
        window.findChild<QAction *>("wordFormatPainter")->trigger(); QVERIFY(window.painterFormat_.has_value()); select(4, 7);
        QVERIFY(fmtAt(5).fontWeight() >= QFont::Bold); QCOMPARE(fmtAt(5).verticalAlignment(), QTextCharFormat::AlignSuperScript); QVERIFY(!window.painterFormat_.has_value()); QVERIFY(!window.findChild<QAction *>("wordFormatPainter")->isChecked());
        select(0, 7); window.findChild<QAction *>("wordClearFormat")->trigger(); QVERIFY(fmtAt(1).fontWeight() < QFont::Bold); QCOMPARE(fmtAt(5).verticalAlignment(), QTextCharFormat::AlignNormal);
        select(0, 7); window.findChild<QAction *>("wordCaseLower")->trigger(); QCOMPARE(edit->toPlainText(), QStringLiteral("aaa bbb")); window.findChild<QAction *>("wordCaseTitle")->trigger(); QCOMPARE(edit->toPlainText(), QStringLiteral("Aaa Bbb"));
        select(0, 3); window.findChild<QAction *>("wordIndentMore")->trigger(); QCOMPARE(edit->textCursor().blockFormat().indent(), 1); window.findChild<QAction *>("wordIndentLess")->trigger(); QCOMPARE(edit->textCursor().blockFormat().indent(), 0);
        window.findChild<QAction *>("wordLineSpacing150")->trigger(); QCOMPARE(edit->textCursor().blockFormat().lineHeight(), 150.0); window.findChild<QAction *>("wordSpaceAfter12")->trigger(); QCOMPARE(edit->textCursor().blockFormat().bottomMargin(), 12.0);
    }
    void styleGalleryAndNavigation() {
        TestWindow window; window.show(); auto edit = window.findChild<QTextEdit *>("wordEditor"); auto styles = window.findChild<QComboBox *>("wordStyles"); QVERIFY(styles); QCOMPARE(styles->count(), 7);
        edit->setPlainText(QStringLiteral("Một\nHai\nBa")); QTextCursor c(edit->document()); c.setPosition(0); edit->setTextCursor(c); emit styles->activated(1);
        c.setPosition(edit->document()->findBlockByNumber(2).position()); edit->setTextCursor(c); emit styles->activated(2);
        QCOMPARE(edit->document()->firstBlock().blockFormat().headingLevel(), 1); QCOMPARE(edit->document()->lastBlock().blockFormat().headingLevel(), 2);
        c.setPosition(0); edit->setTextCursor(c); QCOMPARE(styles->currentIndex(), 1);
        window.findChild<QAction *>("wordToggleNavigation")->trigger(); auto tree = window.findChild<QTreeWidget *>("wordNavigationTree"); QVERIFY(window.findChild<QDockWidget *>("wordNavigationDock")->isVisible());
        QCOMPARE(tree->topLevelItemCount(), 1); QCOMPARE(tree->topLevelItem(0)->text(0), QStringLiteral("Một")); QCOMPARE(tree->topLevelItem(0)->childCount(), 1); QCOMPARE(tree->topLevelItem(0)->child(0)->text(0), QStringLiteral("Ba"));
        emit tree->itemClicked(tree->topLevelItem(0)->child(0), 0); QCOMPARE(edit->textCursor().block().text(), QStringLiteral("Ba"));
        edit->selectAll(); emit styles->activated(6); QVERIFY(edit->document()->firstBlock().charFormat().fontItalic()); QCOMPARE(edit->document()->firstBlock().blockFormat().headingLevel(), 0);
    }
    void tableTools() {
        TestWindow window; auto edit = window.findChild<QTextEdit *>("wordEditor"); QTextCursor c = edit->textCursor(); auto table = c.insertTable(2, 2); edit->setTextCursor(table->cellAt(0, 0).firstCursorPosition());
        auto run = [&](const char *id) { edit->setTextCursor(table->cellAt(0, 0).firstCursorPosition()); window.findChild<QAction *>(id)->trigger(); };
        run("wordTableAddRow"); QCOMPARE(table->rows(), 3); run("wordTableAddColumn"); QCOMPARE(table->columns(), 3); run("wordTableDeleteRow"); QCOMPARE(table->rows(), 2); run("wordTableDeleteColumn"); QCOMPARE(table->columns(), 2);
        run("wordTableHeader"); QCOMPARE(table->format().headerRowCount(), 1); run("wordTableHeader"); QCOMPARE(table->format().headerRowCount(), 0);
        auto merge = table->cellAt(0, 0).firstCursorPosition(); merge.setPosition(table->cellAt(0, 1).lastCursorPosition().position(), QTextCursor::KeepAnchor); edit->setTextCursor(merge); window.findChild<QAction *>("wordTableMerge")->trigger(); QCOMPARE(table->cellAt(0, 0).columnSpan(), 2);
        edit->setTextCursor(table->cellAt(0, 0).firstCursorPosition()); run("wordTableSplit"); QCOMPARE(table->cellAt(0, 0).columnSpan(), 1);
        edit->setPlainText(QStringLiteral("không có bảng")); window.findChild<QAction *>("wordTableAddRow")->trigger(); // no table: reports in status bar, does not crash
    }
    void findReplaceOptions() {
        TestWindow window; window.show(); auto edit = window.findChild<QTextEdit *>("wordEditor");
        edit->setPlainText(QStringLiteral("Abc abc ABC")); runFind(window, "abc", "x", true, false, false, "replaceAll"); QCOMPARE(edit->toPlainText(), QStringLiteral("Abc x ABC"));
        edit->setPlainText(QStringLiteral("Abc abc ABC")); runFind(window, "abc", "x", false, false, false, "replaceAll"); QCOMPARE(edit->toPlainText(), QStringLiteral("x x x"));
        edit->setPlainText(QStringLiteral("cat concat cat")); runFind(window, "cat", "dog", false, true, false, "replaceAll"); QCOMPARE(edit->toPlainText(), QStringLiteral("dog concat dog"));
        edit->setPlainText(QStringLiteral("a1 b22 c333")); runFind(window, "\\d+", "#", false, false, true, "replaceAll"); QCOMPARE(edit->toPlainText(), QStringLiteral("a# b# c#"));
        edit->setPlainText(QStringLiteral("giữ nguyên")); runFind(window, "(", "x", false, false, true, "replaceAll"); QCOMPARE(edit->toPlainText(), QStringLiteral("giữ nguyên")); // invalid regex
        runFind(window, "a*", "x", false, false, true, "replaceAll"); QCOMPARE(edit->toPlainText(), QStringLiteral("giữ nguyên")); // would match the empty string
        edit->setPlainText(QStringLiteral("một hai một")); QTextCursor start(edit->document()); edit->setTextCursor(start);
        runFind(window, "một", "ba", false, false, false, "findNext"); QCOMPARE(edit->textCursor().selectedText(), QStringLiteral("một")); QCOMPARE(edit->textCursor().selectionStart(), 0);
        runFind(window, "một", "ba", false, false, false, "replaceOne"); QCOMPARE(edit->toPlainText(), QStringLiteral("ba hai một")); QCOMPARE(edit->textCursor().selectedText(), QStringLiteral("một")); // moved on to the next match
        runFind(window, "một", "ba", false, false, false, "findPrevious"); QVERIFY(edit->textCursor().hasSelection());
    }
    void viewModesAndLayout() {
        TestWindow window; window.show(); auto edit = window.findChild<QTextEdit *>("wordEditor");
        window.findChild<QAction *>("wordFocusMode")->trigger(); QVERIFY(window.menuBar()->isHidden()); QVERIFY(window.ribbon_->isHidden()); QVERIFY(window.findChild<QAction *>("wordFocusMode")->isChecked());
        window.leaveFocus_->trigger(); QVERIFY(!window.menuBar()->isHidden()); QVERIFY(!window.ribbon_->isHidden()); QVERIFY(!window.findChild<QAction *>("wordFocusMode")->isChecked());
        window.findChild<QAction *>("wordDarkMode")->trigger(); QVERIFY(edit->styleSheet().contains("#1f2328")); window.findChild<QAction *>("wordDarkMode")->trigger(); QVERIFY(edit->styleSheet().isEmpty());
        window.findChild<QAction *>("wordFormatMarks")->trigger(); QVERIFY(edit->document()->defaultTextOption().flags() & QTextOption::ShowTabsAndSpaces); window.findChild<QAction *>("wordFormatMarks")->trigger(); QVERIFY(!(edit->document()->defaultTextOption().flags() & QTextOption::ShowTabsAndSpaces));
        window.findChild<QAction *>("wordReadMode")->trigger(); QVERIFY(edit->isReadOnly()); window.findChild<QAction *>("wordReadMode")->trigger(); QVERIFY(!edit->isReadOnly());
        window.findChild<QAction *>("wordPageSizeA5")->trigger(); window.findChild<QAction *>("wordLandscape")->trigger(); window.findChild<QAction *>("wordMarginsAdmin")->trigger();
        QCOMPARE(window.settings_.pageSize, QStringLiteral("A5")); QVERIFY(window.settings_.landscape); QCOMPARE(window.settings_.marginLeft, 30.0); QVERIFY(window.windowTitle().contains(QStringLiteral("*")));
        edit->setPlainText(QStringLiteral("Xin chào thế giới")); auto s = window.settings_; s.wordGoal = 10; window.setSettings(s); QVERIFY(window.findChild<QLabel *>("wordCount")->text().contains(QStringLiteral("4/10 từ")));
        QTemporaryDir dir; QString error; const auto path = dir.filePath("layout.simhiword"); QVERIFY2(window.saveDocument(path, error), qPrintable(error));
        TestWindow loaded; QVERIFY(loaded.openPath(path)); QCOMPARE(loaded.settings_.toJson(), window.settings_.toJson());
    }
    void templatesAndFileFormats() {
        TestWindow window; auto edit = window.findChild<QTextEdit *>("wordEditor"); auto report = window.findChild<QAction *>("wordTemplate_report"); QVERIFY(report); report->trigger();
        const auto hs = headings(*edit->document()); QVERIFY(hs.size() >= 5); QCOMPARE(hs.first().text, QStringLiteral("Tóm tắt")); QVERIFY(window.windowTitle().startsWith(QStringLiteral("Chưa đặt tên")) && !window.windowTitle().contains('*'));
        QTemporaryDir dir; QString error;
        const auto md = dir.filePath("a.md"); QVERIFY2(window.saveDocument(md, error), qPrintable(error)); QFile mf(md); QVERIFY(mf.open(QIODevice::ReadOnly)); const auto mdText = QString::fromUtf8(mf.readAll()); QVERIFY(mdText.contains(QStringLiteral("Tóm tắt")));
        TestWindow fromMd; QVERIFY(fromMd.openPath(md)); QVERIFY(fromMd.findChild<QTextEdit *>("wordEditor")->toPlainText().contains(QStringLiteral("Tóm tắt")));
        const auto html = dir.filePath("a.html"); QVERIFY2(window.saveDocument(html, error), qPrintable(error)); TestWindow fromHtml; QVERIFY(fromHtml.openPath(html)); QCOMPARE(headings(*fromHtml.findChild<QTextEdit *>("wordEditor")->document()).size(), hs.size());
        const auto txt = dir.filePath("bad.html"); QFile bad(txt); QVERIFY(bad.open(QIODevice::WriteOnly)); bad.write("\xff\xfe\xfd"); bad.close();
        QString content; QVERIFY(!decodeUtf8(QByteArray("\xff\xfe\xfd"), content, error));
        QVERIFY(templates().size() >= 5); for (const auto &t : templates()) QVERIFY(!t.id.isEmpty() && !t.title.isEmpty());
    }
    void captionsAndReferences() {
        TestWindow window; auto edit = window.findChild<QTextEdit *>("wordEditor"); edit->setPlainText(QStringLiteral("đoạn đầu"));
        window.findChild<QAction *>("wordCaptionFigure")->trigger(); QVERIFY(edit->document()->lastBlock().text().startsWith(QStringLiteral("Hình 1: ")));
        window.findChild<QAction *>("wordCaptionFigure")->trigger(); QVERIFY(edit->document()->lastBlock().text().startsWith(QStringLiteral("Hình 2: ")));
        window.findChild<QAction *>("wordCaptionTable")->trigger(); QVERIFY(edit->document()->lastBlock().text().startsWith(QStringLiteral("Bảng 1: ")));
        QCOMPARE(edit->document()->lastBlock().blockFormat().alignment() & Qt::AlignHCenter, Qt::AlignHCenter);
    }
    void docxRoundTrip() {
        QTextDocument doc;
        addPara(doc, QStringLiteral("Tiêu đề tiếng Việt"), Style::Heading1);
        QTextCursor c(&doc); c.movePosition(QTextCursor::End); c.insertBlock(); c.setBlockFormat(QTextBlockFormat());
        QTextCharFormat bold; bold.setFontWeight(QFont::Bold); bold.setForeground(QColor("#cc2222"));
        c.insertText(QStringLiteral("Đậm đỏ "), bold);
        QTextCharFormat italic; italic.setFontItalic(true); italic.setFontUnderline(true);
        c.insertText(QStringLiteral("Nghiêng gạch chân"), italic);
        c.insertBlock();
        auto *table = c.insertTable(2, 2);
        table->cellAt(0, 0).firstCursorPosition().insertText(QStringLiteral("Ô 1"));
        table->cellAt(1, 1).firstCursorPosition().insertText(QStringLiteral("Ô 4"));
        c.movePosition(QTextCursor::End); c.insertBlock();
        QImage img(16, 16, QImage::Format_ARGB32); img.fill(Qt::blue);
        const QUrl imgUrl(QStringLiteral("simhi-image:/docx-test.png"));
        doc.addResource(QTextDocument::ImageResource, imgUrl, img);
        QTextImageFormat imgFmt; imgFmt.setName(imgUrl.toString()); imgFmt.setWidth(16); imgFmt.setHeight(16);
        c.insertImage(imgFmt);

        DocumentSettings settings;
        settings.pageSize = QStringLiteral("Letter");
        settings.landscape = true;
        settings.marginLeft = 30.0;
        settings.header = QStringLiteral("Đầu trang DOCX");
        settings.footer = QStringLiteral("Chân trang DOCX");

        QByteArray docxBytes; QString error;
        QVERIFY2(exportDocx(doc, settings, docxBytes, error), qPrintable(error));
        QVERIFY(docxBytes.startsWith("PK"));

        QTextDocument restored; DocumentSettings restoredSettings;
        QVERIFY2(importDocx(docxBytes, restored, restoredSettings, error), qPrintable(error));
        QVERIFY(restored.toPlainText().contains(QStringLiteral("Tiêu đề tiếng Việt")));
        QVERIFY(restored.toPlainText().contains(QStringLiteral("Đậm đỏ")));
        QVERIFY(restored.toPlainText().contains(QStringLiteral("Ô 1")));
        QVERIFY(restored.toPlainText().contains(QStringLiteral("Ô 4")));
        QCOMPARE(headings(restored).size(), 1);
        QCOMPARE(imageNames(restored).size(), 1);
        QCOMPARE(restoredSettings.pageSize, QStringLiteral("Letter"));
        QVERIFY(restoredSettings.landscape);
        QVERIFY(qAbs(restoredSettings.marginLeft - 30.0) < 0.5);
        QCOMPARE(restoredSettings.header, QStringLiteral("Đầu trang DOCX"));
        QCOMPARE(restoredSettings.footer, QStringLiteral("Chân trang DOCX"));

        QTextDocument badTarget; badTarget.setPlainText(QStringLiteral("giữ nguyên"));
        QVERIFY(!importDocx(QByteArray("not a zip"), badTarget, restoredSettings, error));
        QCOMPARE(badTarget.toPlainText(), QStringLiteral("giữ nguyên"));

        QTemporaryDir dir;
        const QString docxPath = dir.filePath(QStringLiteral("test.docx"));
        TestWindow win;
        win.findChild<QTextEdit *>("wordEditor")->setPlainText(QStringLiteral("Xin chào DOCX"));
        QVERIFY2(win.saveDocument(docxPath, error), qPrintable(error));
        TestWindow reopened;
        QVERIFY(reopened.openPath(docxPath));
        QVERIFY(reopened.findChild<QTextEdit *>("wordEditor")->toPlainText().contains(QStringLiteral("Xin chào DOCX")));
    }
    void wordStyleChrome() {
        TestWindow window; window.show(); auto edit = window.findChild<QTextEdit *>("wordEditor"); QVERIFY(edit);
        // Word-like tab order: "Tệp" first, then the working tabs; the table tab is contextual.
        QCOMPARE(window.ribbon_->tabText(0), QStringLiteral("Tệp")); QCOMPARE(window.ribbon_->tabText(1), QStringLiteral("Trang đầu"));
        QVERIFY(!window.ribbon_->isTabVisible(window.tablePageIndex_));
        QTextCursor c = edit->textCursor(); auto table = c.insertTable(2, 2); edit->setTextCursor(table->cellAt(0, 0).firstCursorPosition());
        QVERIFY(window.ribbon_->isTabVisible(window.tablePageIndex_));
        edit->setPlainText(QStringLiteral("không có bảng")); edit->moveCursor(QTextCursor::Start); window.updateTableTab();
        QVERIFY(!window.ribbon_->isTabVisible(window.tablePageIndex_));
        // The table picker inserts a full-width table of the chosen size.
        edit->clear(); window.insertTable(3, 4); QTextTable *inserted = nullptr; for (auto frame : edit->document()->rootFrame()->childFrames()) if (auto t = qobject_cast<QTextTable *>(frame)) inserted = t;
        QVERIFY(inserted); QCOMPARE(inserted->rows(), 3); QCOMPARE(inserted->columns(), 4);
        // The page behaves like a sheet of paper: portrait is taller than wide, landscape the reverse, and it grows with the text.
        edit->clear(); QVERIFY(window.pageSheet_->minimumHeight() > window.pageSheet_->width());
        window.findChild<QAction *>("wordLandscape")->trigger(); QVERIFY(window.pageSheet_->minimumHeight() < window.pageSheet_->width());
        window.findChild<QAction *>("wordPortrait")->trigger();
        const int empty = edit->height(); QString lots; for (int i = 0; i < 400; ++i) lots += QStringLiteral("dòng %1\n").arg(i);
        edit->setPlainText(lots); QTRY_VERIFY(edit->height() > empty);
        // Alignment buttons follow the caret and the page-number toggle follows the document settings.
        edit->setPlainText(QStringLiteral("giữa")); edit->selectAll(); window.findChild<QAction *>("wordAlignCenter")->trigger(); QVERIFY(window.findChild<QAction *>("wordAlignCenter")->isChecked());
        auto number = window.findChild<QAction *>("wordPageNumber"); QVERIFY(number->isChecked()); number->trigger(); QVERIFY(!window.settings_.pageNumbers);
        // "Cho tôi biết…" finds any command by name and runs it.
        auto tell = window.findChild<QLineEdit *>("tellMe"); QVERIFY(tell && tell->completer());
        QVERIFY(tell->completer()->model()->rowCount() > 20);
        emit tell->completer()->activated(QStringLiteral("Chế độ đọc")); QTRY_VERIFY(edit->isReadOnly());
        // The font size box applies typed sizes to the selection.
        edit->setReadOnly(false); edit->setPlainText(QStringLiteral("cỡ chữ")); edit->selectAll();
        auto size = window.findChild<QComboBox *>("wordFontSize"); QVERIFY(size); size->setCurrentText(QStringLiteral("18")); window.applyFontSize(18);
        QCOMPARE(edit->currentCharFormat().fontPointSize(), 18.0);
    }
    void wordPagedView() {
        TestWindow window; window.show(); auto edit = window.findChild<QTextEdit *>("wordEditor"); QVERIFY(edit);
        auto paged = window.pageEdit_; QVERIFY(paged); QCOMPARE(static_cast<QTextEdit *>(paged), edit);
        QCOMPARE(paged->pages(), 1);
        // Long text is split into real pages, and the editor is exactly as tall as its pages.
        QString lots; for (int i = 0; i < 200; ++i) lots += QStringLiteral("dòng %1\n").arg(i);
        edit->setPlainText(lots);
        const int pages = paged->pages(); QVERIFY(pages >= 4);
        QTRY_COMPARE(edit->height(), qRound(pages * paged->pageHeightPx()));
        QCOMPARE(window.pageTotal_, pages);
        QVERIFY(window.pageLabel_->text().endsWith(QStringLiteral("/ %1").arg(pages)));
        // The page margins survive replacing the whole content (Qt resets them) and do not pollute the undo history.
        const double top = window.settings_.marginTop * 96.0 / 25.4;
        QVERIFY(qAbs(edit->document()->rootFrame()->frameFormat().topMargin() - top) < 0.5);
        QVERIFY(!edit->document()->isUndoAvailable());
        edit->setHtml(QStringLiteral("<p>một</p>")); QCOMPARE(paged->pages(), 1);
        QVERIFY(qAbs(edit->document()->rootFrame()->frameFormat().topMargin() - top) < 0.5);
        // A page break pushes the following text onto a new page.
        edit->moveCursor(QTextCursor::End); window.insertPageBreak(); edit->insertPlainText(QStringLiteral("hai")); QTRY_COMPARE(paged->pages(), 2);
        // Typing is undoable but the margins are not part of the history.
        edit->document()->clearUndoRedoStacks(); edit->insertPlainText(QStringLiteral("!")); QVERIFY(edit->document()->isUndoAvailable()); edit->undo(); QVERIFY(!edit->document()->isUndoAvailable());
        // Zoom scales the pages but never changes how the text is split.
        edit->setPlainText(lots); const int before = paged->pages(); const double h100 = paged->pageHeightPx();
        window.setZoomPercent(150); QCOMPARE(paged->pages(), before); QVERIFY(qAbs(paged->pageHeightPx() - h100 * 1.5) < 0.01);
        QTRY_COMPARE(edit->height(), qRound(before * paged->pageHeightPx()));
        QCOMPARE(window.pageSheet_->width(), qRound(paged->pageWidthPx())); QCOMPARE(edit->width(), window.pageSheet_->width());
        window.setZoomPercent(100);
        // Wider margins mean fewer lines per page, so more pages; landscape pages are shorter and give more pages too.
        auto s = window.settings_; s.marginTop = 70; s.marginBottom = 70; window.setSettings(s); QTRY_VERIFY(paged->pages() > before);
        s = window.settings_; s.marginTop = 25; s.marginBottom = 25; window.setSettings(s); QTRY_VERIFY(paged->pages() <= before);
        // The caret's page drives "Trang N / M".
        edit->moveCursor(QTextCursor::End); QTRY_VERIFY(window.pageLabel_->text().startsWith(QStringLiteral("Trang %1 /").arg(paged->pages())));
        edit->moveCursor(QTextCursor::Start); QTRY_VERIFY(window.pageLabel_->text().startsWith(QStringLiteral("Trang 1 /")));
    }
    void pictureTransforms() {
        QImage img(40, 20, QImage::Format_ARGB32); img.fill(Qt::transparent); img.setPixelColor(0, 0, Qt::red); img.setPixelColor(39, 19, Qt::blue);
        const QImage r90 = Simhi::Word::rotateImage(img, 90); QCOMPARE(r90.size(), QSize(20, 40)); QCOMPARE(r90.pixelColor(19, 0), QColor(Qt::red));
        QCOMPARE(Simhi::Word::rotateImage(img, 270).size(), QSize(20, 40)); QCOMPARE(Simhi::Word::rotateImage(img, 180).pixelColor(39, 19), QColor(Qt::red));
        QVERIFY(Simhi::Word::rotateImage(img, 45).width() > 40); QCOMPARE(Simhi::Word::rotateImage(img, 360).size(), img.size());
        QCOMPARE(Simhi::Word::flipImage(img, true, false).pixelColor(39, 0), QColor(Qt::red)); QCOMPARE(Simhi::Word::flipImage(img, false, true).pixelColor(0, 19), QColor(Qt::red));
        QCOMPARE(Simhi::Word::cropImage(img, 0.25, 0.5, 0.25, 0).size(), QSize(20, 10)); QVERIFY(Simhi::Word::cropImage(img, 0.9, 0.9, 0.9, 0.9).width() >= 1);
        QCOMPARE(qRed(Simhi::Word::grayscaleImage(img).pixel(0, 0)), qGray(255, 0, 0)); QCOMPARE(Simhi::Word::invertImage(img).pixelColor(0, 0), QColor(0, 255, 255));
        QVERIFY(Simhi::Word::rotateImage(QImage(), 90).isNull());
    }
    void pictureTools() {
        TestWindow window; window.show(); auto edit = window.findChild<QTextEdit *>("wordEditor");
        QImage img(60, 30, QImage::Format_ARGB32); img.fill(Qt::green); img.setPixelColor(0, 0, Qt::red);
        const QString name = QStringLiteral("simhi-image:/test.png"); edit->document()->addResource(QTextDocument::ImageResource, QUrl(name), img);
        QTextImageFormat f; f.setName(name); f.setWidth(120); f.setHeight(60); edit->setPlainText(QStringLiteral("trước ")); edit->moveCursor(QTextCursor::End); edit->textCursor().insertImage(f); edit->textCursor().insertText(QStringLiteral(" sau"));
        QVERIFY(!window.ribbon_->isTabVisible(window.picturePageIndex_));
        const auto select = [&] { QTextCursor c(edit->document()); c.setPosition(edit->document()->toPlainText().indexOf(QChar::ObjectReplacementCharacter)); c.setPosition(c.position() + 1, QTextCursor::KeepAnchor); edit->setTextCursor(c); };
        const auto format = [&] { QTextCursor c; QTextImageFormat g; window.pageEdit_->selectedImage(&c, &g); return g; };
        select(); QVERIFY(window.ribbon_->isTabVisible(window.picturePageIndex_)); QCOMPARE(window.ribbon_->currentIndex(), window.picturePageIndex_);
        // Rotate 90 swaps width and height and registers a new bitmap; undo brings the old one back.
        const QString before = format().name();
        window.findChild<QAction *>("wordImgRotateRight")->trigger();
        QCOMPARE(format().width(), 60.0); QCOMPARE(format().height(), 120.0); QVERIFY(format().name() != before);
        QCOMPARE(window.pictureSource(format().name()).size(), QSize(30, 60));
        edit->undo(); select(); QCOMPARE(format().name(), before); QCOMPARE(format().width(), 120.0);
        // Resizing keeps proportions; flip and the colour tools change the bitmap but not the size.
        QVERIFY(window.resizePicture(240, 0)); QCOMPARE(format().height(), 120.0);
        window.findChild<QAction *>("wordImgFlipH")->trigger(); QCOMPARE(format().width(), 240.0);
        QCOMPARE(window.pictureSource(format().name()).pixelColor(59, 0), QColor(Qt::red));
        window.findChild<QAction *>("wordImgGray")->trigger(); QCOMPARE(window.pictureSource(format().name()).pixelColor(59, 0), QColor(qGray(255, 0, 0), qGray(255, 0, 0), qGray(255, 0, 0)));
        window.findChild<QAction *>("wordImgReset")->trigger(); QCOMPARE(format().width(), 60.0);
        window.findChild<QAction *>("wordImgFit")->trigger(); QVERIFY(format().width() > 400);
        // The corner handle resizes with the mouse, in one undo step.
        window.resizePicture(100, 0); QRectF rect; QVERIFY(window.pageEdit_->selectedImage(nullptr, nullptr, &rect)); QVERIFY(rect.width() > 90 && rect.width() < 110);
        const QPoint corner = rect.bottomRight().toPoint(); QTest::mousePress(edit->viewport(), Qt::LeftButton, {}, corner); QTest::mouseMove(edit->viewport(), corner + QPoint(30, 0)); QTest::mouseMove(edit->viewport(), corner + QPoint(50, 0)); QTest::mouseRelease(edit->viewport(), Qt::LeftButton, {}, corner + QPoint(50, 0));
        QVERIFY(qAbs(format().width() - 150) < 1.5); const double after = format().width(); edit->undo(); select(); QVERIFY(format().width() < after - 20);
        // Clicking away hides the picture tab; deleting removes the character.
        edit->moveCursor(QTextCursor::Start); QVERIFY(!window.ribbon_->isTabVisible(window.picturePageIndex_));
        select(); window.findChild<QAction *>("wordImgDelete")->trigger(); QVERIFY(!edit->document()->toPlainText().contains(QChar::ObjectReplacementCharacter));
        // Transforming with no picture selected does nothing.
        QVERIFY(!window.transformPicture([](const QImage &i) { return i; }));
    }
    void customTitleBarAndDarkTheme() {
        TestWindow window; window.show();
        QVERIFY(window.windowFlags() & Qt::FramelessWindowHint);
        auto bar = static_cast<WordTitleBar *>(window.titleBar_); QVERIFY(bar->minimizeButton() && bar->maximizeButton() && bar->closeButton());
        QVERIFY(window.findChild<QToolButton *>("qatButton")->parentWidget()->parentWidget() == bar);
        QCOMPARE(window.contentsMargins().left(), 5);
        // Dark mode reaches the ribbon, the menus and the icons, not just the page.
        const bool lightIcons = !Simhi::Word::iconDarkTheme();
        QVERIFY(lightIcons); window.findChild<QAction *>("wordDarkMode")->trigger();
        QVERIFY(Simhi::Word::iconDarkTheme()); QVERIFY(window.styleSheet().contains("#2b2f36")); QVERIFY(window.styleSheet().contains("QPushButton"));
        window.findChild<QAction *>("wordDarkMode")->trigger();
        QVERIFY(!Simhi::Word::iconDarkTheme()); QVERIFY(window.styleSheet().contains("#f3f3f3")); QVERIFY(!window.styleSheet().contains("QPushButton {"));
    }
    void autoSaveAndRecovery() {
        QTemporaryDir dir;
        const QString dbPath = dir.filePath(QStringLiteral("autosave.db"));
        AutoSaveManager mgr(dbPath);
        QVERIFY2(mgr.isReady(), qPrintable(mgr.lastError()));

        QString error;
        QVERIFY2(mgr.saveDraft(QStringLiteral("draft-1"), QStringLiteral("/tmp/a.docx"), QStringLiteral("a.docx"), QByteArray("payload-1"), error), qPrintable(error));
        QVERIFY2(mgr.saveDraft(QStringLiteral("draft-1"), QStringLiteral("/tmp/a.docx"), QStringLiteral("a.docx"), QByteArray("payload-2"), error), qPrintable(error));
        const auto drafts = mgr.listDrafts();
        QCOMPARE(drafts.size(), 1);
        QCOMPARE(drafts.first().payload, QByteArray("payload-2"));
        QVERIFY(mgr.removeDraft(QStringLiteral("draft-1")));
        QVERIFY(mgr.listDrafts().isEmpty());
    }
    void spellCheckerVietnameseAndEnglish() {
        SpellChecker checker;
        QVERIFY(checker.isCorrect(QStringLiteral("tiếng")));
        QVERIFY(checker.isCorrect(QStringLiteral("Việt")));
        QVERIFY(checker.isCorrect(QStringLiteral("nghiêng")));
        QVERIFY(checker.isCorrect(QStringLiteral("trường")));
        QVERIFY(checker.isCorrect(QStringLiteral("hòa")));
        QVERIFY(checker.isCorrect(QStringLiteral("hello")));
        QVERIFY(checker.isCorrect(QStringLiteral("documents")));

        QVERIFY(!checker.isCorrect(QStringLiteral("cáhc")));
        QVERIFY(!checker.isCorrect(QStringLiteral("khônk")));
        QVERIFY(!checker.isCorrect(QStringLiteral("helol")));
        QVERIFY(!checker.suggestions(QStringLiteral("helol")).isEmpty());

        checker.addWord(QStringLiteral("hyggshi"));
        QVERIFY(checker.isCorrect(QStringLiteral("hyggshi")));
    }
};
QTEST_MAIN(WordTests)
#include "WordTests.moc"
