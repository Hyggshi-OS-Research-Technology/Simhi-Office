#include "SimhiWord/WordWindow.h"
#include "SimhiWord/WordDocx.h"
#include "SimhiWord/WordDocument.h"
#include "SimhiWord/WordRuler.h"
#include "Core/Csv.h"
#include "Core/FileIO.h"
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPrintDialog>
#include <QPrinter>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QSlider>
#include <QStatusBar>
#include <QTabWidget>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextEdit>
#include <QTextList>
#include <QTextOption>
#include <QTextTable>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

using namespace Simhi::Word;

// ---------------------------------------------------------------- helpers
void WordWindow::modifySelectionFormat(const std::function<void(QTextCharFormat &)> &fn) {
    auto cursor = editor_->textCursor();
    if (cursor.hasSelection()) mapCharFormats(cursor, fn);
    else { auto format = editor_->currentCharFormat(); fn(format); editor_->setCurrentCharFormat(format); }
    editor_->setFocus();
}
void WordWindow::forEachSelectedBlock(const std::function<void(QTextCursor &)> &fn) {
    auto cursor = editor_->textCursor(); cursor.beginEditBlock();
    for (const auto &block : selectedBlocks(cursor)) { QTextCursor bc(block); fn(bc); }
    cursor.endEditBlock(); editor_->setFocus();
}
void WordWindow::applyStyleIndex(int index) { if (index >= 0 && index <= int(Style::Quote)) applyStyle(editor_->textCursor(), Style(index)); }
QTextTable *WordWindow::currentTable() { return editor_->textCursor().currentTable(); }

void WordWindow::applyPainter(bool force) {
    if (!painterFormat_ || (!force && QGuiApplication::mouseButtons() != Qt::NoButton)) return;
    const auto cursor = editor_->textCursor(); if (!cursor.hasSelection()) return;
    const QTextCharFormat source = *painterFormat_; painterFormat_.reset();
    if (painterAction_) painterAction_->setChecked(false);
    mapCharFormats(cursor, [source](QTextCharFormat &f) { if (!f.isImageFormat()) f.merge(source); });
}
bool WordWindow::eventFilter(QObject *watched, QEvent *event) {
    if (watched == editor_->viewport() && event->type() == QEvent::MouseButtonRelease) applyPainter(true);
    return EditorWindow::eventFilter(watched, event);
}

void WordWindow::updateStatus(bool recount) {
    if (recount) stats_ = countText(editor_->toPlainText());
    QString text = settings_.wordGoal > 0 ? tr("%1/%2 từ · %3 ký tự").arg(stats_.words).arg(settings_.wordGoal).arg(stats_.characters) : tr("%1 từ · %2 ký tự").arg(stats_.words).arg(stats_.characters);
    const auto cursor = editor_->textCursor();
    if (cursor.hasSelection()) text = tr("Đã chọn %1 từ · ").arg(countText(cursor.selection().toPlainText()).words) + text;
    count_->setText(text);
}

void WordWindow::setSettings(const DocumentSettings &settings) {
    if (settings.toJson() == settings_.toJson()) return;
    settings_ = settings; markChanged(); updatePageCanvas(); updateStatus(false);
    statusBar()->showMessage(tr("Trang %1 · %2 · lề %3/%4/%5/%6 mm").arg(settings_.pageSize, settings_.landscape ? tr("Ngang") : tr("Dọc")).arg(settings_.marginTop).arg(settings_.marginRight).arg(settings_.marginBottom).arg(settings_.marginLeft), 5000);
}

