#include "SimhiWord/WordWindow.h"
#include "SimhiWord/WordDocx.h"
#include "SimhiWord/WordDocument.h"
#include "SimhiWord/WordIcons.h"
#include "SimhiWord/WordRuler.h"
#include "Core/FileIO.h"
#include <QAction>
#include <QCloseEvent>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontComboBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QImageReader>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPrinter>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStatusBar>
#include <QStringDecoder>
#include <QDockWidget>
#include <QTabWidget>
#include <QTimer>
#include <QTreeWidget>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextImageFormat>
#include <QTextList>
#include <QTextTable>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QUuid>
#include <QVBoxLayout>

WordWindow::WordWindow(RecentCallback recent)
    : EditorWindow(tr("Simhi Word"), tr("Tài liệu Word (*.docx);;Tài liệu Simhi (*.simhiword);;Văn bản (*.txt);;Markdown (*.md);;HTML (*.html *.htm)"), QStringLiteral("docx"), std::move(recent)),
      editor_(new QTextEdit(this)),
      sessionId_(QUuid::createUuid().toString(QUuid::WithoutBraces)),
      autoSave_(std::make_unique<Simhi::Word::AutoSaveManager>()),
      spellHighlighter_(new Simhi::Word::SpellHighlighter(editor_->document(), &spellChecker_)) {
    auto container = new QWidget(this); auto layout = new QVBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0); layout->setSpacing(0);
    auto tabs = new QTabWidget(container); tabs->setObjectName("wordRibbon");
    ribbon_ = tabs;
    const auto makeBar = [tabs](const QString &name) {
        auto bar = new QToolBar(name);
        bar->setMovable(false);
        bar->setIconSize(QSize(20, 20));
        bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        tabs->addTab(bar, name);
        return bar;
    };
    auto home = makeBar(tr("Trang đầu")); auto insert = makeBar(tr("Chèn")); auto layoutBar = makeBar(tr("Bố cục")); auto references = makeBar(tr("Tham chiếu"));
    auto mailings = makeBar(tr("Thư tín")); auto review = makeBar(tr("Xem lại")); auto view = makeBar(tr("Xem"));
    layout->addWidget(tabs);

    // Microsoft Word-style centered paper canvas + horizontal ruler
    canvas_ = new QWidget(container);
    canvas_->setObjectName("wordCanvas");
    auto canvasLayout = new QVBoxLayout(canvas_);
    canvasLayout->setContentsMargins(24, 8, 24, 16);
    canvasLayout->setSpacing(6);
    canvasLayout->setAlignment(Qt::AlignHCenter);

    ruler_ = new WordRuler(Qt::Horizontal, canvas_);
    ruler_->setObjectName("wordRuler");
    canvasLayout->addWidget(ruler_, 0, Qt::AlignHCenter);

    pageSheet_ = new QFrame(canvas_);
    pageSheet_->setObjectName("wordPageSheet");
    auto sheetLayout = new QVBoxLayout(pageSheet_);
    sheetLayout->setContentsMargins(18, 18, 18, 18);
    sheetLayout->setSpacing(0);

    editor_->setParent(pageSheet_);
    editor_->setObjectName("wordEditor");
    editor_->setFrameShape(QFrame::NoFrame);
    editor_->setAcceptRichText(true);
    editor_->setPlaceholderText(tr("Bắt đầu viết tài liệu của bạn…"));
    editor_->setFont(QFont(QStringLiteral("Sans Serif"), 12));
    sheetLayout->addWidget(editor_, 1);

    canvasLayout->addWidget(pageSheet_, 1);
    layout->addWidget(canvas_, 1);
    setCentralWidget(container);
    auto makeAction = [this](QToolBar *bar, const QString &text, const QString &id, const QKeySequence &shortcut = {}) { return addTool(bar, text, id, shortcut); };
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
    styles_ = new QComboBox(home); styles_->setObjectName("wordStyles"); styles_->setToolTip(tr("Kiểu đoạn")); home->addWidget(styles_);
    styles_->addItems({tr("Văn bản thường"), tr("Tiêu đề 1"), tr("Tiêu đề 2"), tr("Tiêu đề 3"), tr("Tựa đề"), tr("Phụ đề"), tr("Trích dẫn")});
    connect(styles_, &QComboBox::activated, this, [this](int index) { applyStyleIndex(index); editor_->setFocus(); });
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
    auto zoomIn = makeAction(view, tr("Phóng to"), "wordZoomIn", QKeySequence::ZoomIn); auto zoomOut = makeAction(view, tr("Thu nhỏ"), "wordZoomOut", QKeySequence::ZoomOut);
    connect(zoomIn, &QAction::triggered, this, [this] { setZoomPercent(zoomPercent_ + 10); });
    connect(zoomOut, &QAction::triggered, this, [this] { setZoomPercent(zoomPercent_ - 10); });

    count_ = new QLabel(this); count_->setObjectName("wordCount"); statusBar()->addPermanentWidget(count_);
    auto langBadge = new QLabel(tr("Tiếng Việt / EN"), this);
    langBadge->setStyleSheet(QStringLiteral("color: #605e5c; padding: 0 8px;"));
    statusBar()->addPermanentWidget(langBadge);

    auto zoomOutBtn = new QToolButton(this); zoomOutBtn->setText(QStringLiteral("−")); zoomOutBtn->setAutoRaise(true);
    zoomSlider_ = new QSlider(Qt::Horizontal, this); zoomSlider_->setRange(50, 200); zoomSlider_->setValue(100); zoomSlider_->setFixedWidth(100);
    auto zoomInBtn = new QToolButton(this); zoomInBtn->setText(QStringLiteral("+")); zoomInBtn->setAutoRaise(true);
    zoomLabel_ = new QLabel(QStringLiteral("100%"), this); zoomLabel_->setMinimumWidth(40); zoomLabel_->setAlignment(Qt::AlignCenter);
    connect(zoomOutBtn, &QToolButton::clicked, this, [this] { setZoomPercent(zoomPercent_ - 10); });
    connect(zoomInBtn, &QToolButton::clicked, this, [this] { setZoomPercent(zoomPercent_ + 10); });
    connect(zoomSlider_, &QSlider::valueChanged, this, [this](int v) { setZoomPercent(v); });
    statusBar()->addPermanentWidget(zoomOutBtn);
    statusBar()->addPermanentWidget(zoomSlider_);
    statusBar()->addPermanentWidget(zoomInBtn);
    statusBar()->addPermanentWidget(zoomLabel_);
    navTimer_ = new QTimer(this); navTimer_->setSingleShot(true); navTimer_->setInterval(250); connect(navTimer_, &QTimer::timeout, this, &WordWindow::refreshNavigation);
    connect(editor_, &QTextEdit::textChanged, this, [this] { markChanged(); updateStatus(); if (navDock_ && navDock_->isVisible()) navTimer_->start(); });
    connect(editor_, &QTextEdit::selectionChanged, this, [this] { updateStatus(false); applyPainter(); });
    connect(editor_, &QTextEdit::cursorPositionChanged, this, [this] {
        const int level = editor_->textCursor().blockFormat().headingLevel();
        if (level >= 1 && level <= 3) styles_->setCurrentIndex(level); else if (styles_->currentIndex() >= 1 && styles_->currentIndex() <= 3) styles_->setCurrentIndex(0);
    });
    editor_->viewport()->installEventFilter(this);
    autoSaveTimer_ = new QTimer(this); autoSaveTimer_->setInterval(30000);
    connect(autoSaveTimer_, &QTimer::timeout, this, &WordWindow::triggerAutoSave);
    autoSaveTimer_->start();
    buildNavigation();
    buildHomeTools(home); buildInsertTools(insert); buildLayoutTools(layoutBar); buildReferenceTools(references); buildMailTools(mailings); buildReviewTools(review); buildViewTools(view);
    buildFileMenu();
    applyOfficeTheme();
    updatePageCanvas();
    updateStatus();
}
QAction *WordWindow::addTool(QToolBar *bar, const QString &text, const QString &id, const QKeySequence &shortcut) {
    auto action = bar->addAction(text); action->setObjectName(id);
    if (const QIcon icon = Simhi::Word::ribbonIcon(id); !icon.isNull()) {
        action->setIcon(icon);
    }
    if (!shortcut.isEmpty()) { action->setShortcut(shortcut); action->setShortcutContext(Qt::WindowShortcut); addAction(action); }
    return action;
}
bool WordWindow::supportsPath(const QString &path) const {
    static const QStringList extensions{QStringLiteral("docx"), QStringLiteral("txt"), QStringLiteral("simhiword"), QStringLiteral("md"), QStringLiteral("markdown"), QStringLiteral("html"), QStringLiteral("htm")};
    return extensions.contains(QFileInfo(path).suffix().toLower());
}
bool WordWindow::loadDocument(const QString &path, QString &error) {
    QByteArray data; if (!Simhi::readFile(path, data, error)) return false;
    const QString ext = QFileInfo(path).suffix().toLower();
    if (ext == QStringLiteral("docx")) {
        Simhi::Word::DocumentSettings loaded;
        if (!Simhi::Word::importDocx(data, *editor_->document(), loaded, error)) return false;
        settings_ = loaded; updatePageCanvas(); return true;
    }
    if (ext == QStringLiteral("simhiword")) {
        Simhi::Word::DocumentSettings loaded;
        if (!Simhi::Word::decode(data, *editor_->document(), loaded, error)) return false;
        settings_ = loaded; updatePageCanvas(); return true;
    }
    QString text; if (!Simhi::Word::decodeUtf8(data, text, error)) return false;
    if (ext == QStringLiteral("txt")) editor_->setPlainText(text);
    else if (ext == QStringLiteral("md") || ext == QStringLiteral("markdown")) editor_->document()->setMarkdown(text);
    else editor_->setHtml(text);
    settings_ = {}; updatePageCanvas(); return true;
}
bool WordWindow::saveDocument(const QString &path, QString &error) {
    QByteArray data; const QString ext = QFileInfo(path).suffix().toLower();
    if (ext == QStringLiteral("docx")) {
        if (!Simhi::Word::exportDocx(*editor_->document(), settings_, data, error)) return false;
    } else if (ext == QStringLiteral("txt")) {
        if (QMessageBox::warning(this, tr("Lưu văn bản thuần"), tr("TXT không lưu định dạng, bảng hoặc ảnh. Tiếp tục?"), QMessageBox::Save | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Save) return false;
        data = editor_->toPlainText().toUtf8();
    } else if (ext == QStringLiteral("md") || ext == QStringLiteral("markdown")) {
        if (!Simhi::Word::imageNames(*editor_->document()).isEmpty() && QMessageBox::warning(this, tr("Lưu Markdown"), tr("Markdown không nhúng ảnh và không lưu màu, cỡ chữ hay căn lề. Tiếp tục?"), QMessageBox::Save | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Save) return false;
        data = Simhi::Word::exportMarkdown(*editor_->document());
    } else if (ext == QStringLiteral("html") || ext == QStringLiteral("htm")) {
        if (!Simhi::Word::exportHtml(*editor_->document(), data, error)) return false;
    } else if (!Simhi::Word::encode(*editor_->document(), settings_, data, error)) return false;
    return Simhi::writeFile(path, data, error);
}
void WordWindow::onDocumentSaved() {
    if (autoSave_) autoSave_->removeDraft(sessionId_);
}
void WordWindow::closeEvent(QCloseEvent *event) {
    EditorWindow::closeEvent(event);
    if (event->isAccepted() && autoSave_) autoSave_->removeDraft(sessionId_);
}
