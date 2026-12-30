#include "SimhiWord/WordWindow.h"
#include "SimhiWord/WordDocx.h"
#include "SimhiWord/WordDocument.h"
#include "SimhiWord/WordPageEdit.h"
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
#include <QActionGroup>
#include <QCompleter>
#include <QDoubleValidator>
#include <QFontComboBox>
#include <QLineEdit>
#include <QImageReader>
#include <QScrollArea>
#include <QScrollBar>
#include <QUrl>
#include <QUuid>
#include <QWheelEvent>
#include <QtMath>
#include "SimhiWord/WordPageEdit.h"
#include "SimhiWord/WordRibbon.h"
#include "SimhiWord/WordIcons.h"
#include "SimhiWord/WordImage.h"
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
    if (watched == this && event->type() == QEvent::WindowTitleChange && titleLabel_) titleLabel_->setText(windowTitle());
    if (watched == editor_->viewport()) {
        if (event->type() == QEvent::MouseButtonRelease) applyPainter(true);
        if (event->type() == QEvent::Wheel && (static_cast<QWheelEvent *>(event)->modifiers() & Qt::ControlModifier)) {
            setZoomPercent(zoomPercent_ + (static_cast<QWheelEvent *>(event)->angleDelta().y() > 0 ? 10 : -10)); return true;
        }
    }
    if (scroll_ && watched == scroll_->viewport() && (event->type() == QEvent::Resize || event->type() == QEvent::Show)) positionRuler();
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
void WordWindow::applyFontSize(double points) {
    if (points < 1 || points > 400 || syncingFormat_) return;
    if (qFuzzyCompare(editor_->currentCharFormat().fontPointSize() + 1, points + 1)) return;
    QTextCharFormat f; f.setFontPointSize(points); editor_->mergeCurrentCharFormat(f); editor_->setFocus();
}
void WordWindow::setTextColorValue(const QColor &color) {
    textColor_ = color; if (colorAction_) colorAction_->setIcon(ribbonIcon("wordColor", color));
    modifySelectionFormat([color](QTextCharFormat &f) { f.setForeground(color); });
}
void WordWindow::setHighlightColorValue(const QColor &color) {
    highlightColor_ = color; if (highlightAction_) highlightAction_->setIcon(ribbonIcon("wordHighlight", color));
    modifySelectionFormat([color](QTextCharFormat &f) { f.setBackground(color); });
}
void WordWindow::buildHomeTools(Page *home) {
    // --- Clipboard
    auto clip = home->addGroup(tr("Bảng tạm"));
    auto paste = addTool(tr("Dán"), "wordPaste"); connect(paste, &QAction::triggered, editor_, &QTextEdit::paste);
    auto cut = addTool(tr("Cắt"), "wordCut"); connect(cut, &QAction::triggered, editor_, &QTextEdit::cut);
    auto copy = addTool(tr("Sao chép"), "wordCopy"); connect(copy, &QAction::triggered, editor_, &QTextEdit::copy);
    cut->setEnabled(false); copy->setEnabled(false);
    connect(editor_, &QTextEdit::copyAvailable, cut, &QAction::setEnabled); connect(editor_, &QTextEdit::copyAvailable, copy, &QAction::setEnabled);
    painterAction_ = addTool(tr("Cọ định dạng"), "wordFormatPainter"); painterAction_->setCheckable(true);
    painterAction_->setToolTip(tr("Sao chép định dạng ký tự, rồi chọn văn bản cần áp dụng"));
    connect(painterAction_, &QAction::triggered, this, [this](bool on) {
        if (on) { painterFormat_ = editor_->currentCharFormat(); statusBar()->showMessage(tr("Chọn văn bản cần áp dụng định dạng."), 5000); } else painterFormat_.reset();
    });
    clip->addLarge(paste);
    auto clipCol = clip->addBlock(); clip->addSmall(clipCol, cut, true); clip->addSmall(clipCol, copy, true); clip->addSmall(clipCol, painterAction_, true);

    // --- Font
    auto fontGroup = home->addGroup(tr("Phông chữ"));
    auto fontBlock = fontGroup->addBlock();
    auto row1 = fontGroup->addRow(fontBlock);
    fontBox_ = new QFontComboBox(fontGroup); fontBox_->setObjectName("wordFontFamily"); fontBox_->setToolTip(tr("Phông chữ")); fontBox_->setFixedSize(150, 24); row1->addWidget(fontBox_);
    fontSize_ = new QComboBox(fontGroup); fontSize_->setObjectName("wordFontSize"); fontSize_->setToolTip(tr("Cỡ chữ")); fontSize_->setEditable(true); fontSize_->setFixedSize(52, 24); fontSize_->setInsertPolicy(QComboBox::NoInsert);
    for (const int s : {8, 9, 10, 11, 12, 14, 16, 18, 20, 24, 28, 36, 48, 72}) fontSize_->addItem(QString::number(s));
    fontSize_->lineEdit()->setValidator(new QDoubleValidator(1, 400, 1, fontSize_)); fontSize_->setCurrentText(QStringLiteral("12")); row1->addWidget(fontSize_);
    auto grow = addTool(tr("Tăng cỡ chữ"), "wordGrow"); auto shrink = addTool(tr("Giảm cỡ chữ"), "wordShrink");
    const auto stepSize = [this](int direction) {
        static const QList<double> steps{8, 9, 10, 11, 12, 14, 16, 18, 20, 24, 28, 36, 48, 72};
        double current = editor_->currentCharFormat().fontPointSize(); if (current <= 0) current = fontSize_->currentText().toDouble();
        double next = current + direction;
        if (direction > 0) { for (double s : steps) if (s > current) { next = s; break; } } else { for (int i = steps.size() - 1; i >= 0; --i) if (steps[i] < current) { next = steps[i]; break; } }
        applyFontSize(qBound(1.0, next, 400.0));
    };
    connect(grow, &QAction::triggered, this, [stepSize] { stepSize(1); }); connect(shrink, &QAction::triggered, this, [stepSize] { stepSize(-1); });
    fontGroup->addSmall(row1, grow, false); fontGroup->addSmall(row1, shrink, false);
    auto caseMenu = new QMenu(fontGroup);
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
    fontGroup->addSmallMenu(row1, tr("Đổi hoa/thường"), ribbonIcon("wordCase"), caseMenu, false);
    auto clear = addTool(tr("Xóa định dạng"), "wordClearFormat"); connect(clear, &QAction::triggered, this, [this] { clearFormatting(editor_->textCursor()); editor_->setFocus(); });
    fontGroup->addSmall(row1, clear, false);

    auto row2 = fontGroup->addRow(fontBlock);
    auto bold = addTool(tr("Đậm"), "wordBold", QKeySequence::Bold); auto italic = addTool(tr("Nghiêng"), "wordItalic", QKeySequence::Italic);
    auto underline = addTool(tr("Gạch chân"), "wordUnderline", QKeySequence::Underline); auto strike = addTool(tr("Gạch ngang"), "wordStrike");
    auto sub = addTool(tr("Chỉ số dưới"), "wordSubscript"); auto sup = addTool(tr("Chỉ số trên"), "wordSuperscript");
    for (auto a : {bold, italic, underline, strike, sub, sup}) a->setCheckable(true);
    connect(bold, &QAction::triggered, this, [this](bool on) { QTextCharFormat f; f.setFontWeight(on ? QFont::Bold : QFont::Normal); editor_->mergeCurrentCharFormat(f); editor_->setFocus(); });
    connect(italic, &QAction::triggered, this, [this](bool on) { QTextCharFormat f; f.setFontItalic(on); editor_->mergeCurrentCharFormat(f); editor_->setFocus(); });
    connect(underline, &QAction::triggered, this, [this](bool on) { QTextCharFormat f; f.setFontUnderline(on); editor_->mergeCurrentCharFormat(f); editor_->setFocus(); });
    connect(strike, &QAction::triggered, this, [this](bool on) { QTextCharFormat f; f.setFontStrikeOut(on); editor_->mergeCurrentCharFormat(f); editor_->setFocus(); });
    connect(sub, &QAction::triggered, this, [this](bool on) { QTextCharFormat f; f.setVerticalAlignment(on ? QTextCharFormat::AlignSubScript : QTextCharFormat::AlignNormal); editor_->mergeCurrentCharFormat(f); editor_->setFocus(); });
    connect(sup, &QAction::triggered, this, [this](bool on) { QTextCharFormat f; f.setVerticalAlignment(on ? QTextCharFormat::AlignSuperScript : QTextCharFormat::AlignNormal); editor_->mergeCurrentCharFormat(f); editor_->setFocus(); });
    for (auto a : {bold, italic, underline, strike, sub, sup}) fontGroup->addSmall(row2, a, false);
    highlightAction_ = addTool(tr("Tô sáng"), "wordHighlight"); highlightAction_->setCheckable(true); highlightAction_->setIcon(ribbonIcon("wordHighlight", highlightColor_));
    connect(highlightAction_, &QAction::triggered, this, [this](bool on) { modifySelectionFormat([this, on](QTextCharFormat &f) { if (on) f.setBackground(highlightColor_); else f.clearBackground(); }); });
    auto highlightMenu = makeColorMenu(fontGroup, [this](const QColor &c) { setHighlightColorValue(c); if (highlightAction_) { QSignalBlocker b(highlightAction_); highlightAction_->setChecked(true); } },
                                       tr("Không tô"), [this] { modifySelectionFormat([](QTextCharFormat &f) { f.clearBackground(); }); if (highlightAction_) { QSignalBlocker b(highlightAction_); highlightAction_->setChecked(false); } });
    fontGroup->addSmall(row2, highlightAction_, false, highlightMenu);
    colorAction_ = addTool(tr("Màu chữ"), "wordColor"); colorAction_->setIcon(ribbonIcon("wordColor", textColor_));
    connect(colorAction_, &QAction::triggered, this, [this] { setTextColorValue(textColor_); });
    auto colorMenu = makeColorMenu(fontGroup, [this](const QColor &c) { setTextColorValue(c); }, tr("Tự động"), [this] { modifySelectionFormat([](QTextCharFormat &f) { f.clearForeground(); }); });
    fontGroup->addSmall(row2, colorAction_, false, colorMenu);

    connect(fontBox_, &QFontComboBox::currentFontChanged, this, [this](const QFont &f) { if (syncingFormat_) return; QTextCharFormat fmt; fmt.setFontFamilies({f.family()}); editor_->mergeCurrentCharFormat(fmt); editor_->setFocus(); });
    connect(fontSize_, &QComboBox::activated, this, [this] { applyFontSize(fontSize_->currentText().toDouble()); });
    connect(fontSize_->lineEdit(), &QLineEdit::returnPressed, this, [this] { applyFontSize(fontSize_->currentText().toDouble()); });
    connect(editor_, &QTextEdit::currentCharFormatChanged, this, [=](const QTextCharFormat &f) {
        syncingFormat_ = true;
        bold->setChecked(f.fontWeight() >= QFont::Bold); italic->setChecked(f.fontItalic()); underline->setChecked(f.fontUnderline()); strike->setChecked(f.fontStrikeOut());
        sub->setChecked(f.verticalAlignment() == QTextCharFormat::AlignSubScript); sup->setChecked(f.verticalAlignment() == QTextCharFormat::AlignSuperScript);
        highlightAction_->setChecked(f.hasProperty(QTextFormat::BackgroundBrush));
        { QSignalBlocker b1(fontBox_), b2(fontSize_); fontBox_->setCurrentFont(f.font()); if (f.fontPointSize() > 0) fontSize_->setCurrentText(QString::number(f.fontPointSize(), 'g', 4)); }
        syncingFormat_ = false;
    });

    // --- Paragraph
    auto para = home->addGroup(tr("Đoạn văn"));
    auto paraBlock = para->addBlock();
    auto p1 = para->addRow(paraBlock);
    auto bullets = addTool(tr("Danh sách dấu đầu dòng"), "wordBullets"); auto numbered = addTool(tr("Danh sách đánh số"), "wordNumbered");
    connect(bullets, &QAction::triggered, this, [this] { editor_->textCursor().createList(QTextListFormat::ListDisc); editor_->setFocus(); });
    connect(numbered, &QAction::triggered, this, [this] { editor_->textCursor().createList(QTextListFormat::ListDecimal); editor_->setFocus(); });
    auto less = addTool(tr("Giảm thụt lề"), "wordIndentLess"); auto more = addTool(tr("Tăng thụt lề"), "wordIndentMore");
    connect(less, &QAction::triggered, this, [this] { forEachSelectedBlock([](QTextCursor &c) { auto f = c.blockFormat(); f.setIndent(qMax(0, f.indent() - 1)); c.setBlockFormat(f); }); });
    connect(more, &QAction::triggered, this, [this] { forEachSelectedBlock([](QTextCursor &c) { auto f = c.blockFormat(); f.setIndent(qMin(8, f.indent() + 1)); c.setBlockFormat(f); }); });
    auto marks = addTool(tr("Hiện/ẩn dấu định dạng"), "wordFormatMarks", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_8)); marks->setCheckable(true);
    connect(marks, &QAction::triggered, this, [this](bool on) { setFormatMarks(on); });
    for (auto a : {bullets, numbered, less, more, marks}) para->addSmall(p1, a, false);
    auto p2 = para->addRow(paraBlock);
    auto alignGroup = new QActionGroup(this); QList<QPair<Qt::Alignment, QAction *>> aligns;
    const auto align = [&](const QString &name, const QString &id, Qt::Alignment alignment) {
        auto action = addTool(name, id); action->setCheckable(true); alignGroup->addAction(action); aligns.append({alignment, action});
        connect(action, &QAction::triggered, this, [this, alignment] { editor_->setAlignment(alignment); editor_->setFocus(); }); para->addSmall(p2, action, false);
    };
    align(tr("Căn trái"), "wordAlignLeft", Qt::AlignLeft); align(tr("Căn giữa"), "wordAlignCenter", Qt::AlignHCenter); align(tr("Căn phải"), "wordAlignRight", Qt::AlignRight); align(tr("Căn đều"), "wordAlignJustify", Qt::AlignJustify);
    const auto syncAlign = [this, aligns] {
        const auto a = editor_->alignment();
        for (const auto &pair : aligns) pair.second->setChecked((pair.first == Qt::AlignLeft && (a & Qt::AlignLeft)) || (pair.first != Qt::AlignLeft && (a & pair.first)));
    };
    connect(editor_, &QTextEdit::cursorPositionChanged, this, syncAlign); syncAlign();
    auto spacingMenu = new QMenu(para);
    for (const int percent : {100, 115, 150, 200}) {
        auto action = spacingMenu->addAction(QLocale().toString(percent / 100.0, 'f', percent == 115 ? 2 : 1)); action->setObjectName(QStringLiteral("wordLineSpacing%1").arg(percent));
        connect(action, &QAction::triggered, this, [this, percent] { forEachSelectedBlock([percent](QTextCursor &c) { auto f = c.blockFormat(); f.setLineHeight(percent, QTextBlockFormat::ProportionalHeight); c.setBlockFormat(f); }); });
    }
    spacingMenu->addSeparator();
    for (const int points : {0, 6, 12}) {
        auto action = spacingMenu->addAction(tr("%1 pt sau đoạn").arg(points)); action->setObjectName(QStringLiteral("wordSpaceAfter%1").arg(points));
        connect(action, &QAction::triggered, this, [this, points] { forEachSelectedBlock([points](QTextCursor &c) { auto f = c.blockFormat(); f.setBottomMargin(points); c.setBlockFormat(f); }); });
    }
    para->addSmallMenu(p2, tr("Giãn dòng và khoảng cách đoạn"), ribbonIcon("wordLineSpacing"), spacingMenu, false);

    // --- Styles (the combo box is the model; the gallery is its face)
    auto styleGroup = home->addGroup(tr("Kiểu"));
    styles_ = new QComboBox(styleGroup); styles_->setObjectName("wordStyles"); styles_->setToolTip(tr("Kiểu đoạn")); styles_->hide();
    styles_->addItems({tr("Văn bản thường"), tr("Tiêu đề 1"), tr("Tiêu đề 2"), tr("Tiêu đề 3"), tr("Tựa đề"), tr("Phụ đề"), tr("Trích dẫn")});
    connect(styles_, &QComboBox::activated, this, [this](int index) { applyStyleIndex(index); editor_->setFocus(); });
    styleGroup->addWidget(makeStyleGallery(styles_, styleGroup));

    // --- Editing
    auto editing = home->addGroup(tr("Chỉnh sửa"));
    auto find = addTool(tr("Tìm và thay thế"), "wordFind", QKeySequence::Find); connect(find, &QAction::triggered, this, [this] { showFindReplace(); });
    editing->addLarge(find);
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
void WordWindow::insertTable(int rows, int columns) {
    QTextTableFormat f; f.setBorder(1); f.setCellPadding(5); f.setCellSpacing(0); f.setWidth(QTextLength(QTextLength::PercentageLength, 100));
    editor_->textCursor().insertTable(rows, columns, f); editor_->setFocus();
}
void WordWindow::buildInsertTools(Page *insert) {
    auto pages = insert->addGroup(tr("Trang"));
    auto pageBreak = addTool(tr("Ngắt trang"), "wordPageBreak", QKeySequence(Qt::CTRL | Qt::Key_Return)); connect(pageBreak, &QAction::triggered, this, [this] { insertPageBreak(); });
    pages->addLarge(pageBreak);

    auto tables = insert->addGroup(tr("Bảng"));
    auto tableMenu = makeTableGridMenu(tables, [this](int rows, int cols) { insertTable(rows, cols); }, [this] {
        bool ok = false; int rows = QInputDialog::getInt(this, tr("Chèn bảng"), tr("Số hàng:"), 3, 1, 50, 1, &ok); if (!ok) return;
        int cols = QInputDialog::getInt(this, tr("Chèn bảng"), tr("Số cột:"), 3, 1, 20, 1, &ok); if (!ok) return;
        insertTable(rows, cols);
    });
    tables->addLargeMenu(tr("Bảng"), ribbonIcon("wordInsertTable"), tableMenu);

    auto illustrations = insert->addGroup(tr("Hình minh họa"));
    auto image = addTool(tr("Ảnh"), "wordInsertImage");
    connect(image, &QAction::triggered, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Chèn ảnh"), {}, tr("Ảnh (*.png *.jpg *.jpeg *.bmp *.gif *.webp)")); if (path.isEmpty()) return;
        QImageReader reader(path); reader.setAutoTransform(true); const auto dimensions = reader.size();
        if (!dimensions.isValid() || qint64(dimensions.width()) * dimensions.height() > 40000000) { QMessageBox::warning(this, tr("Chèn ảnh"), tr("Ảnh không hợp lệ hoặc quá lớn (tối đa 40 triệu pixel).")); return; }
        const QImage picture = reader.read(); if (picture.isNull()) { QMessageBox::warning(this, tr("Chèn ảnh"), reader.errorString()); return; }
        const QString name = QStringLiteral("simhi-image:/%1.png").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
        editor_->document()->addResource(QTextDocument::ImageResource, QUrl(name), picture);
        QTextImageFormat format; format.setName(name); const int width = qMin(picture.width(), 500); format.setWidth(width); format.setHeight(double(width) * picture.height() / picture.width()); editor_->textCursor().insertImage(format); editor_->setFocus();
    });
    illustrations->addLarge(image);

    auto links = insert->addGroup(tr("Liên kết"));
    auto link = addTool(tr("Liên kết"), "wordInsertLink", QKeySequence(Qt::CTRL | Qt::Key_K));
    connect(link, &QAction::triggered, this, [this] {
        auto cursor = editor_->textCursor(); const QString selected = cursor.selectedText(); bool ok = false;
        const auto address = QInputDialog::getText(this, tr("Chèn liên kết"), tr("Địa chỉ URL (https, http hoặc mailto):"), QLineEdit::Normal, {}, &ok).trimmed(); if (!ok || address.isEmpty()) return;
        const QUrl url(address); if (!url.isValid() || (url.scheme() != QStringLiteral("https") && url.scheme() != QStringLiteral("http") && url.scheme() != QStringLiteral("mailto"))) { QMessageBox::warning(this, tr("Liên kết"), tr("Địa chỉ không hợp lệ hoặc không được hỗ trợ.")); return; }
        QTextCharFormat format; format.setAnchor(true); format.setAnchorHref(url.toString()); format.setForeground(QColor("#295fb8")); format.setFontUnderline(true);
        cursor.insertText(selected.isEmpty() ? address : selected, format); editor_->setTextCursor(cursor); editor_->setFocus();
    });
    links->addLarge(link);

    auto headerFooter = insert->addGroup(tr("Đầu trang và chân trang"));
    auto header = addTool(tr("Đầu trang"), "wordHeader"); auto footer = addTool(tr("Chân trang"), "wordFooter");
    auto number = addTool(tr("Số trang"), "wordPageNumber"); number->setCheckable(true); number->setChecked(settings_.pageNumbers);
    connect(header, &QAction::triggered, this, [this] {
        bool ok = false; const auto text = QInputDialog::getText(this, tr("Đầu trang"), tr("Nội dung đầu trang (hiện khi xuất PDF hoặc in):"), QLineEdit::Normal, settings_.header, &ok); if (!ok) return;
        auto s = settings_; s.header = text.left(200); setSettings(s);
    });
    connect(footer, &QAction::triggered, this, [this] {
        bool ok = false; const auto text = QInputDialog::getText(this, tr("Chân trang"), tr("Nội dung chân trang (hiện khi xuất PDF hoặc in):"), QLineEdit::Normal, settings_.footer, &ok); if (!ok) return;
        auto s = settings_; s.footer = text.left(200); setSettings(s);
    });
    connect(number, &QAction::triggered, this, [this](bool on) { auto s = settings_; s.pageNumbers = on; setSettings(s); });
    auto hfBlock = headerFooter->addBlock();
    for (auto a : {header, footer, number}) headerFooter->addSmall(hfBlock, a, true);

    auto symbolsGroup = insert->addGroup(tr("Ký hiệu"));
    auto symbols = addTool(tr("Ký hiệu"), "wordSymbols"); connect(symbols, &QAction::triggered, this, [this] { showSymbols(); });
    auto date = addTool(tr("Ngày hôm nay"), "wordInsertDate");
    connect(date, &QAction::triggered, this, [this] { auto c = editor_->textCursor(); c.insertText(QLocale().toString(QDate::currentDate(), QLocale::LongFormat)); editor_->setTextCursor(c); editor_->setFocus(); });
    auto rule = addTool(tr("Đường kẻ ngang"), "wordHorizontalRule"); connect(rule, &QAction::triggered, this, [this] { editor_->textCursor().insertHtml(QStringLiteral("<hr>")); editor_->setFocus(); });
    symbolsGroup->addLarge(symbols);
    auto symBlock = symbolsGroup->addBlock(); symbolsGroup->addSmall(symBlock, date, true); symbolsGroup->addSmall(symBlock, rule, true);
}