// ---------------------------------------------------------------- Home
void WordWindow::buildHomeTools(QToolBar *home) {
    home->addSeparator();
    auto sub = addTool(home, tr("x₂"), "wordSubscript"); sub->setCheckable(true); sub->setToolTip(tr("Chỉ số dưới"));
    auto sup = addTool(home, tr("x²"), "wordSuperscript"); sup->setCheckable(true); sup->setToolTip(tr("Chỉ số trên"));
    connect(sub, &QAction::triggered, this, [this](bool on) { QTextCharFormat f; f.setVerticalAlignment(on ? QTextCharFormat::AlignSubScript : QTextCharFormat::AlignNormal); editor_->mergeCurrentCharFormat(f); editor_->setFocus(); });
    connect(sup, &QAction::triggered, this, [this](bool on) { QTextCharFormat f; f.setVerticalAlignment(on ? QTextCharFormat::AlignSuperScript : QTextCharFormat::AlignNormal); editor_->mergeCurrentCharFormat(f); editor_->setFocus(); });
    auto highlight = addTool(home, tr("Tô sáng"), "wordHighlight"); highlight->setCheckable(true);
    connect(highlight, &QAction::triggered, this, [this](bool on) { modifySelectionFormat([on](QTextCharFormat &f) { if (on) f.setBackground(QColor(QStringLiteral("#fff176"))); else f.clearBackground(); }); });
    connect(editor_, &QTextEdit::currentCharFormatChanged, this, [sub, sup, highlight](const QTextCharFormat &f) {
        sub->setChecked(f.verticalAlignment() == QTextCharFormat::AlignSubScript); sup->setChecked(f.verticalAlignment() == QTextCharFormat::AlignSuperScript);
        highlight->setChecked(f.hasProperty(QTextFormat::BackgroundBrush));
    });
    auto caseButton = new QToolButton(home); caseButton->setText(tr("Aa")); caseButton->setToolTip(tr("Đổi hoa/thường")); caseButton->setPopupMode(QToolButton::InstantPopup);
    auto caseMenu = new QMenu(caseButton); caseButton->setMenu(caseMenu); home->addWidget(caseButton);
    const auto addCase = [this, caseMenu](const QString &text, const char *id, CaseMode mode) {
        auto action = caseMenu->addAction(text); action->setObjectName(QLatin1String(id));
        connect(action, &QAction::triggered, this, [this, mode] {
            auto cursor = editor_->textCursor(); const int a = cursor.selectionStart(), b = cursor.selectionEnd(); changeCase(cursor, mode);
            if (a != b) { cursor.setPosition(a); cursor.setPosition(b, QTextCursor::KeepAnchor); editor_->setTextCursor(cursor); } // keep the selection for repeated use
            editor_->setFocus();
        });
    };
    addCase(tr("CHỮ HOA"), "wordCaseUpper", CaseMode::Upper); addCase(tr("chữ thường"), "wordCaseLower", CaseMode::Lower);
    addCase(tr("Viết Hoa Từng Từ"), "wordCaseTitle", CaseMode::Title); addCase(tr("Viết hoa đầu câu"), "wordCaseSentence", CaseMode::Sentence);
    auto clear = addTool(home, tr("Xóa định dạng"), "wordClearFormat");
    connect(clear, &QAction::triggered, this, [this] { clearFormatting(editor_->textCursor()); editor_->setFocus(); });
    painterAction_ = addTool(home, tr("Cọ định dạng"), "wordFormatPainter"); painterAction_->setCheckable(true);
    painterAction_->setToolTip(tr("Sao chép định dạng ký tự, rồi chọn văn bản cần áp dụng"));
    connect(painterAction_, &QAction::triggered, this, [this](bool on) {
        if (on) { painterFormat_ = editor_->currentCharFormat(); statusBar()->showMessage(tr("Chọn văn bản cần áp dụng định dạng."), 5000); } else painterFormat_.reset();
    });
    home->addSeparator();
    auto less = addTool(home, tr("⇤ Thụt lề"), "wordIndentLess"); auto more = addTool(home, tr("⇥ Thụt lề"), "wordIndentMore");
    connect(less, &QAction::triggered, this, [this] { forEachSelectedBlock([](QTextCursor &c) { auto f = c.blockFormat(); f.setIndent(qMax(0, f.indent() - 1)); c.setBlockFormat(f); }); });
    connect(more, &QAction::triggered, this, [this] { forEachSelectedBlock([](QTextCursor &c) { auto f = c.blockFormat(); f.setIndent(qMin(8, f.indent() + 1)); c.setBlockFormat(f); }); });
    auto spacing = new QToolButton(home); spacing->setText(tr("Giãn dòng")); spacing->setPopupMode(QToolButton::InstantPopup);
    auto spacingMenu = new QMenu(spacing); spacing->setMenu(spacingMenu); home->addWidget(spacing);
    for (const int percent : {100, 115, 150, 200}) {
        auto action = spacingMenu->addAction(QLocale().toString(percent / 100.0, 'f', percent == 115 ? 2 : 1)); action->setObjectName(QStringLiteral("wordLineSpacing%1").arg(percent));
        connect(action, &QAction::triggered, this, [this, percent] { forEachSelectedBlock([percent](QTextCursor &c) { auto f = c.blockFormat(); f.setLineHeight(percent, QTextBlockFormat::ProportionalHeight); c.setBlockFormat(f); }); });
    }
    auto after = new QToolButton(home); after->setText(tr("Cách đoạn")); after->setPopupMode(QToolButton::InstantPopup);
    auto afterMenu = new QMenu(after); after->setMenu(afterMenu); home->addWidget(after);
    for (const int points : {0, 6, 12}) {
        auto action = afterMenu->addAction(tr("%1 pt sau đoạn").arg(points)); action->setObjectName(QStringLiteral("wordSpaceAfter%1").arg(points));
        connect(action, &QAction::triggered, this, [this, points] { forEachSelectedBlock([points](QTextCursor &c) { auto f = c.blockFormat(); f.setBottomMargin(points); c.setBlockFormat(f); }); });
    }
}

// ---------------------------------------------------------------- Insert
void WordWindow::insertPageBreak() {
    // A dedicated empty paragraph carries "break after"; the paragraph that follows is a clean copy,
    // so pressing Enter later never copies the break into every following paragraph.
    auto cursor = editor_->textCursor(); cursor.beginEditBlock();
    if (cursor.hasSelection()) cursor.removeSelectedText();
    if (!cursor.atBlockStart()) cursor.insertBlock();
    cursor.insertBlock(); // empty block before, caret stays in the original paragraph
    QTextCursor marker = cursor; marker.movePosition(QTextCursor::PreviousBlock);
    if (auto list = marker.currentList()) list->remove(marker.block());
    auto format = marker.blockFormat(); format.setHeadingLevel(0); format.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysAfter); marker.setBlockFormat(format);
    auto next = cursor.blockFormat(); next.setPageBreakPolicy(QTextFormat::PageBreak_Auto); cursor.setBlockFormat(next);
    cursor.endEditBlock(); editor_->setTextCursor(cursor); editor_->setFocus();
}
void WordWindow::showSymbols() {
    QDialog dialog(this); dialog.setObjectName("symbolDialog"); dialog.setWindowTitle(tr("Chèn ký hiệu")); auto grid = new QGridLayout(&dialog);
    const QString symbols = QStringLiteral("©®™°±×÷≤≥≠≈∞√π→←↑↓↔✓✗€£¥§¶•…–—“”‘’«»½¼¾²³µΩ"); int i = 0;
    for (const QChar c : symbols) {
        auto button = new QPushButton(QString(c), &dialog); button->setFixedSize(36, 36); grid->addWidget(button, i / 10, i % 10); ++i;
        connect(button, &QPushButton::clicked, &dialog, [this, c] { auto cursor = editor_->textCursor(); cursor.insertText(QString(c)); editor_->setTextCursor(cursor); editor_->setFocus(); });
    }
    dialog.exec();
}
void WordWindow::buildInsertTools(QToolBar *insert) {
    insert->addSeparator();
    auto pageBreak = addTool(insert, tr("Ngắt trang"), "wordPageBreak", QKeySequence(Qt::CTRL | Qt::Key_Return)); connect(pageBreak, &QAction::triggered, this, [this] { insertPageBreak(); });
    auto rule = addTool(insert, tr("Đường kẻ"), "wordHorizontalRule"); connect(rule, &QAction::triggered, this, [this] { editor_->textCursor().insertHtml(QStringLiteral("<hr>")); editor_->setFocus(); });
    auto date = addTool(insert, tr("Ngày hôm nay"), "wordInsertDate");
    connect(date, &QAction::triggered, this, [this] { auto c = editor_->textCursor(); c.insertText(QLocale().toString(QDate::currentDate(), QLocale::LongFormat)); editor_->setTextCursor(c); editor_->setFocus(); });
    auto symbols = addTool(insert, tr("Ký hiệu"), "wordSymbols"); connect(symbols, &QAction::triggered, this, [this] { showSymbols(); });
    insert->addSeparator();
    const auto tableAction = [this, insert](const QString &text, const char *id, std::function<void(QTextTable *, const QTextTableCell &)> fn) {
        auto action = addTool(insert, text, QLatin1String(id));
        connect(action, &QAction::triggered, this, [this, fn] {
            auto table = currentTable(); if (!table) { statusBar()->showMessage(tr("Hãy đặt con trỏ trong một bảng."), 4000); return; }
            fn(table, table->cellAt(editor_->textCursor())); editor_->setFocus();
        });
    };
    tableAction(tr("+ Hàng"), "wordTableAddRow", [](QTextTable *t, const QTextTableCell &c) { t->insertRows(c.row() + 1, 1); });
    tableAction(tr("+ Cột"), "wordTableAddColumn", [](QTextTable *t, const QTextTableCell &c) { t->insertColumns(c.column() + 1, 1); });
    tableAction(tr("− Hàng"), "wordTableDeleteRow", [this](QTextTable *t, const QTextTableCell &c) { if (t->rows() > 1) t->removeRows(c.row(), 1); else statusBar()->showMessage(tr("Không thể xóa hàng cuối cùng."), 4000); });
    tableAction(tr("− Cột"), "wordTableDeleteColumn", [this](QTextTable *t, const QTextTableCell &c) { if (t->columns() > 1) t->removeColumns(c.column(), 1); else statusBar()->showMessage(tr("Không thể xóa cột cuối cùng."), 4000); });
    tableAction(tr("Gộp ô"), "wordTableMerge", [this](QTextTable *t, const QTextTableCell &) { auto c = editor_->textCursor(); if (c.hasComplexSelection()) t->mergeCells(c); else statusBar()->showMessage(tr("Hãy kéo chọn nhiều ô để gộp."), 4000); });
    tableAction(tr("Tách ô"), "wordTableSplit", [](QTextTable *t, const QTextTableCell &c) { t->splitCell(c.row(), c.column(), 1, 1); });
    tableAction(tr("Hàng tiêu đề"), "wordTableHeader", [](QTextTable *t, const QTextTableCell &) { auto f = t->format(); f.setHeaderRowCount(f.headerRowCount() ? 0 : 1); t->setFormat(f); });
}

