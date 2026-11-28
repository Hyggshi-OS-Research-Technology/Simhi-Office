#include "SimhiWord/WordWindow.h"
#include "Core/FileIO.h"
#include <QAction>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QPrinter>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QTextEdit>
#include <QStringDecoder>
#include <QToolBar>

WordWindow::WordWindow(RecentCallback recent)
    : EditorWindow(tr("Simhi Word"), tr("Tài liệu Simhi (*.simhiword);;Văn bản (*.txt)"), QStringLiteral("simhiword"), std::move(recent)), editor_(new QTextEdit(this)) {
    editor_->setAcceptRichText(false); // Pasted content is plain text; formatting is applied explicitly.
    editor_->setPlaceholderText(tr("Bắt đầu viết tài liệu của bạn…"));
    editor_->setFont(QFont(QStringLiteral("Sans Serif"), 12));
    setCentralWidget(editor_);
    auto bar = addToolBar(tr("Định dạng")); bar->setMovable(false);
    auto bold = bar->addAction(tr("Đậm")); bold->setCheckable(true); bold->setShortcut(QKeySequence::Bold);
    auto italic = bar->addAction(tr("Nghiêng")); italic->setCheckable(true); italic->setShortcut(QKeySequence::Italic);
    auto underline = bar->addAction(tr("Gạch chân")); underline->setCheckable(true); underline->setShortcut(QKeySequence::Underline);
    connect(bold, &QAction::triggered, this, [this](bool on) { QTextCharFormat f; f.setFontWeight(on ? QFont::Bold : QFont::Normal); editor_->mergeCurrentCharFormat(f); editor_->setFocus(); });
    connect(italic, &QAction::triggered, this, [this](bool on) { QTextCharFormat f; f.setFontItalic(on); editor_->mergeCurrentCharFormat(f); editor_->setFocus(); });
    connect(underline, &QAction::triggered, this, [this](bool on) { QTextCharFormat f; f.setFontUnderline(on); editor_->mergeCurrentCharFormat(f); editor_->setFocus(); });
    connect(editor_, &QTextEdit::currentCharFormatChanged, this, [=](const QTextCharFormat &f) { bold->setChecked(f.fontWeight() >= QFont::Bold); italic->setChecked(f.fontItalic()); underline->setChecked(f.fontUnderline()); });
    bar->addSeparator();
    auto pdf = bar->addAction(tr("Xuất PDF"));
    connect(pdf, &QAction::triggered, this, [this] {
        QFileDialog dialog(this, tr("Xuất PDF")); dialog.setAcceptMode(QFileDialog::AcceptSave);
        dialog.setNameFilter(tr("PDF (*.pdf)")); dialog.setDefaultSuffix(QStringLiteral("pdf"));
        if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty()) return;
        const QString path = dialog.selectedFiles().first();
        if (QFileInfo(path).suffix().compare(QStringLiteral("pdf"), Qt::CaseInsensitive) != 0) {
            QMessageBox::warning(this, tr("Xuất PDF"), tr("Hãy chọn phần mở rộng .pdf.")); return;
        }
        QPrinter printer(QPrinter::HighResolution); printer.setOutputFormat(QPrinter::PdfFormat); printer.setOutputFileName(path);
        editor_->document()->print(&printer);
        if (printer.printerState() == QPrinter::Error) QMessageBox::critical(this, tr("Xuất PDF"), tr("Không thể ghi tệp PDF."));
    });
    connect(editor_, &QTextEdit::textChanged, this, [this] { markChanged(); });
}
bool WordWindow::supportsPath(const QString &path) const {
    const auto ext = QFileInfo(path).suffix().toLower(); return ext == QStringLiteral("txt") || ext == QStringLiteral("simhiword");
}
bool WordWindow::loadDocument(const QString &path, QString &error) {
    QByteArray data; if (!Simhi::readFile(path, data, error)) return false;
    if (QFileInfo(path).suffix().compare(QStringLiteral("txt"), Qt::CaseInsensitive) == 0) {
        QStringDecoder decoder(QStringDecoder::Utf8); const QString text = decoder.decode(data);
        if (decoder.hasError() || text.toUtf8() != (data.startsWith("\xef\xbb\xbf") ? data.mid(3) : data)) { error = tr("Tệp TXT phải sử dụng mã hóa UTF-8."); return false; }
        editor_->setPlainText(text);
    }
    else {
        QJsonParseError parse; const auto doc = QJsonDocument::fromJson(data, &parse);
        const auto obj = doc.object();
        if (parse.error != QJsonParseError::NoError || !doc.isObject() || obj.value("format").toString() != QStringLiteral("simhi-word") || obj.value("version").toInt() != 1 || !obj.value("html").isString()) { error = tr("Tệp Simhi Word không hợp lệ hoặc phiên bản không được hỗ trợ."); return false; }
        editor_->setHtml(obj.value("html").toString());
    }
    return true;
}
bool WordWindow::saveDocument(const QString &path, QString &error) {
    QByteArray data;
    if (QFileInfo(path).suffix().compare(QStringLiteral("txt"), Qt::CaseInsensitive) == 0) {
        if (QMessageBox::warning(this, tr("Lưu văn bản thuần"), tr("TXT không lưu định dạng. Tiếp tục?"), QMessageBox::Save | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Save) return false;
        data = editor_->toPlainText().toUtf8();
    } else {
        QJsonObject obj{{"format", "simhi-word"}, {"version", 1}, {"html", editor_->toHtml()}};
        data = QJsonDocument(obj).toJson();
    }
    return Simhi::writeFile(path, data, error);
}