// ---------------------------------------------------------------- Table layout (contextual tab)
void WordWindow::buildTableTools(Page *table) {
    const auto make = [this](const QString &text, const char *id, std::function<void(QTextTable *, const QTextTableCell &)> fn) {
        auto action = addTool(text, QLatin1String(id));
        connect(action, &QAction::triggered, this, [this, fn] {
            auto t = currentTable(); if (!t) { statusBar()->showMessage(tr("Hãy đặt con trỏ trong một bảng."), 4000); return; }
            fn(t, t->cellAt(editor_->textCursor())); editor_->setFocus();
        });
        return action;
    };
    auto addRow = make(tr("Thêm hàng bên dưới"), "wordTableAddRow", [](QTextTable *t, const QTextTableCell &c) { t->insertRows(c.row() + 1, 1); });
    auto addCol = make(tr("Thêm cột bên phải"), "wordTableAddColumn", [](QTextTable *t, const QTextTableCell &c) { t->insertColumns(c.column() + 1, 1); });
    auto delRow = make(tr("Xóa hàng"), "wordTableDeleteRow", [this](QTextTable *t, const QTextTableCell &c) { if (t->rows() > 1) t->removeRows(c.row(), 1); else statusBar()->showMessage(tr("Không thể xóa hàng cuối cùng."), 4000); });
    auto delCol = make(tr("Xóa cột"), "wordTableDeleteColumn", [this](QTextTable *t, const QTextTableCell &c) { if (t->columns() > 1) t->removeColumns(c.column(), 1); else statusBar()->showMessage(tr("Không thể xóa cột cuối cùng."), 4000); });
    auto merge = make(tr("Gộp ô"), "wordTableMerge", [this](QTextTable *t, const QTextTableCell &) { auto c = editor_->textCursor(); if (c.hasComplexSelection()) t->mergeCells(c); else statusBar()->showMessage(tr("Hãy kéo chọn nhiều ô để gộp."), 4000); });
    auto split = make(tr("Tách ô"), "wordTableSplit", [](QTextTable *t, const QTextTableCell &c) { t->splitCell(c.row(), c.column(), 1, 1); });
    auto head = make(tr("Hàng tiêu đề"), "wordTableHeader", [](QTextTable *t, const QTextTableCell &) { auto f = t->format(); f.setHeaderRowCount(f.headerRowCount() ? 0 : 1); t->setFormat(f); });
    auto rowsCols = table->addGroup(tr("Hàng và cột"));
    auto b1 = rowsCols->addBlock(); rowsCols->addSmall(b1, addRow, true); rowsCols->addSmall(b1, addCol, true);
    auto b2 = rowsCols->addBlock(); rowsCols->addSmall(b2, delRow, true); rowsCols->addSmall(b2, delCol, true);
    auto merging = table->addGroup(tr("Hợp nhất"));
    merging->addLarge(merge); merging->addLarge(split);
    auto options = table->addGroup(tr("Tùy chọn bảng"));
    options->addLarge(head);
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
void WordWindow::buildLayoutTools(Page *layoutPage) {
    auto group = layoutPage->addGroup(tr("Thiết lập trang"));
    auto margins = new QMenu(group);
    struct Preset { const char *id; QString name; double top, bottom, left, right; };
    const QList<Preset> presets{{"Normal", tr("Bình thường (25 mm)"), 25, 25, 25, 25}, {"Narrow", tr("Hẹp (12,7 mm)"), 12.7, 12.7, 12.7, 12.7}, {"Wide", tr("Rộng"), 25.4, 25.4, 50.8, 50.8}, {"Admin", tr("Văn bản hành chính (trái 30 mm)"), 20, 20, 30, 15}};
    for (const auto &p : presets) {
        auto action = margins->addAction(p.name); action->setObjectName(QStringLiteral("wordMargins%1").arg(QLatin1String(p.id)));
        connect(action, &QAction::triggered, this, [this, p] { auto s = settings_; s.marginTop = p.top; s.marginBottom = p.bottom; s.marginLeft = p.left; s.marginRight = p.right; setSettings(s); });
    }
    margins->addSeparator();
    auto custom = margins->addAction(tr("Lề tùy chỉnh…")); connect(custom, &QAction::triggered, this, [this] { showPageSetup(); });
    group->addLargeMenu(tr("Lề"), ribbonIcon("wordMargins"), margins);
    auto orientation = new QMenu(group);
    auto portrait = orientation->addAction(tr("Dọc")); portrait->setObjectName("wordPortrait"); connect(portrait, &QAction::triggered, this, [this] { auto s = settings_; s.landscape = false; setSettings(s); });
    auto landscape = orientation->addAction(tr("Ngang")); landscape->setObjectName("wordLandscape"); connect(landscape, &QAction::triggered, this, [this] { auto s = settings_; s.landscape = true; setSettings(s); });
    group->addLargeMenu(tr("Hướng giấy"), ribbonIcon("wordOrientation"), orientation);
    auto sizes = new QMenu(group);
    for (const auto &name : DocumentSettings::pageSizes()) {
        auto action = sizes->addAction(name); action->setObjectName(QStringLiteral("wordPageSize%1").arg(name));
        connect(action, &QAction::triggered, this, [this, name] { auto s = settings_; s.pageSize = name; setSettings(s); });
    }
    group->addLargeMenu(tr("Khổ giấy"), ribbonIcon("wordPageSize"), sizes);
    auto setup = addTool(tr("Thiết lập trang…"), "wordPageSetup"); connect(setup, &QAction::triggered, this, [this] { showPageSetup(); });
    group->addLarge(setup);
    group->setLauncher([this] { showPageSetup(); }, tr("Thiết lập trang"));
}

// ---------------------------------------------------------------- References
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
void WordWindow::buildReferenceTools(Page *references) {
    auto tocGroup = references->addGroup(tr("Mục lục"));
    auto toc = addTool(tr("Mục lục"), "wordInsertToc");
    connect(toc, &QAction::triggered, this, [this] {
        if (!insertToc(editor_->textCursor(), settings_)) QMessageBox::information(this, tr("Mục lục"), tr("Tài liệu chưa có tiêu đề. Hãy áp dụng kiểu Tiêu đề 1–3 cho các đề mục trước."));
        editor_->setFocus();
    });
    auto update = addTool(tr("Cập nhật mục lục"), "wordUpdateToc");
    connect(update, &QAction::triggered, this, [this] { if (!updateToc(*editor_->document(), settings_)) statusBar()->showMessage(tr("Không tìm thấy mục lục (cần một dòng \"Mục lục\" và các dòng \"… số trang\")."), 5000); editor_->setFocus(); });
    tocGroup->addLarge(toc); tocGroup->addLarge(update);
    auto captions = references->addGroup(tr("Chú thích"));
    const auto caption = [this, captions](const QString &text, const char *id, const QString &label) {
        auto action = addTool(text, QLatin1String(id));
        connect(action, &QAction::triggered, this, [this, label] {
            int number = 1; const QRegularExpression pattern(QStringLiteral("^%1 \\d+[:.]").arg(QRegularExpression::escape(label)));
            for (auto b = editor_->document()->begin(); b.isValid(); b = b.next()) if (pattern.match(b.text()).hasMatch()) ++number;
            auto c = editor_->textCursor(); c.beginEditBlock(); c.movePosition(QTextCursor::EndOfBlock); c.insertBlock();
            QTextBlockFormat bf; bf.setAlignment(Qt::AlignHCenter); c.setBlockFormat(bf); QTextCharFormat cf; cf.setFontItalic(true); cf.setFontPointSize(10); c.setBlockCharFormat(cf);
            c.insertText(QStringLiteral("%1 %2: ").arg(label).arg(number), cf); c.endEditBlock(); editor_->setTextCursor(c); editor_->setFocus();
        });
        captions->addLarge(action);
    };
    caption(tr("Chú thích hình"), "wordCaptionFigure", tr("Hình")); caption(tr("Chú thích bảng"), "wordCaptionTable", tr("Bảng"));
}

void WordWindow::buildMailTools(Page *mailings) {
    auto start = mailings->addGroup(tr("Bắt đầu thư trộn"));
    auto list = addTool(tr("Chọn danh sách CSV…"), "wordMailList");
    connect(list, &QAction::triggered, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Chọn danh sách"), {}, tr("CSV (*.csv)")); if (path.isEmpty()) return;
        QByteArray data; QString error, text; Simhi::CsvRows rows;
        if (!Simhi::readFile(path, data, error) || !decodeUtf8(data, text, error) || !Simhi::parseCsv(text, rows, error)) { QMessageBox::warning(this, tr("Danh sách"), error); return; }
        if (rows.size() < 2) { QMessageBox::warning(this, tr("Danh sách"), tr("Danh sách cần có dòng tiêu đề và ít nhất một bản ghi.")); return; }
        mailRows_ = rows; statusBar()->showMessage(tr("Đã nạp %1 bản ghi. Trường: %2").arg(rows.size() - 1).arg(rows.first().join(QStringLiteral(", "))), 8000);
    });
    start->addLarge(list);
    auto fields = mailings->addGroup(tr("Viết và chèn trường"));
    auto field = addTool(tr("Chèn trường…"), "wordInsertField");
    connect(field, &QAction::triggered, this, [this] {
        if (mailRows_.isEmpty()) { QMessageBox::information(this, tr("Chèn trường"), tr("Hãy chọn danh sách CSV trước.")); return; }
        bool ok = false; const auto name = QInputDialog::getItem(this, tr("Chèn trường"), tr("Trường:"), mailRows_.first(), 0, false, &ok);
        if (!ok || name.trimmed().isEmpty()) return;
        auto c = editor_->textCursor(); c.insertText(QStringLiteral("{{%1}}").arg(name.trimmed())); editor_->setTextCursor(c); editor_->setFocus();
    });
    fields->addLarge(field);
    auto finishGroup = mailings->addGroup(tr("Hoàn tất"));
    auto finish = addTool(tr("Hoàn tất && trộn…"), "wordMailMerge"); connect(finish, &QAction::triggered, this, [this] { startMailMerge(); });
    finishGroup->addLarge(finish);
}