// ---------------------------------------------------------------- Layout
void WordWindow::showPageSetup() {
    QDialog dialog(this); dialog.setObjectName("pageSetupDialog"); dialog.setWindowTitle(tr("Thiết lập trang")); auto layout = new QVBoxLayout(&dialog); auto form = new QFormLayout;
    auto size = new QComboBox(&dialog); size->setObjectName("pageSize"); size->addItems(DocumentSettings::pageSizes()); size->setCurrentText(settings_.pageSize);
    auto orientation = new QComboBox(&dialog); orientation->addItems({tr("Dọc"), tr("Ngang")}); orientation->setCurrentIndex(settings_.landscape ? 1 : 0);
    const auto margin = [&dialog, &form](const QString &label, double value) { auto box = new QDoubleSpinBox(&dialog); box->setRange(0, 50); box->setDecimals(1); box->setSingleStep(0.5); box->setSuffix(QStringLiteral(" mm")); box->setValue(value); form->addRow(label, box); return box; };
    form->addRow(tr("Khổ giấy:"), size); form->addRow(tr("Hướng giấy:"), orientation);
    auto top = margin(tr("Lề trên:"), settings_.marginTop); auto bottom = margin(tr("Lề dưới:"), settings_.marginBottom); auto left = margin(tr("Lề trái:"), settings_.marginLeft); auto right = margin(tr("Lề phải:"), settings_.marginRight);
    auto header = new QLineEdit(settings_.header, &dialog); header->setObjectName("pageHeader"); header->setMaxLength(200); auto footer = new QLineEdit(settings_.footer, &dialog); footer->setObjectName("pageFooter"); footer->setMaxLength(200);
    form->addRow(tr("Đầu trang:"), header); form->addRow(tr("Chân trang:"), footer);
    auto numbers = new QCheckBox(tr("Đánh số trang (chân trang, bên phải)"), &dialog); numbers->setChecked(settings_.pageNumbers); form->addRow(numbers);
    layout->addLayout(form); auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog); layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept); connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;
    auto next = settings_; next.pageSize = size->currentText(); next.landscape = orientation->currentIndex() == 1;
    next.marginTop = top->value(); next.marginBottom = bottom->value(); next.marginLeft = left->value(); next.marginRight = right->value();
    next.header = header->text(); next.footer = footer->text(); next.pageNumbers = numbers->isChecked(); setSettings(next);
}
void WordWindow::buildLayoutTools(QToolBar *layoutBar) {
    const auto menuButton = [layoutBar](const QString &text) { auto button = new QToolButton(layoutBar); button->setText(text); button->setPopupMode(QToolButton::InstantPopup); auto menu = new QMenu(button); button->setMenu(menu); layoutBar->addWidget(button); return menu; };
    auto margins = menuButton(tr("Lề trang"));
    struct Preset { const char *id; QString name; double top, bottom, left, right; };
    const QList<Preset> presets{{"Normal", tr("Bình thường (25 mm)"), 25, 25, 25, 25}, {"Narrow", tr("Hẹp (12,7 mm)"), 12.7, 12.7, 12.7, 12.7}, {"Wide", tr("Rộng"), 25.4, 25.4, 50.8, 50.8}, {"Admin", tr("Văn bản hành chính (trái 30 mm)"), 20, 20, 30, 15}};
    for (const auto &p : presets) {
        auto action = margins->addAction(p.name); action->setObjectName(QStringLiteral("wordMargins%1").arg(QLatin1String(p.id)));
        connect(action, &QAction::triggered, this, [this, p] { auto s = settings_; s.marginTop = p.top; s.marginBottom = p.bottom; s.marginLeft = p.left; s.marginRight = p.right; setSettings(s); });
    }
    auto sizes = menuButton(tr("Khổ giấy"));
    for (const auto &name : DocumentSettings::pageSizes()) {
        auto action = sizes->addAction(name); action->setObjectName(QStringLiteral("wordPageSize%1").arg(name));
        connect(action, &QAction::triggered, this, [this, name] { auto s = settings_; s.pageSize = name; setSettings(s); });
    }
    auto orientation = menuButton(tr("Hướng giấy"));
    auto portrait = orientation->addAction(tr("Dọc")); portrait->setObjectName("wordPortrait"); connect(portrait, &QAction::triggered, this, [this] { auto s = settings_; s.landscape = false; setSettings(s); });
    auto landscape = orientation->addAction(tr("Ngang")); landscape->setObjectName("wordLandscape"); connect(landscape, &QAction::triggered, this, [this] { auto s = settings_; s.landscape = true; setSettings(s); });
    layoutBar->addSeparator();
    auto setup = addTool(layoutBar, tr("Thiết lập trang…"), "wordPageSetup"); connect(setup, &QAction::triggered, this, [this] { showPageSetup(); });
}

