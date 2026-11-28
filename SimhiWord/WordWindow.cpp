#include "SimhiWord/WordWindow.h"
#include "SimhiWord/WordDocument.h"
#include "Core/FileIO.h"
#include <QAction>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QImageReader>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPrinter>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStatusBar>
#include <QStringDecoder>
#include <QTabWidget>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextImageFormat>
#include <QTextList>
#include <QTextTable>
#include <QToolBar>
#include <QUrl>
#include <QUuid>
#include <QVBoxLayout>

WordWindow::WordWindow(RecentCallback recent)
    : EditorWindow(tr("Simhi Word"), tr("Tài liệu Simhi (*.simhiword);;Văn bản (*.txt)"), QStringLiteral("simhiword"), std::move(recent)), editor_(new QTextEdit(this)) {
    auto container = new QWidget(this); auto layout = new QVBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0); layout->setSpacing(0);
    auto tabs = new QTabWidget(container); tabs->setObjectName("wordRibbon");
    auto home = new QToolBar(tr("Trang đầu")); home->setMovable(false);
    auto insert = new QToolBar(tr("Chèn")); insert->setMovable(false);
    auto review = new QToolBar(tr("Xem lại")); review->setMovable(false);
    tabs->addTab(home, tr("Trang đầu")); tabs->addTab(insert, tr("Chèn")); tabs->addTab(review, tr("Xem lại"));
    layout->addWidget(tabs);
    editor_->setObjectName("wordEditor"); editor_->setAcceptRichText(true);
    editor_->setPlaceholderText(tr("Bắt đầu viết tài liệu của bạn…"));
    editor_->setFont(QFont(QStringLiteral("Sans Serif"), 12));
    layout->addWidget(editor_, 1); setCentralWidget(container);
    auto makeAction = [this](QToolBar *bar, const QString &text, const QString &id, const QKeySequence &shortcut = {}) {
        auto action = bar->addAction(text); action->setObjectName(id);
        if (!shortcut.isEmpty()) { action->setShortcut(shortcut); action->setShortcutContext(Qt::WindowShortcut); addAction(action); }
        return action;
    };
    auto undo = makeAction(home, tr("Hoàn tác"), "wordUndo", QKeySequence::Undo);
    auto redo = makeAction(home, tr("Làm lại"), "wordRedo", QKeySequence::Redo);
    connect(undo, &QAction::triggered, editor_, &QTextEdit::undo); connect(redo, &QAction::triggered, editor_, &QTextEdit::redo);
    undo->setEnabled(false); redo->setEnabled(false);
    connect(editor_, &QTextEdit::undoAvailable, undo, &QAction::setEnabled); connect(editor_, &QTextEdit::redoAvailable, redo, &QAction::setEnabled);
    home->addSeparator();
    auto font = new QFontComboBox(home); font->setToolTip(tr("Phông chữ")); font->setMaximumWidth(150); home->addWidget(font);
    auto size = new QSpinBox(home); size->setRange(6, 144); size->setValue(12); size->setSuffix(tr(" pt")); size->setToolTip(tr("Cỡ chữ")); home->addWidget(size);
    connect(font, &QFontComboBox::currentFontChanged, this, [this](const QFont &f) { QTextCharFormat fmt; fmt.setFontFamilies({f.family()}); editor_->mergeCurrentCharFormat(fmt); editor_->setFocus(); });
    connect(size, &QSpinBox::valueChanged, this, [this](int n) { QTextCharFormat fmt; fmt.setFontPointSize(n); editor_->mergeCurrentCharFormat(fmt); editor_->setFocus(); });
    auto bold = makeAction(home, tr("Đậm"), "wordBold", QKeySequence::Bold); bold->setCheckable(true);
    auto italic = makeAction(home, tr("Nghiêng"), "wordItalic", QKeySequence::Italic); italic->setCheckable(true);
    auto underline = makeAction(home, tr("Gạch chân"), "wordUnderline", QKeySequence::Underline); underline->setCheckable(true);
    auto strike = makeAction(home, tr("Gạch ngang"), "wordStrike"); strike->setCheckable(true);
    connect(bold, &QAction::triggered, this, [this](bool on) { QTextCharFormat f; f.setFontWeight(on ? QFont::Bold : QFont::Normal); editor_->mergeCurrentCharFormat(f); editor_->setFocus(); });
    connect(italic, &QAction::triggered, this, [this](bool on) { QTextCharFormat f; f.setFontItalic(on); editor_->mergeCurrentCharFormat(f); editor_->setFocus(); });
    connect(underline, &QAction::triggered, this, [this](bool on) { QTextCharFormat f; f.setFontUnderline(on); editor_->mergeCurrentCharFormat(f); editor_->setFocus(); });
    connect(strike, &QAction::triggered, this, [this](bool on) { QTextCharFormat f; f.setFontStrikeOut(on); editor_->mergeCurrentCharFormat(f); editor_->setFocus(); });
    connect(editor_, &QTextEdit::currentCharFormatChanged, this, [=](const QTextCharFormat &f) {
        bold->setChecked(f.fontWeight() >= QFont::Bold); italic->setChecked(f.fontItalic()); underline->setChecked(f.fontUnderline()); strike->setChecked(f.fontStrikeOut());
        QSignalBlocker b1(font), b2(size); font->setCurrentFont(f.font()); if (f.fontPointSize() > 0) size->setValue(qRound(f.fontPointSize()));
    });
    auto color = makeAction(home, tr("Màu chữ"), "wordColor");
    connect(color, &QAction::triggered, this, [this] { const auto c = QColorDialog::getColor(editor_->textColor(), this, tr("Màu chữ")); if (c.isValid()) editor_->setTextColor(c); });
    home->addSeparator();
    const auto align = [this, home, &makeAction](const QString &name, const QString &id, Qt::Alignment alignment) {
        auto action = makeAction(home, name, id); connect(action, &QAction::triggered, this, [this, alignment] { editor_->setAlignment(alignment); editor_->setFocus(); });
    };
    align(tr("Trái"), "wordAlignLeft", Qt::AlignLeft); align(tr("Giữa"), "wordAlignCenter", Qt::AlignHCenter); align(tr("Phải"), "wordAlignRight", Qt::AlignRight); align(tr("Đều"), "wordAlignJustify", Qt::AlignJustify);
    auto bullets = makeAction(home, tr("• Danh sách"), "wordBullets"); auto numbered = makeAction(home, tr("1. Danh sách"), "wordNumbered");
    connect(bullets, &QAction::triggered, this, [this] { editor_->textCursor().createList(QTextListFormat::ListDisc); editor_->setFocus(); });
    connect(numbered, &QAction::triggered, this, [this] { editor_->textCursor().createList(QTextListFormat::ListDecimal); editor_->setFocus(); });
    auto styles = new QComboBox(home); styles->setToolTip(tr("Kiểu đoạn")); styles->addItems({tr("Văn bản thường"), tr("Tiêu đề 1"), tr("Tiêu đề 2"), tr("Tiêu đề 3")}); home->addWidget(styles);
    connect(styles, &QComboBox::activated, this, [this](int index) {
        auto cursor = editor_->textCursor(); cursor.beginEditBlock(); QTextBlockFormat block; block.setHeadingLevel(index); cursor.mergeBlockFormat(block);
        QTextCharFormat format; format.setFontWeight(index ? QFont::Bold : QFont::Normal); format.setFontPointSize(index == 1 ? 22 : index == 2 ? 18 : index == 3 ? 15 : 12);
        cursor.select(QTextCursor::BlockUnderCursor); cursor.mergeCharFormat(format); cursor.endEditBlock(); editor_->setFocus();
    });
    auto table = makeAction(insert, tr("Bảng"), "wordInsertTable");
    connect(table, &QAction::triggered, this, [this] {
        bool ok = false; int rows = QInputDialog::getInt(this, tr("Chèn bảng"), tr("Số hàng:"), 3, 1, 50, 1, &ok); if (!ok) return;
        int cols = QInputDialog::getInt(this, tr("Chèn bảng"), tr("Số cột:"), 3, 1, 20, 1, &ok); if (!ok) return;
        QTextTableFormat f; f.setBorder(1); f.setCellPadding(5); f.setCellSpacing(0); editor_->textCursor().insertTable(rows, cols, f); editor_->setFocus();
    });
    auto image = makeAction(insert, tr("Ảnh"), "wordInsertImage");
    connect(image, &QAction::triggered, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Chèn ảnh"), {}, tr("Ảnh (*.png *.jpg *.jpeg *.bmp *.gif *.webp)")); if (path.isEmpty()) return;
        QImageReader reader(path); reader.setAutoTransform(true); const auto dimensions = reader.size();
        if (!dimensions.isValid() || qint64(dimensions.width()) * dimensions.height() > 40000000) { QMessageBox::warning(this, tr("Chèn ảnh"), tr("Ảnh không hợp lệ hoặc quá lớn (tối đa 40 triệu pixel).")); return; }
        const QImage picture = reader.read(); if (picture.isNull()) { QMessageBox::warning(this, tr("Chèn ảnh"), reader.errorString()); return; }
        const QString name = QStringLiteral("simhi-image:/%1.png").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
        editor_->document()->addResource(QTextDocument::ImageResource, QUrl(name), picture);
        QTextImageFormat format; format.setName(name); const int width = qMin(picture.width(), 500); format.setWidth(width); format.setHeight(double(width) * picture.height() / picture.width()); editor_->textCursor().insertImage(format); editor_->setFocus();
    });
    auto link = makeAction(insert, tr("Liên kết"), "wordInsertLink", QKeySequence(Qt::CTRL | Qt::Key_K));
    connect(link, &QAction::triggered, this, [this] {
        auto cursor = editor_->textCursor(); const QString selected = cursor.selectedText(); bool ok = false;
        const auto address = QInputDialog::getText(this, tr("Chèn liên kết"), tr("Địa chỉ URL (https, http hoặc mailto):"), QLineEdit::Normal, {}, &ok).trimmed(); if (!ok || address.isEmpty()) return;
        const QUrl url(address); if (!url.isValid() || (url.scheme() != QStringLiteral("https") && url.scheme() != QStringLiteral("http") && url.scheme() != QStringLiteral("mailto"))) { QMessageBox::warning(this, tr("Liên kết"), tr("Địa chỉ không hợp lệ hoặc không được hỗ trợ.")); return; }
        QTextCharFormat format; format.setAnchor(true); format.setAnchorHref(url.toString()); format.setForeground(QColor("#295fb8")); format.setFontUnderline(true);
        cursor.insertText(selected.isEmpty() ? address : selected, format); editor_->setTextCursor(cursor); editor_->setFocus();
    });
    auto find = makeAction(review, tr("Tìm và thay thế"), "wordFind", QKeySequence::Find);
    connect(find, &QAction::triggered, this, [this] { showFindReplace(); });
    auto zoomIn = makeAction(review, tr("Phóng to"), "wordZoomIn", QKeySequence::ZoomIn); auto zoomOut = makeAction(review, tr("Thu nhỏ"), "wordZoomOut", QKeySequence::ZoomOut);
    connect(zoomIn, &QAction::triggered, this, [this] { editor_->zoomIn(1); }); connect(zoomOut, &QAction::triggered, this, [this] { editor_->zoomOut(1); });
    auto pdf = makeAction(insert, tr("Xuất PDF"), "wordExportPdf");
    connect(pdf, &QAction::triggered, this, [this] {
        QFileDialog dialog(this, tr("Xuất PDF")); dialog.setAcceptMode(QFileDialog::AcceptSave); dialog.setNameFilter(tr("PDF (*.pdf)")); dialog.setDefaultSuffix(QStringLiteral("pdf"));
        if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty()) return;
        const QString path = dialog.selectedFiles().first();
        if (QFileInfo(path).suffix().compare(QStringLiteral("pdf"), Qt::CaseInsensitive) != 0) { QMessageBox::warning(this, tr("Xuất PDF"), tr("Hãy chọn phần mở rộng .pdf.")); return; }
        QPrinter printer(QPrinter::HighResolution); printer.setOutputFormat(QPrinter::PdfFormat); printer.setOutputFileName(path); editor_->document()->print(&printer);
        if (printer.printerState() == QPrinter::Error) QMessageBox::critical(this, tr("Xuất PDF"), tr("Không thể ghi tệp PDF."));
    });
    auto count = new QLabel(this); count->setObjectName("wordCount"); statusBar()->addPermanentWidget(count);
    auto updateCount = [this, count] { const QString text = editor_->toPlainText(); auto matches = QRegularExpression(QStringLiteral("[\\p{L}\\p{N}]+(?:['’][\\p{L}\\p{N}]+)*"), QRegularExpression::UseUnicodePropertiesOption).globalMatch(text); int n = 0; while (matches.hasNext()) { matches.next(); ++n; } count->setText(tr("%1 từ · %2 ký tự").arg(n).arg(text.size())); };
    connect(editor_, &QTextEdit::textChanged, this, [this, updateCount] { markChanged(); updateCount(); }); updateCount();
}
void WordWindow::showFindReplace() {
    QDialog dialog(this); dialog.setObjectName("findReplaceDialog"); dialog.setWindowTitle(tr("Tìm và thay thế"));
    auto layout = new QVBoxLayout(&dialog); auto form = new QFormLayout;
    auto query = new QLineEdit(&dialog); query->setObjectName("findQuery"); auto replacement = new QLineEdit(&dialog); replacement->setObjectName("replaceText");
    form->addRow(tr("Tìm:"), query); form->addRow(tr("Thay bằng:"), replacement); layout->addLayout(form);
    auto message = new QLabel(&dialog); layout->addWidget(message);
    auto buttons = new QHBoxLayout; auto next = new QPushButton(tr("Tìm tiếp"), &dialog); auto replace = new QPushButton(tr("Thay"), &dialog); auto all = new QPushButton(tr("Thay tất cả"), &dialog); all->setObjectName("replaceAll"); auto close = new QPushButton(tr("Đóng"), &dialog);
    buttons->addWidget(next); buttons->addWidget(replace); buttons->addWidget(all); buttons->addWidget(close); layout->addLayout(buttons);
    const auto findNext = [this, query, message] {
        const QString text = query->text(); if (text.isEmpty()) { message->setText(tr("Nhập nội dung cần tìm.")); return; }
        if (!editor_->find(text)) { auto c = editor_->textCursor(); c.movePosition(QTextCursor::Start); editor_->setTextCursor(c); if (!editor_->find(text)) { message->setText(tr("Không tìm thấy.")); return; } }
        message->setText(tr("Đã tìm thấy."));
    };
    connect(next, &QPushButton::clicked, &dialog, findNext);
    connect(replace, &QPushButton::clicked, &dialog, [this, query, replacement, findNext] {
        if (query->text().isEmpty()) { findNext(); return; }
        auto cursor = editor_->textCursor(); if (cursor.hasSelection() && cursor.selectedText().compare(query->text(), Qt::CaseInsensitive) == 0) { cursor.insertText(replacement->text()); editor_->setTextCursor(cursor); } findNext();
    });
    connect(all, &QPushButton::clicked, &dialog, [this, query, replacement, message] {
        const QString text = query->text(); if (text.isEmpty()) { message->setText(tr("Nhập nội dung cần tìm.")); return; }
        QTextCursor transaction(editor_->document()); transaction.beginEditBlock(); QTextCursor position(editor_->document()); int count = 0;
        while (true) { QTextCursor found = editor_->document()->find(text, position); if (found.isNull()) break; found.insertText(replacement->text()); position = found; ++count; }
        transaction.endEditBlock(); message->setText(tr("Đã thay %1 kết quả.").arg(count));
    });
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept); dialog.exec();
}
bool WordWindow::supportsPath(const QString &path) const {
    const auto ext = QFileInfo(path).suffix().toLower(); return ext == QStringLiteral("txt") || ext == QStringLiteral("simhiword");
}
bool WordWindow::loadDocument(const QString &path, QString &error) {
    QByteArray data; if (!Simhi::readFile(path, data, error)) return false;
    if (QFileInfo(path).suffix().compare(QStringLiteral("txt"), Qt::CaseInsensitive) == 0) {
        QStringDecoder decoder(QStringDecoder::Utf8); const QString text = decoder.decode(data);
        if (decoder.hasError() || text.toUtf8() != (data.startsWith("\xef\xbb\xbf") ? data.mid(3) : data)) { error = tr("Tệp TXT phải sử dụng mã hóa UTF-8."); return false; }
        editor_->setPlainText(text); return true;
    }
    return Simhi::Word::decode(data, *editor_->document(), error);
}
bool WordWindow::saveDocument(const QString &path, QString &error) {
    QByteArray data;
    if (QFileInfo(path).suffix().compare(QStringLiteral("txt"), Qt::CaseInsensitive) == 0) {
        if (QMessageBox::warning(this, tr("Lưu văn bản thuần"), tr("TXT không lưu định dạng, bảng hoặc ảnh. Tiếp tục?"), QMessageBox::Save | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Save) return false;
        data = editor_->toPlainText().toUtf8();
    } else if (!Simhi::Word::encode(*editor_->document(), data, error)) return false;
    return Simhi::writeFile(path, data, error);
}