// ---------------------------------------------------------------- Review
void WordWindow::showStats() {
    const auto s = countText(editor_->toPlainText()); const int pages = pageCount(*editor_->document(), settings_);
    QMessageBox::information(this, tr("Thống kê"), tr("Trang: %1\nTừ: %2\nKý tự (có khoảng trắng): %3\nKý tự (không khoảng trắng): %4\nĐoạn: %5\nCâu: %6\nThời gian đọc: khoảng %7 phút")
        .arg(pages).arg(s.words).arg(s.characters).arg(s.charactersNoSpaces).arg(s.paragraphs).arg(s.sentences).arg(readingMinutes(s.words)));
}
void WordWindow::buildReviewTools(Page *review) {
    auto proofing = review->addGroup(tr("Kiểm lỗi"));
    auto spellDialog = addTool(tr("Kiểm tra chính tả…"), "wordSpellDialog", QKeySequence(Qt::Key_F7));
    connect(spellDialog, &QAction::triggered, this, [this] { showSpellCheckDialog(this, editor_, spellChecker_); });
    auto spellToggle = addTool(tr("Chính tả (gạch chân)"), "wordSpellCheck"); spellToggle->setCheckable(true);
    connect(spellToggle, &QAction::triggered, this, [this](bool on) { if (spellHighlighter_) spellHighlighter_->setEnabled(on); });
    proofing->addLarge(spellDialog); proofing->addLarge(spellToggle);
    auto info = review->addGroup(tr("Thống kê"));
    auto stats = addTool(tr("Thống kê"), "wordStats"); connect(stats, &QAction::triggered, this, [this] { showStats(); });
    auto goal = addTool(tr("Mục tiêu số từ…"), "wordGoal");
    connect(goal, &QAction::triggered, this, [this] {
        bool ok = false; const int value = QInputDialog::getInt(this, tr("Mục tiêu số từ"), tr("Số từ (0 = không đặt mục tiêu):"), settings_.wordGoal, 0, 1000000, 100, &ok);
        if (!ok) return; auto s = settings_; s.wordGoal = value; setSettings(s);
    });
    info->addLarge(stats); info->addLarge(goal);
    auto search = review->addGroup(tr("Tìm kiếm"));
    if (auto find = findChild<QAction *>("wordFind")) search->addLarge(find);
}