// ---------------------------------------------------------------- References
void WordWindow::buildReferenceTools(QToolBar *references) {
    auto toc = addTool(references, tr("Mục lục"), "wordInsertToc");
    connect(toc, &QAction::triggered, this, [this] {
        if (!insertToc(editor_->textCursor(), settings_)) QMessageBox::information(this, tr("Mục lục"), tr("Tài liệu chưa có tiêu đề. Hãy áp dụng kiểu Tiêu đề 1–3 cho các đề mục trước."));
        editor_->setFocus();
    });
    auto update = addTool(references, tr("Cập nhật mục lục"), "wordUpdateToc");
    connect(update, &QAction::triggered, this, [this] { if (!updateToc(*editor_->document(), settings_)) statusBar()->showMessage(tr("Không tìm thấy mục lục (cần một dòng \"Mục lục\" và các dòng \"… số trang\")."), 5000); editor_->setFocus(); });
    references->addSeparator();
    const auto caption = [this, references](const QString &text, const char *id, const QString &label) {
        auto action = addTool(references, text, QLatin1String(id));
        connect(action, &QAction::triggered, this, [this, label] {
            int number = 1; const QRegularExpression pattern(QStringLiteral("^%1 \\d+[:.]").arg(QRegularExpression::escape(label)));
            for (auto b = editor_->document()->begin(); b.isValid(); b = b.next()) if (pattern.match(b.text()).hasMatch()) ++number;
            auto c = editor_->textCursor(); c.beginEditBlock(); c.movePosition(QTextCursor::EndOfBlock); c.insertBlock();
            QTextBlockFormat bf; bf.setAlignment(Qt::AlignHCenter); c.setBlockFormat(bf); QTextCharFormat cf; cf.setFontItalic(true); cf.setFontPointSize(10); c.setBlockCharFormat(cf);
            c.insertText(QStringLiteral("%1 %2: ").arg(label).arg(number), cf); c.endEditBlock(); editor_->setTextCursor(c); editor_->setFocus();
        });
    };
    caption(tr("Chú thích hình"), "wordCaptionFigure", tr("Hình")); caption(tr("Chú thích bảng"), "wordCaptionTable", tr("Bảng"));
}

// ---------------------------------------------------------------- Mailings
void WordWindow::startMailMerge() {
    if (mailRows_.size() < 2) { QMessageBox::information(this, tr("Thư trộn"), tr("Hãy chọn danh sách CSV (dòng đầu là tên trường) trước.")); return; }
    QTextDocument merged; QStringList unknown; QString error;
    if (!mergeDocument(*editor_->document(), mailRows_, merged, unknown, error)) { QMessageBox::warning(this, tr("Thư trộn"), error); return; }
    QFileDialog dialog(this, tr("Lưu tài liệu đã trộn")); dialog.setAcceptMode(QFileDialog::AcceptSave); dialog.setNameFilter(tr("Tài liệu Simhi (*.simhiword)")); dialog.setDefaultSuffix(QStringLiteral("simhiword"));
    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty()) return;
    QByteArray data; const QString path = dialog.selectedFiles().first();
    if (!encode(merged, settings_, data, error) || !Simhi::writeFile(path, data, error)) { QMessageBox::critical(this, tr("Thư trộn"), error); return; }
    QString text = tr("Đã tạo %1 bản tại %2.").arg(mailRows_.size() - 1).arg(QFileInfo(path).fileName());
    if (!unknown.isEmpty()) text += tr("\nTrường không có trong danh sách (giữ nguyên): %1").arg(unknown.join(QStringLiteral(", ")));
    QMessageBox::information(this, tr("Thư trộn"), text);
}
void WordWindow::buildMailTools(QToolBar *mailings) {
    auto list = addTool(mailings, tr("Chọn danh sách CSV…"), "wordMailList");
    connect(list, &QAction::triggered, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Chọn danh sách"), {}, tr("CSV (*.csv)")); if (path.isEmpty()) return;
        QByteArray data; QString error, text; Simhi::CsvRows rows;
        if (!Simhi::readFile(path, data, error) || !decodeUtf8(data, text, error) || !Simhi::parseCsv(text, rows, error)) { QMessageBox::warning(this, tr("Danh sách"), error); return; }
        if (rows.size() < 2) { QMessageBox::warning(this, tr("Danh sách"), tr("Danh sách cần có dòng tiêu đề và ít nhất một bản ghi.")); return; }
        mailRows_ = rows; statusBar()->showMessage(tr("Đã nạp %1 bản ghi. Trường: %2").arg(rows.size() - 1).arg(rows.first().join(QStringLiteral(", "))), 8000);
    });
    auto field = addTool(mailings, tr("Chèn trường…"), "wordInsertField");
    connect(field, &QAction::triggered, this, [this] {
        if (mailRows_.isEmpty()) { QMessageBox::information(this, tr("Chèn trường"), tr("Hãy chọn danh sách CSV trước.")); return; }
        bool ok = false; const auto name = QInputDialog::getItem(this, tr("Chèn trường"), tr("Trường:"), mailRows_.first(), 0, false, &ok);
        if (!ok || name.trimmed().isEmpty()) return;
        auto c = editor_->textCursor(); c.insertText(QStringLiteral("{{%1}}").arg(name.trimmed())); editor_->setTextCursor(c); editor_->setFocus();
    });
    auto finish = addTool(mailings, tr("Hoàn tất & trộn…"), "wordMailMerge"); connect(finish, &QAction::triggered, this, [this] { startMailMerge(); });
}

// ---------------------------------------------------------------- Review
void WordWindow::showStats() {
    const auto s = countText(editor_->toPlainText()); const int pages = pageCount(*editor_->document(), settings_);
    QMessageBox::information(this, tr("Thống kê"), tr("Trang: %1\nTừ: %2\nKý tự (có khoảng trắng): %3\nKý tự (không khoảng trắng): %4\nĐoạn: %5\nCâu: %6\nThời gian đọc: khoảng %7 phút")
        .arg(pages).arg(s.words).arg(s.characters).arg(s.charactersNoSpaces).arg(s.paragraphs).arg(s.sentences).arg(readingMinutes(s.words)));
}
void WordWindow::buildReviewTools(QToolBar *review) {
    review->addSeparator();
    auto spellToggle = addTool(review, tr("Chính tả (gạch chân)"), "wordSpellCheck");
    spellToggle->setCheckable(true);
    connect(spellToggle, &QAction::triggered, this, [this](bool on) {
        if (spellHighlighter_) spellHighlighter_->setEnabled(on);
    });
    auto spellDialog = addTool(review, tr("Kiểm tra chính tả…"), "wordSpellDialog", QKeySequence(Qt::Key_F7));
    connect(spellDialog, &QAction::triggered, this, [this] { showSpellCheckDialog(this, editor_, spellChecker_); });
    review->addSeparator();
    auto stats = addTool(review, tr("Thống kê"), "wordStats"); connect(stats, &QAction::triggered, this, [this] { showStats(); });
    auto goal = addTool(review, tr("Mục tiêu số từ…"), "wordGoal");
    connect(goal, &QAction::triggered, this, [this] {
        bool ok = false; const int value = QInputDialog::getInt(this, tr("Mục tiêu số từ"), tr("Số từ (0 = không đặt mục tiêu):"), settings_.wordGoal, 0, 1000000, 100, &ok);
        if (!ok) return; auto s = settings_; s.wordGoal = value; setSettings(s);
    });
}

// ---------------------------------------------------------------- View
void WordWindow::setFocusMode(bool on) {
    menuBar()->setVisible(!on); ribbon_->setVisible(!on); statusBar()->setVisible(!on);
    if (ruler_) ruler_->setVisible(!on);
    if (on && navDock_) navDock_->hide();
    if (leaveFocus_) leaveFocus_->setEnabled(on);
    if (focusAction_) focusAction_->setChecked(on);
}
void WordWindow::setDarkMode(bool on) {
    darkMode_ = on;
    editor_->setStyleSheet(on ? QStringLiteral("QTextEdit#wordEditor { background: #1f2328; color: #e6e6e6; selection-background-color: #3b6ea5; }") : QString());
    if (ruler_) ruler_->setDarkMode(on);
    applyOfficeTheme();
}
void WordWindow::setFormatMarks(bool on) {
    auto option = editor_->document()->defaultTextOption(); auto flags = option.flags();
    flags.setFlag(QTextOption::ShowTabsAndSpaces, on); flags.setFlag(QTextOption::ShowLineAndParagraphSeparators, on); option.setFlags(flags);
    editor_->document()->setDefaultTextOption(option);
}
void WordWindow::buildViewTools(QToolBar *view) {
    auto reset = addTool(view, tr("100%"), "wordZoomReset"); connect(reset, &QAction::triggered, this, [this] { setZoomPercent(100); });
    view->addSeparator();
    if (navDock_) { auto toggle = navDock_->toggleViewAction(); toggle->setObjectName("wordToggleNavigation"); toggle->setText(tr("Ngăn điều hướng")); view->addAction(toggle); }
    const auto toggleAction = [this, view](const QString &text, const char *id, const std::function<void(bool)> &fn, const QKeySequence &shortcut = {}) {
        auto action = addTool(view, text, QLatin1String(id), shortcut); action->setCheckable(true); connect(action, &QAction::triggered, this, [fn](bool on) { fn(on); }); return action;
    };
    toggleAction(tr("Chế độ tối"), "wordDarkMode", [this](bool on) { setDarkMode(on); });
    toggleAction(tr("Dấu định dạng"), "wordFormatMarks", [this](bool on) { setFormatMarks(on); }, QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_8));
    toggleAction(tr("Chế độ đọc"), "wordReadMode", [this](bool on) { editor_->setReadOnly(on); });
    focusAction_ = toggleAction(tr("Tập trung"), "wordFocusMode", [this](bool on) { setFocusMode(on); }, QKeySequence(Qt::Key_F11));
    leaveFocus_ = new QAction(this); leaveFocus_->setShortcut(QKeySequence(Qt::Key_Escape)); leaveFocus_->setEnabled(false); addAction(leaveFocus_);
    connect(leaveFocus_, &QAction::triggered, this, [this] { setFocusMode(false); });
}
void WordWindow::refreshNavigation() {
    nav_->clear(); QList<QTreeWidgetItem *> stack;
    for (const auto &h : headings(*editor_->document())) {
        auto item = new QTreeWidgetItem(QStringList(h.text)); item->setData(0, Qt::UserRole, h.position); item->setData(0, Qt::UserRole + 1, h.level);
        while (!stack.isEmpty() && stack.last()->data(0, Qt::UserRole + 1).toInt() >= h.level) stack.removeLast();
        if (stack.isEmpty()) nav_->addTopLevelItem(item); else stack.last()->addChild(item);
        stack.append(item);
    }
    nav_->expandAll();
}
void WordWindow::buildNavigation() {
    navDock_ = new QDockWidget(tr("Điều hướng"), this); navDock_->setObjectName("wordNavigationDock");
    nav_ = new QTreeWidget(navDock_); nav_->setObjectName("wordNavigationTree"); nav_->setHeaderHidden(true); navDock_->setWidget(nav_);
    addDockWidget(Qt::LeftDockWidgetArea, navDock_); navDock_->hide();
    connect(navDock_, &QDockWidget::visibilityChanged, this, [this](bool visible) { if (visible) refreshNavigation(); });
    connect(nav_, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item) {
        auto cursor = editor_->textCursor(); cursor.setPosition(qBound(0, item->data(0, Qt::UserRole).toInt(), editor_->document()->characterCount() - 1));
        editor_->setTextCursor(cursor); editor_->ensureCursorVisible(); editor_->setFocus();
    });
}