// ---------------------------------------------------------------- View
void WordWindow::setFocusMode(bool on) {
    menuBar()->setVisible(!on); ribbon_->setVisible(!on); statusBar()->setVisible(!on); titleBar_->setVisible(!on);
    if (rulerBar_) { auto r = findChild<QAction *>("wordShowRuler"); rulerBar_->setVisible(!on && (!r || r->isChecked())); }
    if (on && navDock_) navDock_->hide();
    if (leaveFocus_) leaveFocus_->setEnabled(on);
    if (focusAction_) focusAction_->setChecked(on);
}
void WordWindow::setDarkMode(bool on) {
    darkMode_ = on;
    if (auto *darkAct = findChild<QAction *>(QStringLiteral("wordDarkMode"))) {
        if (darkAct->isChecked() != on) {
            QSignalBlocker b(darkAct);
            darkAct->setChecked(on);
        }
    }
    editor_->setStyleSheet(on ? QStringLiteral("QTextEdit#wordEditor { background: #1f2328; color: #e6e6e6; selection-background-color: #3b6ea5; }") : QString());
    if (ruler_) ruler_->setDarkMode(on);
    applyOfficeTheme();
}
void WordWindow::setFormatMarks(bool on) {
    auto option = editor_->document()->defaultTextOption(); auto flags = option.flags();
    flags.setFlag(QTextOption::ShowTabsAndSpaces, on); flags.setFlag(QTextOption::ShowLineAndParagraphSeparators, on); option.setFlags(flags);
    editor_->document()->setDefaultTextOption(option);
}
void WordWindow::buildViewTools(Page *view) {
    const auto toggleAction = [this](const QString &text, const char *id, const std::function<void(bool)> &fn, const QKeySequence &shortcut = {}) {
        auto action = addTool(text, QLatin1String(id), shortcut); action->setCheckable(true); connect(action, &QAction::triggered, this, [fn](bool on) { fn(on); }); return action;
    };
    auto modes = view->addGroup(tr("Chế độ xem"));
    auto read = toggleAction(tr("Chế độ đọc"), "wordReadMode", [this](bool on) { editor_->setReadOnly(on); });
    modes->addLarge(read);
    auto show = view->addGroup(tr("Hiển thị"));
    auto ruler = toggleAction(tr("Thước kẻ"), "wordShowRuler", [this](bool on) { if (rulerBar_) rulerBar_->setVisible(on); }); ruler->setChecked(true);
    auto showBlock = show->addBlock(); show->addSmall(showBlock, ruler, true);
    if (navDock_) {
        auto toggle = navDock_->toggleViewAction(); toggle->setObjectName("wordToggleNavigation"); toggle->setText(tr("Ngăn điều hướng")); toggle->setIcon(ribbonIcon("wordToggleNavigation"));
        show->addSmall(showBlock, toggle, true);
    }
    auto zoom = view->addGroup(tr("Thu phóng"));
    auto zoomIn = addTool(tr("Phóng to"), "wordZoomIn", QKeySequence::ZoomIn); auto zoomOut = addTool(tr("Thu nhỏ"), "wordZoomOut", QKeySequence::ZoomOut); auto reset = addTool(tr("100%"), "wordZoomReset");
    connect(zoomIn, &QAction::triggered, this, [this] { setZoomPercent(zoomPercent_ + 10); });
    connect(zoomOut, &QAction::triggered, this, [this] { setZoomPercent(zoomPercent_ - 10); });
    connect(reset, &QAction::triggered, this, [this] { setZoomPercent(100); });
    zoom->addLarge(zoomIn); zoom->addLarge(zoomOut); zoom->addLarge(reset);
    auto appearance = view->addGroup(tr("Giao diện"));
    auto dark = toggleAction(tr("Chế độ tối"), "wordDarkMode", [this](bool on) { setDarkMode(on); });
    focusAction_ = toggleAction(tr("Tập trung"), "wordFocusMode", [this](bool on) { setFocusMode(on); }, QKeySequence(Qt::Key_F11));
    appearance->addLarge(dark); appearance->addLarge(focusAction_);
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
        editor_->setTextCursor(cursor); ensureCaretVisible(); editor_->setFocus();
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
    auto file = menuBar()->actions().first()->menu();
    const auto existing = file->actions();
    // Attach icons to EditorWindow's default Open / Save / Save As / Close actions
    for (QAction *a : existing) {
        const QString t = a->text();
        if (t.contains(QStringLiteral("Mở")) || t.contains(QStringLiteral("Open"))) a->setIcon(Simhi::Word::ribbonIcon("wordOpen"));
        else if (t.contains(QStringLiteral("Lưu")) || t.contains(QStringLiteral("Save"))) a->setIcon(Simhi::Word::ribbonIcon("wordSave"));
        else if (t.contains(QStringLiteral("Đóng")) || t.contains(QStringLiteral("Close"))) a->setIcon(Simhi::Word::ribbonIcon("wordClose"));
    }
    QAction *before = existing.at(existing.size() - 2); // separator before "Đóng"
    auto templatesMenu = new QMenu(tr("Tạo từ mẫu"), file);
    templatesMenu->setIcon(Simhi::Word::ribbonIcon("wordNew"));
    file->insertMenu(before, templatesMenu);
    for (const auto &t : templates()) {
        auto action = templatesMenu->addAction(t.title); action->setObjectName(QStringLiteral("wordTemplate_%1").arg(t.id));
        connect(action, &QAction::triggered, this, [this, t] { applyTemplate(t); });
    }
    auto exportMenu = new QMenu(tr("Xuất"), file);
    exportMenu->setIcon(Simhi::Word::ribbonIcon("wordExportPdf"));
    file->insertMenu(before, exportMenu);
    const QList<QPair<QString, const char *>> exports{{QStringLiteral("pdf"), "wordExportPdf"}, {QStringLiteral("docx"), "wordExportDocx"}, {QStringLiteral("html"), "wordExportHtml"}, {QStringLiteral("md"), "wordExportMd"}, {QStringLiteral("odt"), "wordExportOdt"}};
    for (const auto &e : exports) {
        auto action = exportMenu->addAction(Simhi::Word::ribbonIcon(QLatin1String(e.second)), tr("Xuất %1…").arg(e.first.toUpper()));
        action->setObjectName(QLatin1String(e.second));
        const QString kind = e.first; connect(action, &QAction::triggered, this, [this, kind] { exportAs(kind); });
    }
    auto recover = new QAction(Simhi::Word::ribbonIcon("wordUndo"), tr("Khôi phục bản lưu tự động…"), file); recover->setObjectName("wordRecoverDrafts");
    file->insertAction(before, recover); connect(recover, &QAction::triggered, this, [this] { showRecoveryDialog(); });
    auto setup = new QAction(Simhi::Word::ribbonIcon("wordMargins"), tr("Thiết lập trang…"), file); file->insertAction(before, setup); connect(setup, &QAction::triggered, this, [this] { showPageSetup(); });
    auto print = new QAction(Simhi::Word::ribbonIcon("wordPrint"), tr("In…"), file); print->setObjectName("wordPrint"); print->setShortcut(QKeySequence::Print); file->insertAction(before, print);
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

// ---------------------------------------------------------------- Word-style chrome: theme, page canvas, zoom
void WordWindow::buildTellMe() {
    auto edit = new QLineEdit(titleBar_); edit->setObjectName("tellMe"); edit->setPlaceholderText(tr("Cho tôi biết bạn muốn làm gì…")); edit->setClearButtonEnabled(true);
    QMap<QString, QAction *> byName; QStringList names;
    for (auto action : findChildren<QAction *>()) {
        if (!action->objectName().startsWith(QStringLiteral("word")) || action->menu() || action->isSeparator()) continue;
        QString text = action->text(); text.remove(QLatin1Char('&')); text = text.trimmed(); if (text.isEmpty() || byName.contains(text)) continue;
        byName.insert(text, action); names << text;
    }
    names.sort(Qt::CaseInsensitive);
    auto completer = new QCompleter(names, edit); completer->setCaseSensitivity(Qt::CaseInsensitive); completer->setFilterMode(Qt::MatchContains); completer->setMaxVisibleItems(10);
    edit->setCompleter(completer);
    connect(completer, QOverload<const QString &>::of(&QCompleter::activated), this, [this, edit, byName](const QString &text) {
        if (auto action = byName.value(text)) { QTimer::singleShot(0, this, [edit, action] { edit->clear(); action->trigger(); }); }
    });
    auto find = new QAction(this); find->setShortcut(QKeySequence(Qt::ALT | Qt::Key_Q)); addAction(find); connect(find, &QAction::triggered, edit, qOverload<>(&QWidget::setFocus));
    auto titleRow = static_cast<QHBoxLayout *>(titleBar_->layout()); const int at = titleRow->count() - 3; titleRow->insertWidget(at, edit); titleRow->insertSpacing(at + 1, 6); // before the caption buttons
}
void WordWindow::updateEditorHeight() {
    if (!pageSheet_ || !editor_) return;
    const int height = qMax(120, qRound(pageEdit_->pages() * pageEdit_->pageHeightPx()));
    if (editor_->height() != height) editor_->setFixedHeight(height);
    if (pageSheet_->minimumHeight() != height) pageSheet_->setMinimumHeight(height);
}
void WordWindow::positionRuler() {
    if (!ruler_ || !scroll_ || !pageSheet_ || !rulerBar_) return;
    const int x = pageSheet_->mapTo(scroll_, QPoint(0, 0)).x();
    ruler_->move(x, 0); ruler_->setFixedWidth(pageSheet_->width());
}
void WordWindow::ensureCaretVisible() {
    if (!scroll_ || !canvas_ || !editor_->hasFocus()) return;
    const QRect r = editor_->cursorRect(); const QPoint p = editor_->mapTo(canvas_, QPoint(r.center().x(), r.center().y()));
    scroll_->ensureVisible(p.x(), p.y(), 20, r.height() / 2 + 32);
}
QImage WordWindow::pictureSource(const QString &name) const {
    const QVariant v = editor_->document()->resource(QTextDocument::ImageResource, QUrl(name));
    if (v.userType() == QMetaType::QImage) return v.value<QImage>();
    if (v.userType() == QMetaType::QPixmap) return v.value<QPixmap>().toImage();
    return {};
}
bool WordWindow::transformPicture(const std::function<QImage(const QImage &)> &transform) {
    QTextCursor cursor; QTextImageFormat format;
    if (!pageEdit_->selectedImage(&cursor, &format)) { statusBar()->showMessage(tr("Hãy chọn một ảnh trước."), 4000); return false; }
    const QImage source = pictureSource(format.name()); if (source.isNull()) return false;
    const QImage result = transform(source); if (result.isNull() || qint64(result.width()) * result.height() > 80000000) return false;
    // Keep the on-page scale: the transformed picture is shown at the same pixel density as before.
    const double scale = format.width() > 0 ? format.width() / source.width() : 1.0;
    const QString name = QStringLiteral("simhi-image:/%1.png").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    editor_->document()->addResource(QTextDocument::ImageResource, QUrl(name), result);
    format.setName(name); format.setWidth(qBound(8.0, result.width() * scale, 6000.0)); format.setHeight(qBound(8.0, result.height() * scale, 6000.0));
    cursor.setCharFormat(format); editor_->setTextCursor(cursor); editor_->viewport()->update(); updatePictureTab();
    return true;
}
bool WordWindow::resizePicture(double width, double height) {
    QTextCursor cursor; QTextImageFormat format;
    if (!pageEdit_->selectedImage(&cursor, &format) || format.width() <= 0 || format.height() <= 0) return false;
    if (width <= 0 && height <= 0) return false;
    const double ratio = format.height() / format.width();
    if (width <= 0) width = height / ratio; if (height <= 0) height = width * ratio;
    format.setWidth(qBound(8.0, width, 6000.0)); format.setHeight(qBound(8.0, height, 6000.0));
    cursor.setCharFormat(format); editor_->setTextCursor(cursor); editor_->viewport()->update();
    return true;
}
void WordWindow::updatePictureTab() {
    if (!ribbon_ || picturePageIndex_ < 0) return;
    const bool selected = pageEdit_->selectedImage();
    if (ribbon_->isTabVisible(picturePageIndex_) == selected) return;
    ribbon_->setTabVisible(picturePageIndex_, selected);
    if (selected) { if (ribbon_->currentIndex() != picturePageIndex_) { lastRibbonTab_ = ribbon_->currentIndex(); ribbon_->setCurrentIndex(picturePageIndex_); } }
    else if (ribbon_->currentIndex() == picturePageIndex_) ribbon_->setCurrentIndex(qBound(1, lastRibbonTab_, ribbon_->count() - 1));
}
void WordWindow::buildPictureTools(Page *picture) {
    const auto make = [this](const QString &text, const char *id, std::function<void()> fn) {
        auto action = addTool(text, QLatin1String(id));
        connect(action, &QAction::triggered, this, [this, fn] { if (!pageEdit_->selectedImage()) { statusBar()->showMessage(tr("Hãy chọn một ảnh trước."), 4000); return; } fn(); editor_->setFocus(); });
        return action;
    };
    const auto spin = [](QWidget *parent, double lo, double hi, double value, const QString &suffix) { auto s = new QDoubleSpinBox(parent); s->setRange(lo, hi); s->setDecimals(1); s->setValue(value); s->setSuffix(suffix); return s; };
    auto rotL = make(tr("Xoay trái 90°"), "wordImgRotateLeft", [this] { transformPicture([](const QImage &i) { return Simhi::Word::rotateImage(i, 270); }); });
    auto rotR = make(tr("Xoay phải 90°"), "wordImgRotateRight", [this] { transformPicture([](const QImage &i) { return Simhi::Word::rotateImage(i, 90); }); });
    auto rot = make(tr("Xoay…"), "wordImgRotate", [this, spin] {
        QDialog dialog(this); dialog.setWindowTitle(tr("Xoay ảnh")); auto form = new QFormLayout(&dialog);
        auto angle = spin(&dialog, -360, 360, 15, QStringLiteral("°")); angle->setObjectName("pictureAngle"); form->addRow(tr("Góc xoay (theo chiều kim đồng hồ)"), angle);
        auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog); form->addRow(buttons); connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept); connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() == QDialog::Accepted) { const double a = angle->value(); transformPicture([a](const QImage &i) { return Simhi::Word::rotateImage(i, a); }); }
    });
    auto flipH = make(tr("Lật ngang"), "wordImgFlipH", [this] { transformPicture([](const QImage &i) { return Simhi::Word::flipImage(i, true, false); }); });
    auto flipV = make(tr("Lật dọc"), "wordImgFlipV", [this] { transformPicture([](const QImage &i) { return Simhi::Word::flipImage(i, false, true); }); });
    auto size = make(tr("Kích thước…"), "wordImgSize", [this, spin] {
        QTextImageFormat f; pageEdit_->selectedImage(nullptr, &f); const double ratio = f.width() > 0 ? f.height() / f.width() : 1;
        QDialog dialog(this); dialog.setWindowTitle(tr("Kích thước ảnh")); auto form = new QFormLayout(&dialog);
        auto w = spin(&dialog, 8, 6000, f.width(), tr(" px")); auto h = spin(&dialog, 8, 6000, f.height(), tr(" px")); w->setObjectName("pictureWidth"); h->setObjectName("pictureHeight");
        auto lock = new QCheckBox(tr("Giữ tỉ lệ"), &dialog); lock->setChecked(true);
        form->addRow(tr("Chiều rộng"), w); form->addRow(tr("Chiều cao"), h); form->addRow(lock);
        connect(w, &QDoubleSpinBox::valueChanged, &dialog, [=](double v) { if (lock->isChecked() && w->hasFocus()) { QSignalBlocker b(h); h->setValue(v * ratio); } });
        connect(h, &QDoubleSpinBox::valueChanged, &dialog, [=](double v) { if (lock->isChecked() && h->hasFocus()) { QSignalBlocker b(w); w->setValue(v / ratio); } });
        auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog); form->addRow(buttons); connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept); connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() == QDialog::Accepted) resizePicture(w->value(), h->value());
    });
    auto original = make(tr("Kích thước gốc"), "wordImgReset", [this] { QTextImageFormat f; pageEdit_->selectedImage(nullptr, &f); const QImage src = pictureSource(f.name()); if (!src.isNull()) resizePicture(src.width(), src.height()); });
    auto fit = make(tr("Vừa chiều rộng"), "wordImgFit", [this] { resizePicture(textWidthPx_, 0); });
    auto crop = make(tr("Cắt…"), "wordImgCrop", [this, spin] {
        QDialog dialog(this); dialog.setWindowTitle(tr("Cắt ảnh")); auto form = new QFormLayout(&dialog);
        auto l = spin(&dialog, 0, 90, 0, QStringLiteral(" %")), t = spin(&dialog, 0, 90, 0, QStringLiteral(" %")), r = spin(&dialog, 0, 90, 0, QStringLiteral(" %")), b = spin(&dialog, 0, 90, 0, QStringLiteral(" %"));
        l->setObjectName("cropLeft"); t->setObjectName("cropTop"); r->setObjectName("cropRight"); b->setObjectName("cropBottom");
        form->addRow(tr("Cắt bên trái"), l); form->addRow(tr("Cắt phía trên"), t); form->addRow(tr("Cắt bên phải"), r); form->addRow(tr("Cắt phía dưới"), b);
        auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog); form->addRow(buttons); connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept); connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() == QDialog::Accepted) { const double a = l->value() / 100, c = t->value() / 100, d = r->value() / 100, e = b->value() / 100; transformPicture([=](const QImage &i) { return Simhi::Word::cropImage(i, a, c, d, e); }); }
    });
    auto gray = make(tr("Thang xám"), "wordImgGray", [this] { transformPicture([](const QImage &i) { return Simhi::Word::grayscaleImage(i); }); });
    auto invert = make(tr("Đảo màu"), "wordImgInvert", [this] { transformPicture([](const QImage &i) { return Simhi::Word::invertImage(i); }); });
    auto remove = make(tr("Xóa ảnh"), "wordImgDelete", [this] { QTextCursor c; if (pageEdit_->selectedImage(&c)) { c.removeSelectedText(); editor_->setTextCursor(c); } });

    auto arrange = picture->addGroup(tr("Sắp xếp"));
    arrange->addLarge(rotL); arrange->addLarge(rotR);
    auto b1 = arrange->addBlock(); arrange->addSmall(b1, flipH, true); arrange->addSmall(b1, flipV, true); arrange->addSmall(b1, rot, true);
    auto sizing = picture->addGroup(tr("Kích thước"));
    sizing->addLarge(size);
    auto b2 = sizing->addBlock(); sizing->addSmall(b2, original, true); sizing->addSmall(b2, fit, true); sizing->addSmall(b2, crop, true);
    auto adjust = picture->addGroup(tr("Điều chỉnh"));
    auto b3 = adjust->addBlock(); adjust->addSmall(b3, gray, true); adjust->addSmall(b3, invert, true);
    auto place = picture->addGroup(tr("Vị trí"));
    auto b4 = place->addBlock();
    for (const char *id : {"wordAlignLeft", "wordAlignCenter", "wordAlignRight"}) if (auto a = findChild<QAction *>(id)) place->addSmall(b4, a, true);
    auto del = picture->addGroup(tr("Xóa"));
    del->addLarge(remove);
}
void WordWindow::updateTableTab() {
    if (!ribbon_ || tablePageIndex_ < 0) return;
    const bool inTable = currentTable() != nullptr;
    if (ribbon_->isTabVisible(tablePageIndex_) == inTable) return;
    ribbon_->setTabVisible(tablePageIndex_, inTable);
    if (!inTable && ribbon_->currentIndex() == tablePageIndex_) ribbon_->setCurrentIndex(1);
}
void WordWindow::updatePageIndicator() {
    if (!pageLabel_) return;
    pageTotal_ = pageEdit_->pages();
    const int current = qBound(1, int(editor_->cursorRect().center().y() / qMax(1.0, pageEdit_->pageHeightPx())) + 1, pageTotal_);
    pageLabel_->setText(tr("Trang %1 / %2").arg(current).arg(pageTotal_));
}