// ---------------------------------------------------------------- File menu
void WordWindow::applyTemplate(const Template &t) {
    if (!confirmDiscard()) return;
    editor_->setHtml(t.html); editor_->document()->clearUndoRedoStacks(); settings_ = {}; resetToUntitled(); updateStatus(); refreshNavigation();
}
void WordWindow::exportAs(const QString &kind) {
    struct Kind { QString ext, label; }; const QHash<QString, Kind> kinds{{"pdf", {"pdf", tr("PDF")}}, {"docx", {"docx", tr("Word (DOCX)")}}, {"html", {"html", tr("HTML")}}, {"md", {"md", tr("Markdown")}}, {"odt", {"odt", tr("OpenDocument (ODT)")}}};
    const auto info = kinds.value(kind); if (info.ext.isEmpty()) return;
    QFileDialog dialog(this, tr("Xuất %1").arg(info.label)); dialog.setAcceptMode(QFileDialog::AcceptSave); dialog.setNameFilter(QStringLiteral("%1 (*.%2)").arg(info.label, info.ext)); dialog.setDefaultSuffix(info.ext);
    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty()) return;
    const QString path = dialog.selectedFiles().first();
    if (QFileInfo(path).suffix().compare(info.ext, Qt::CaseInsensitive) != 0) { QMessageBox::warning(this, tr("Xuất tệp"), tr("Hãy chọn phần mở rộng .%1.").arg(info.ext)); return; }
    QByteArray data; QString error; const auto &doc = *editor_->document(); bool ok = false;
    if (kind == QLatin1String("pdf")) ok = exportPdf(doc, settings_, data, error);
    else if (kind == QLatin1String("docx")) ok = exportDocx(doc, settings_, data, error);
    else if (kind == QLatin1String("html")) ok = exportHtml(doc, data, error);
    else if (kind == QLatin1String("md")) { data = exportMarkdown(doc); ok = true; }
    else ok = exportOdt(doc, data, error);
    if (!ok || !Simhi::writeFile(path, data, error)) { QMessageBox::critical(this, tr("Xuất tệp"), error); return; }
    statusBar()->showMessage(tr("Đã xuất %1").arg(QFileInfo(path).fileName()), 4000);
}
void WordWindow::printDocumentDialog() {
    QPrinter printer(QPrinter::HighResolution); printer.setPageLayout(settings_.pageLayout());
    QPrintDialog dialog(&printer, this); if (dialog.exec() != QDialog::Accepted) return;
    QString error; if (!printDocument(*editor_->document(), settings_, printer, error)) QMessageBox::critical(this, tr("In"), error);
}
void WordWindow::buildFileMenu() {
    auto file = menuBar()->actions().first()->menu(); const auto existing = file->actions(); QAction *before = existing.at(existing.size() - 2); // separator before "Đóng"
    auto templatesMenu = new QMenu(tr("Tạo từ mẫu"), file); file->insertMenu(before, templatesMenu);
    for (const auto &t : templates()) {
        auto action = templatesMenu->addAction(t.title); action->setObjectName(QStringLiteral("wordTemplate_%1").arg(t.id));
        connect(action, &QAction::triggered, this, [this, t] { applyTemplate(t); });
    }
    auto exportMenu = new QMenu(tr("Xuất"), file); file->insertMenu(before, exportMenu);
    const QList<QPair<QString, const char *>> exports{{QStringLiteral("pdf"), "wordExportPdf"}, {QStringLiteral("docx"), "wordExportDocx"}, {QStringLiteral("html"), "wordExportHtml"}, {QStringLiteral("md"), "wordExportMd"}, {QStringLiteral("odt"), "wordExportOdt"}};
    for (const auto &e : exports) {
        auto action = exportMenu->addAction(tr("Xuất %1…").arg(e.first.toUpper())); action->setObjectName(QLatin1String(e.second));
        const QString kind = e.first; connect(action, &QAction::triggered, this, [this, kind] { exportAs(kind); });
    }
    auto recover = new QAction(tr("Khôi phục bản lưu tự động…"), file); recover->setObjectName("wordRecoverDrafts");
    file->insertAction(before, recover); connect(recover, &QAction::triggered, this, [this] { showRecoveryDialog(); });
    auto setup = new QAction(tr("Thiết lập trang…"), file); file->insertAction(before, setup); connect(setup, &QAction::triggered, this, [this] { showPageSetup(); });
    auto print = new QAction(tr("In…"), file); print->setObjectName("wordPrint"); print->setShortcut(QKeySequence::Print); file->insertAction(before, print);
    connect(print, &QAction::triggered, this, [this] { printDocumentDialog(); });
    file->insertSeparator(before);
}

// ---------------------------------------------------------------- Find & replace
void WordWindow::showFindReplace() {
    QDialog dialog(this); dialog.setObjectName("findReplaceDialog"); dialog.setWindowTitle(tr("Tìm và thay thế"));
    auto layout = new QVBoxLayout(&dialog); auto form = new QFormLayout;
    auto query = new QLineEdit(&dialog); query->setObjectName("findQuery"); auto replacement = new QLineEdit(&dialog); replacement->setObjectName("replaceText");
    form->addRow(tr("Tìm:"), query); form->addRow(tr("Thay bằng:"), replacement); layout->addLayout(form);
    auto matchCase = new QCheckBox(tr("Phân biệt hoa/thường"), &dialog); matchCase->setObjectName("findCase");
    auto wholeWord = new QCheckBox(tr("Cả từ"), &dialog); wholeWord->setObjectName("findWhole");
    auto useRegex = new QCheckBox(tr("Biểu thức chính quy"), &dialog); useRegex->setObjectName("findRegex");
    auto options = new QHBoxLayout; options->addWidget(matchCase); options->addWidget(wholeWord); options->addWidget(useRegex); layout->addLayout(options);
    auto message = new QLabel(&dialog); layout->addWidget(message);
    auto buttons = new QHBoxLayout; auto previous = new QPushButton(tr("Tìm trước"), &dialog); previous->setObjectName("findPrevious"); auto next = new QPushButton(tr("Tìm tiếp"), &dialog); next->setObjectName("findNext");
    auto replace = new QPushButton(tr("Thay"), &dialog); replace->setObjectName("replaceOne"); auto all = new QPushButton(tr("Thay tất cả"), &dialog); all->setObjectName("replaceAll"); auto close = new QPushButton(tr("Đóng"), &dialog);
    for (auto b : {previous, next, replace, all, close}) buttons->addWidget(b);
    layout->addLayout(buttons);
    const auto regexOptions = [matchCase] { return matchCase->isChecked() ? QRegularExpression::NoPatternOption : QRegularExpression::CaseInsensitiveOption; };
    const auto queryOk = [query, useRegex, message, regexOptions] {
        if (query->text().isEmpty()) { message->setText(tr("Nhập nội dung cần tìm.")); return false; }
        if (useRegex->isChecked()) {
            const QRegularExpression re(query->text(), regexOptions());
            if (!re.isValid()) { message->setText(tr("Biểu thức không hợp lệ: %1").arg(re.errorString())); return false; }
            if (re.match(QString()).hasMatch()) { message->setText(tr("Biểu thức không được khớp chuỗi rỗng.")); return false; }
        }
        return true;
    };
    const auto locate = [this, query, matchCase, wholeWord, useRegex, regexOptions](const QTextCursor &from, bool backward) -> QTextCursor {
        QTextDocument::FindFlags flags; if (matchCase->isChecked()) flags |= QTextDocument::FindCaseSensitively; if (wholeWord->isChecked()) flags |= QTextDocument::FindWholeWords; if (backward) flags |= QTextDocument::FindBackward;
        if (useRegex->isChecked()) return editor_->document()->find(QRegularExpression(query->text(), regexOptions()), from, flags);
        return editor_->document()->find(query->text(), from, flags);
    };
    const auto step = [this, queryOk, locate, message](bool backward) {
        if (!queryOk()) return;
        auto found = locate(editor_->textCursor(), backward);
        if (found.isNull()) { QTextCursor edge(editor_->document()); edge.movePosition(backward ? QTextCursor::End : QTextCursor::Start); found = locate(edge, backward); }
        if (found.isNull()) { message->setText(tr("Không tìm thấy.")); return; }
        editor_->setTextCursor(found); message->setText(tr("Đã tìm thấy."));
    };
    connect(next, &QPushButton::clicked, &dialog, [step] { step(false); });
    connect(previous, &QPushButton::clicked, &dialog, [step] { step(true); });
    connect(replace, &QPushButton::clicked, &dialog, [this, queryOk, locate, step, replacement] {
        if (!queryOk()) return;
        auto cursor = editor_->textCursor();
        if (cursor.hasSelection()) { // only replace when the selection is itself a match
            QTextCursor probe(editor_->document()); probe.setPosition(cursor.selectionStart()); const auto match = locate(probe, false);
            if (!match.isNull() && match.selectionStart() == cursor.selectionStart() && match.selectionEnd() == cursor.selectionEnd()) { cursor.insertText(replacement->text()); editor_->setTextCursor(cursor); }
        }
        step(false);
    });
    connect(all, &QPushButton::clicked, &dialog, [this, queryOk, locate, replacement, message] {
        if (!queryOk()) return;
        QTextCursor transaction(editor_->document()); transaction.beginEditBlock(); QTextCursor position(editor_->document()); int count = 0;
        while (true) { QTextCursor found = locate(position, false); if (found.isNull() || !found.hasSelection()) break; found.insertText(replacement->text()); position = found; ++count; }
        transaction.endEditBlock(); message->setText(tr("Đã thay %1 kết quả.").arg(count));
    });
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept); dialog.exec();
}

// ---------------------------------------------------------------- AutoSave & Recovery
void WordWindow::triggerAutoSave() {
    if (!autoSave_ || !autoSave_->isReady() || !isDirty()) return;
    QByteArray data; QString error;
    if (!encode(*editor_->document(), settings_, data, error)) return;
    const QString title = currentPath().isEmpty() ? tr("Chưa đặt tên") : QFileInfo(currentPath()).fileName();
    if (autoSave_->saveDraft(sessionId_, currentPath(), title, data, error)) {
        statusBar()->showMessage(tr("Đã tự động lưu"), 2000);
    }
}

void WordWindow::showRecoveryDialog() {
    if (!autoSave_ || !autoSave_->isReady()) {
        QMessageBox::warning(this, tr("Khôi phục"), tr("Cơ sở dữ liệu tự động lưu không khả dụng."));
        return;
    }
    const auto drafts = autoSave_->listDrafts();
    if (drafts.isEmpty()) {
        QMessageBox::information(this, tr("Khôi phục"), tr("Không có bản lưu tự động nào."));
        return;
    }
    QDialog dialog(this); dialog.setObjectName("recoveryDialog"); dialog.setWindowTitle(tr("Khôi phục bản lưu tự động"));
    auto layout = new QVBoxLayout(&dialog);
    auto list = new QListWidget(&dialog);
    for (const auto &d : drafts) {
        const QString timeStr = QDateTime::fromSecsSinceEpoch(d.updatedAt).toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
        const QString label = QStringLiteral("%1 (%2)").arg(d.title.isEmpty() ? tr("Chưa đặt tên") : d.title, timeStr);
        auto item = new QListWidgetItem(label, list);
        item->setData(Qt::UserRole, d.id);
    }
    list->setCurrentRow(0);
    layout->addWidget(list);
    auto buttons = new QHBoxLayout;
    auto btnRestore = new QPushButton(tr("Khôi phục"), &dialog);
    auto btnDelete = new QPushButton(tr("Xóa bản nháp"), &dialog);
    auto btnClose = new QPushButton(tr("Đóng"), &dialog);
    for (auto b : {btnRestore, btnDelete, btnClose}) buttons->addWidget(b);
    layout->addLayout(buttons);

    connect(btnRestore, &QPushButton::clicked, &dialog, [&] {
        const int row = list->currentRow();
        if (row < 0 || row >= drafts.size()) return;
        if (!confirmDiscard()) return;
        DocumentSettings loaded; QString error;
        if (!decode(drafts[row].payload, *editor_->document(), loaded, error)) {
            QMessageBox::critical(&dialog, tr("Khôi phục"), error);
            return;
        }
        settings_ = loaded;
        resetToUntitled();
        markChanged();
        updateStatus();
        refreshNavigation();
        dialog.accept();
    });
    connect(btnDelete, &QPushButton::clicked, &dialog, [&] {
        auto *item = list->currentItem();
        if (!item) return;
        autoSave_->removeDraft(item->data(Qt::UserRole).toString());
        delete item;
    });
    connect(btnClose, &QPushButton::clicked, &dialog, &QDialog::reject);
    dialog.exec();
}