void WordWindow::applyOfficeTheme() {
    const bool d = darkMode_;
    QHash<QString, QString> t{
        {"title", d ? "#23272e" : "#2b579a"}, {"tabHover", d ? "#3a3f47" : "#3f6bb0"}, {"fileTab", d ? "#14161a" : "#1d3f7a"}, {"fileTabHover", d ? "#2d3138" : "#28509a"},
        {"pane", d ? "#2b2f36" : "#f3f3f3"}, {"line", d ? "#3d424b" : "#d6d6d6"}, {"text", d ? "#e6e6e6" : "#262626"}, {"muted", d ? "#a3a8b0" : "#5b5b5b"},
        {"hover", d ? "#3a3f47" : "#e1e1e1"}, {"hoverLine", d ? "#505662" : "#c6c6c6"}, {"pressed", d ? "#4a505a" : "#cfcfcf"},
        {"checked", d ? "#35507a" : "#c5d9f1"}, {"checkedLine", d ? "#6a9be0" : "#7eaee6"}, {"accent", d ? "#8ab4f8" : "#2b579a"},
        {"field", d ? "#1f2328" : "#ffffff"}, {"fieldLine", d ? "#4a505a" : "#c6c6c6"}, {"disabled", d ? "#6f747c" : "#9a9a9a"},
        {"selection", d ? "#35507a" : "#cfe4fa"}, {"menuBg", d ? "#2b2f36" : "#ffffff"}, {"menuLine", d ? "#4a505a" : "#c6c6c6"},
        {"menuSel", d ? "#3a4a63" : "#dce9f7"}, {"menuSelText", d ? "#ffffff" : "#1a1a1a"},
        {"qatBg", d ? "#2b2f36" : "#ffffff"}, {"qatHover", d ? "#3a3f47" : "#dce9f7"}, {"qatHoverLine", d ? "#505662" : "#9fc1e8"},
        {"tellBg", d ? "#1f2328" : "#ffffff"}, {"tellText", d ? "#e6e6e6" : "#262626"},
        {"desk", d ? "#14171c" : "#e6e6e6"}, {"page", d ? "#1f2328" : "#ffffff"}, {"pageLine", d ? "#30363d" : "#c8c6c4"}, {"pageText", d ? "#e6e6e6" : "#1f1f1f"},
        {"status", d ? "#23272e" : "#2b579a"}, {"scroll", d ? "#4a505a" : "#b0b0b0"}, {"scrollHover", d ? "#6a707c" : "#8c8c8c"}};
    QString css = QStringLiteral(R"(
QMainWindow { background: @title@; }
QWidget#wordContainer { background: @pane@; }
QWidget#wordTitleBar { background: @title@; }
QLabel#wordTitleText { color: #ffffff; font-size: 12px; background: transparent; border: none; padding: 0 8px; }
QFrame#wordQat { background: @qatBg@; border-radius: 3px; }
QToolButton#qatButton { border: 1px solid transparent; border-radius: 2px; padding: 2px 4px; background: transparent; }
QToolButton#qatButton:hover { background: @qatHover@; border-color: @qatHoverLine@; }
QLineEdit#tellMe { background: @tellBg@; color: @tellText@; border: 1px solid @tellBg@; border-radius: 2px; padding: 3px 8px; min-width: 240px; max-width: 240px; }
QTabWidget#wordRibbon { background: @title@; }
QTabWidget#wordRibbon::pane { border: none; border-bottom: 1px solid @line@; background: @pane@; }
QTabWidget#wordRibbon QTabBar { background: @title@; }
QTabBar::tab { background: transparent; color: #ffffff; padding: 6px 14px; margin: 0; border: none; font-size: 13px; }
QTabBar::tab:hover { background: @tabHover@; }
QTabBar::tab:selected { background: @pane@; color: @accent@; }
QTabBar::tab:first { background: @fileTab@; padding: 6px 22px; font-weight: bold; color: #ffffff; }
QTabBar::tab:first:hover { background: @fileTabHover@; }
QScrollArea#ribbonPage, QWidget#ribbonPageContent, #ribbonPage QWidget#qt_scrollarea_viewport { background: @pane@; }
QFrame#ribbonGroup { background: transparent; border: none; border-right: 1px solid @line@; }
QLabel#ribbonGroupTitle { color: @muted@; font-size: 11px; background: transparent; padding: 0 0 3px 0; min-height: 16px; }
QToolButton#ribbonLauncher { color: @muted@; border: none; font-size: 11px; background: transparent; }
QToolButton#ribbonLauncher:hover { background: @hover@; }
QToolButton#ribbonLarge, QToolButton#ribbonSmall { color: @text@; background: transparent; border: 1px solid transparent; border-radius: 2px; padding: 2px 4px; font-size: 12px; }
QToolButton#ribbonLarge { padding: 3px 4px 0 4px; }
QToolButton#ribbonLarge:hover, QToolButton#ribbonSmall:hover { background: @hover@; border-color: @hoverLine@; }
QToolButton#ribbonLarge:pressed, QToolButton#ribbonSmall:pressed { background: @pressed@; }
QToolButton#ribbonLarge:checked, QToolButton#ribbonSmall:checked { background: @checked@; border-color: @checkedLine@; }
QToolButton#ribbonLarge:disabled, QToolButton#ribbonSmall:disabled { color: @disabled@; }
QToolButton::menu-indicator { image: none; width: 0; }
QToolButton::menu-button { border: none; width: 11px; }
QToolButton::menu-arrow { width: 7px; height: 7px; }
QComboBox, QFontComboBox { background: @field@; color: @text@; border: 1px solid @fieldLine@; padding: 1px 4px; border-radius: 0; font-size: 12px; }
QComboBox:hover, QFontComboBox:hover { border-color: @accent@; }
QComboBox QAbstractItemView { background: @field@; color: @text@; selection-background-color: @selection@; selection-color: @text@; border: 1px solid @fieldLine@; }
QFrame#styleGallery { background: @field@; border: 1px solid @fieldLine@; }
QToolButton#styleGalleryMore { border: none; border-left: 1px solid @fieldLine@; color: @text@; background: @pane@; }
QToolButton#styleGalleryMore:hover { background: @hover@; }
QMenu { background: @menuBg@; color: @text@; border: 1px solid @menuLine@; padding: 2px; }
QMenu::item { padding: 5px 28px 5px 26px; }
QMenu::item:selected { background: @menuSel@; color: @menuSelText@; }
QMenu::item:disabled { color: @disabled@; }
QMenu::separator { height: 1px; background: @line@; margin: 3px 6px; }
QWidget#wordRulerBar { background: @desk@; }
QScrollArea#wordScroll, QWidget#wordCanvas, #wordScroll QWidget#qt_scrollarea_viewport { background: @desk@; }
QFrame#wordPageSheet { background: @desk@; border: none; }
QTextEdit#wordEditor { background: @page@; color: @pageText@; selection-background-color: #3b6ea5; selection-color: #ffffff; }
QScrollBar:vertical { background: @desk@; width: 15px; margin: 0; }
QScrollBar::handle:vertical { background: @scroll@; min-height: 36px; margin: 2px 3px; border-radius: 2px; }
QScrollBar::handle:vertical:hover { background: @scrollHover@; }
QScrollBar:horizontal { background: @desk@; height: 15px; margin: 0; }
QScrollBar::handle:horizontal { background: @scroll@; min-width: 36px; margin: 3px 2px; border-radius: 2px; }
QScrollBar::handle:horizontal:hover { background: @scrollHover@; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
QToolTip { background: @menuBg@; color: @text@; border: 1px solid @menuLine@; padding: 3px 6px; }
)");
    if (d) css += QStringLiteral(R"(
QDialog, QMessageBox, QInputDialog { background: @pane@; color: @text@; }
QDialog QLabel, QMessageBox QLabel, QDockWidget QLabel { color: @text@; background: transparent; }
QDialog QLineEdit, QDialog QSpinBox, QDialog QDoubleSpinBox, QDialog QComboBox, QDialog QPlainTextEdit, QDialog QTextEdit { background: @field@; color: @text@; border: 1px solid @fieldLine@; padding: 2px 4px; selection-background-color: #3b6ea5; }
QDialog QCheckBox, QDialog QRadioButton, QDialog QGroupBox { color: @text@; background: transparent; }
QPushButton { background: @hover@; color: @text@; border: 1px solid @hoverLine@; padding: 4px 14px; border-radius: 2px; }
QPushButton:hover { background: @pressed@; }
QPushButton:default { border-color: @accent@; }
QPushButton:disabled { color: @disabled@; }
QDialog QListWidget, QDialog QTreeWidget, QDockWidget QTreeWidget, QDockWidget QListWidget, QDialog QTableView { background: @field@; color: @text@; border: 1px solid @fieldLine@; alternate-background-color: @pane@; }
QTreeWidget::item:selected, QListWidget::item:selected { background: @selection@; color: @text@; }
QHeaderView::section { background: @pane@; color: @text@; border: 1px solid @line@; padding: 2px 4px; }
QDockWidget { color: @text@; }
QDockWidget::title { background: @pane@; padding: 4px 8px; }
)");
    for (auto it = t.cbegin(); it != t.cend(); ++it) css.replace(QLatin1Char('@') + it.key() + QLatin1Char('@'), it.value());
    setStyleSheet(css);
    statusBar()->setStyleSheet(QStringLiteral(
        "QStatusBar { background: %1; color: #ffffff; } QStatusBar::item { border: none; }"
        "QStatusBar QLabel { color: #ffffff; padding: 0 8px; background: transparent; }"
        "QToolButton#statusViewButton { color: #ffffff; border: none; padding: 0 6px; font-size: 15px; background: transparent; }"
        "QToolButton#statusViewButton:hover { background: rgba(255,255,255,50); }"
        "QToolButton#statusViewButton:checked { background: rgba(255,255,255,80); }"
        "QSlider#wordZoomSlider { background: transparent; border: none; min-height: 18px; }"
        "QSlider::groove:horizontal { height: 2px; background: rgba(255,255,255,150); border: none; }"
        "QSlider::sub-page:horizontal { height: 2px; background: #ffffff; }"
        "QSlider::add-page:horizontal { height: 2px; background: rgba(255,255,255,110); }"
        "QSlider::handle:horizontal { width: 6px; height: 14px; background: #ffffff; margin: -6px 0; border-radius: 1px; }").arg(t.value("status")));
    Simhi::Word::setIconDarkTheme(d);
    if (pageEdit_) pageEdit_->setColors(QColor(t.value("desk")), QColor(t.value("pageLine")), d ? QColor("#8b949e") : QColor("#6b6b6b"));
    if (styles_) styles_->update();
    for (auto w : findChildren<QWidget *>()) if (qobject_cast<QToolButton *>(w) || w->objectName() == QLatin1String("styleGallery")) w->update();
}

void WordWindow::updatePageCanvas() {
    if (!pageSheet_ || !ruler_) return;
    const QSizeF mmSize = settings_.pageLayout().pageSize().size(QPageSize::Millimeter);
    const double widthMm = settings_.landscape ? qMax(mmSize.width(), mmSize.height()) : qMin(mmSize.width(), mmSize.height());
    const double heightMm = settings_.landscape ? qMin(mmSize.width(), mmSize.height()) : qMax(mmSize.width(), mmSize.height());
    const double pxPerMm = baseDpi_ / 25.4; // geometry at 100%; the editor lays out at baseDpi * zoom
    const double zoom = zoomPercent_ / 100.0;
    textWidthPx_ = qMax(100.0, (widthMm - settings_.marginLeft - settings_.marginRight) * pxPerMm);
    WordPageEdit::Geometry g;
    g.baseDpi = baseDpi_; g.zoom = zoom;
    g.pageWidth = qBound(300.0, widthMm * pxPerMm, 3200.0); g.pageHeight = qBound(300.0, heightMm * pxPerMm, 4600.0);
    g.left = qBound(12.0, settings_.marginLeft * pxPerMm, g.pageWidth / 3); g.right = qBound(12.0, settings_.marginRight * pxPerMm, g.pageWidth / 3);
    g.top = qBound(12.0, settings_.marginTop * pxPerMm, g.pageHeight / 3); g.bottom = qBound(12.0, settings_.marginBottom * pxPerMm, g.pageHeight / 3);
    pageEdit_->setPageGeometry(g);
    pageEdit_->setDecor(settings_.header, settings_.footer, settings_.pageNumbers);
    const int pagePx = qRound(g.pageWidth * zoom);
    pageSheet_->setFixedWidth(pagePx);
    editor_->setFixedWidth(pagePx);
    ruler_->setBaseDpi(baseDpi_);
    ruler_->setMarginsPx(qRound(g.left * zoom), qRound(g.right * zoom));
    ruler_->setZoomPercent(zoomPercent_);
    if (auto number = findChild<QAction *>("wordPageNumber")) { QSignalBlocker b(number); number->setChecked(settings_.pageNumbers); }
    updateEditorHeight(); positionRuler(); updatePageIndicator();
    QTimer::singleShot(0, this, [this] { positionRuler(); }); // the canvas re-centres the sheet once the new width is laid out
}

void WordWindow::setZoomPercent(int percent) {
    const int clamped = qBound(50, percent, 200);
    if (clamped == zoomPercent_) return;
    zoomPercent_ = clamped;
    if (zoomSlider_) {
        QSignalBlocker b(zoomSlider_);
        zoomSlider_->setValue(zoomPercent_);
    }
    if (zoomLabel_) zoomLabel_->setText(QStringLiteral("%1%").arg(zoomPercent_));
    updatePageCanvas();
}

void WordWindow::showEditorContextMenu(const QPoint &pos) {
    QMenu menu(this);
    const bool hasSel = editor_->textCursor().hasSelection();
    auto *cut = menu.addAction(Simhi::Word::ribbonIcon("wordCut"), tr("Cắt"));
    cut->setEnabled(hasSel);
    connect(cut, &QAction::triggered, editor_, &QTextEdit::cut);
    auto *copy = menu.addAction(Simhi::Word::ribbonIcon("wordCopy"), tr("Sao chép"));
    copy->setEnabled(hasSel);
    connect(copy, &QAction::triggered, editor_, &QTextEdit::copy);
    connect(menu.addAction(Simhi::Word::ribbonIcon("wordPaste"), tr("Dán")), &QAction::triggered, editor_, &QTextEdit::paste);
    connect(menu.addAction(tr("Chọn tất cả")), &QAction::triggered, editor_, &QTextEdit::selectAll);
    menu.addSeparator();

    auto addById = [this, &menu](const char *id, const QString &fallback) {
        if (auto *a = findChild<QAction *>(QString::fromLatin1(id))) { menu.addAction(a); return; }
        Q_UNUSED(fallback);
    };
    if (auto *a = findChild<QAction *>("wordBold")) menu.addAction(a);
    if (auto *a = findChild<QAction *>("wordItalic")) menu.addAction(a);
    if (auto *a = findChild<QAction *>("wordUnderline")) menu.addAction(a);
    if (auto *a = findChild<QAction *>("wordStrike")) menu.addAction(a);
    if (auto *a = findChild<QAction *>("wordClearFormat")) menu.addAction(a);
    menu.addSeparator();

    auto *alignMenu = menu.addMenu(Simhi::Word::ribbonIcon("wordAlignLeft"), tr("Căn lề"));
    for (const auto &p : QList<QPair<const char *, QString>>{
             {"wordAlignLeft", tr("Căn trái")}, {"wordAlignCenter", tr("Căn giữa")},
             {"wordAlignRight", tr("Căn phải")}, {"wordAlignJustify", tr("Căn đều")}}) {
        if (auto *a = findChild<QAction *>(QString::fromLatin1(p.first))) alignMenu->addAction(a);
        else connect(alignMenu->addAction(Simhi::Word::ribbonIcon(QString::fromLatin1(p.first)), p.second), &QAction::triggered, this, [this, k = QString::fromLatin1(p.first)] {
            if (k == "wordAlignLeft") editor_->setAlignment(Qt::AlignLeft);
            else if (k == "wordAlignCenter") editor_->setAlignment(Qt::AlignHCenter);
            else if (k == "wordAlignRight") editor_->setAlignment(Qt::AlignRight);
            else editor_->setAlignment(Qt::AlignJustify);
        });
    }

    auto *insertMenu = menu.addMenu(tr("Chèn"));
    connect(insertMenu->addAction(tr("Bảng 3×3")), &QAction::triggered, this, [this] { insertTable(3, 3); });
    connect(insertMenu->addAction(tr("Ngắt trang")), &QAction::triggered, this, [this] { insertPageBreak(); });
    connect(insertMenu->addAction(tr("Ký hiệu…")), &QAction::triggered, this, [this] { showSymbols(); });
    menu.addSeparator();

    addById("wordFind", tr("Tìm & Thay thế"));
    connect(menu.addAction(Simhi::Word::ribbonIcon("wordStats"), tr("Thống kê tài liệu…")), &QAction::triggered, this, [this] { showStats(); });
    menu.exec(editor_->mapToGlobal(pos));
}