// ---------------------------------------------------------------- Microsoft Word UI Theme & Page Canvas
void WordWindow::applyOfficeTheme() {
    const QString canvasBg = darkMode_ ? QStringLiteral("#14171c") : QStringLiteral("#e6e6e6");
    const QString pageBg = darkMode_ ? QStringLiteral("#1f2328") : QStringLiteral("#ffffff");
    const QString pageBorder = darkMode_ ? QStringLiteral("#30363d") : QStringLiteral("#c8c6c4");

    menuBar()->setStyleSheet(QStringLiteral(
        "QMenuBar { background: #2b579a; color: #ffffff; padding: 2px 6px; font-weight: 500; }"
        "QMenuBar::item { background: transparent; padding: 5px 10px; border-radius: 3px; }"
        "QMenuBar::item:selected { background: #1f4378; }"
        "QMenu { background: #ffffff; color: #323130; border: 1px solid #d2d0ce; padding: 4px; }"
        "QMenu::item { padding: 6px 24px 6px 12px; border-radius: 3px; }"
        "QMenu::item:selected { background: #eff6fc; color: #2b579a; }"));

    if (ribbon_) {
        ribbon_->setStyleSheet(QStringLiteral(
            "QTabWidget#wordRibbon::pane { border-top: 1px solid #d2d0ce; border-bottom: 1px solid #d2d0ce; background: #ffffff; }"
            "QTabWidget#wordRibbon > QTabBar { background: #f3f2f1; }"
            "QTabBar::tab { background: #f3f2f1; color: #323130; padding: 6px 14px; margin: 0 2px; border: none; border-bottom: 3px solid transparent; font-weight: 500; }"
            "QTabBar::tab:hover { background: #edebe9; }"
            "QTabBar::tab:selected { background: #ffffff; color: #2b579a; border-bottom: 3px solid #2b579a; font-weight: 600; }"
            "QToolBar { background: #ffffff; border: none; spacing: 3px; padding: 4px 8px; }"
            "QToolBar::separator { width: 1px; background: #d2d0ce; margin: 4px 6px; }"
            "QToolButton { background: transparent; color: #323130; border: 1px solid transparent; border-radius: 4px; padding: 4px 7px; }"
            "QToolButton:hover { background: #edebe9; border-color: #d2d0ce; }"
            "QToolButton:pressed { background: #e1dfdd; }"
            "QToolButton:checked { background: #cfe4fa; color: #2b579a; border-color: #8cbef5; }"
            "QComboBox, QSpinBox, QFontComboBox { background: #ffffff; color: #323130; border: 1px solid #c8c6c4; border-radius: 3px; padding: 2px 6px; min-height: 22px; }"
            "QComboBox:hover, QSpinBox:hover, QFontComboBox:hover { border-color: #2b579a; }"));
    }

    if (canvas_) {
        canvas_->setStyleSheet(QStringLiteral("QWidget#wordCanvas { background: %1; }").arg(canvasBg));
    }
    if (pageSheet_) {
        pageSheet_->setStyleSheet(QStringLiteral(
            "QFrame#wordPageSheet { background: %1; border: 1px solid %2; border-radius: 2px; }")
            .arg(pageBg, pageBorder));
    }

    statusBar()->setStyleSheet(QStringLiteral(
        "QStatusBar { background: #f3f2f1; color: #323130; border-top: 1px solid #d2d0ce; }"
        "QStatusBar::item { border: none; }"));
}

void WordWindow::updatePageCanvas() {
    if (!pageSheet_ || !ruler_) return;
    const QSizeF mmSize = settings_.pageLayout().pageSize().size(QPageSize::Millimeter);
    const double widthMm = settings_.landscape ? qMax(mmSize.width(), mmSize.height()) : qMin(mmSize.width(), mmSize.height());
    // 96 dpi: 1 mm ≈ 3.7795 px
    const int pagePx = qBound(420, qRound(widthMm * 3.7795 * (zoomPercent_ / 100.0)), 1400);
    const int leftPx = qBound(12, qRound(settings_.marginLeft * 3.7795 * (zoomPercent_ / 100.0)), pagePx / 3);
    const int rightPx = qBound(12, qRound(settings_.marginRight * 3.7795 * (zoomPercent_ / 100.0)), pagePx / 3);

    pageSheet_->setFixedWidth(pagePx);
    if (auto *lay = pageSheet_->layout()) {
        lay->setContentsMargins(leftPx, 24, rightPx, 24);
    }
    ruler_->setFixedWidth(pagePx);
    ruler_->setMarginsPx(leftPx, rightPx);
    ruler_->setZoomPercent(zoomPercent_);
}

void WordWindow::setZoomPercent(int percent) {
    const int clamped = qBound(50, percent, 200);
    if (clamped == zoomPercent_) return;
    zoomPercent_ = clamped;
    QFont f = editor_->font();
    f.setPointSizeF(12.0 * (zoomPercent_ / 100.0));
    editor_->setFont(f);
    if (zoomSlider_) {
        QSignalBlocker b(zoomSlider_);
        zoomSlider_->setValue(zoomPercent_);
    }
    if (zoomLabel_) {
        zoomLabel_->setText(QStringLiteral("%1%").arg(zoomPercent_));
    }
    updatePageCanvas();
}
