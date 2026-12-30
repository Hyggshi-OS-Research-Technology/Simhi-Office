#include "SimhiWord/WordWindow.h"
#include "SimhiWord/WordDocx.h"
#include "SimhiWord/WordDocument.h"
#include "SimhiWord/WordIcons.h"
#include "SimhiWord/WordRuler.h"
#include "Core/FileIO.h"
#include <QAction>
#include <QCloseEvent>
#include <QMouseEvent>
#include <QWindow>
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
#include <QSettings>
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
#include <QAbstractTextDocumentLayout>
#include <QPainter>
#include <QPixmap>
#include <QScrollArea>
#include <QScrollBar>
#include "SimhiWord/WordRibbon.h"
#include "SimhiWord/WordPageEdit.h"
#include "SimhiWord/WordTitleBar.h"
#include <QToolButton>
#include <QUrl>
#include <QUuid>
#include <QVBoxLayout>

WordWindow::WordWindow(RecentCallback recent)
    : EditorWindow(tr("Simhi Word"), tr("Tài liệu Word (*.docx);;Tài liệu Simhi (*.simhiword);;Văn bản (*.txt);;Markdown (*.md);;HTML (*.html *.htm)"), QStringLiteral("docx"), std::move(recent)),
      editor_(new WordPageEdit(this)),
      sessionId_(QUuid::createUuid().toString(QUuid::WithoutBraces)),
      autoSave_(std::make_unique<Simhi::Word::AutoSaveManager>()),
      spellHighlighter_(new Simhi::Word::SpellHighlighter(editor_->document(), &spellChecker_)) {
    resize(1240, 800);
    setWindowFlag(Qt::FramelessWindowHint, true); // the title bar below replaces the OS frame
    setMouseTracking(true); setContentsMargins(kEdge, kEdge, kEdge, kEdge);
    pageEdit_ = static_cast<WordPageEdit *>(editor_);
    // The classic menu bar stays as the owner of the file actions (and their shortcuts) but takes no
    // room: the Word-style chrome below replaces it.
    menuBar()->setFixedHeight(0);
    auto container = new QWidget(this); container->setObjectName("wordContainer");
    auto layout = new QVBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0); layout->setSpacing(0);

    undoAction_ = addTool(tr("Hoàn tác"), "wordUndo", QKeySequence::Undo);
    redoAction_ = addTool(tr("Làm lại"), "wordRedo", QKeySequence::Redo);
    connect(undoAction_, &QAction::triggered, editor_, &QTextEdit::undo); connect(redoAction_, &QAction::triggered, editor_, &QTextEdit::redo);
    undoAction_->setEnabled(false); redoAction_->setEnabled(false);
    connect(editor_, &QTextEdit::undoAvailable, undoAction_, &QAction::setEnabled); connect(editor_, &QTextEdit::redoAvailable, redoAction_, &QAction::setEnabled);

    buildTitleBar(); layout->addWidget(titleBar_);
    buildNavigation();
    buildRibbonTabs(); layout->addWidget(ribbon_);

    // Ruler (fixed) above a scrolling grey desk that carries the white page, like Word's Print Layout.
    rulerBar_ = new QWidget(container); rulerBar_->setObjectName("wordRulerBar"); rulerBar_->setFixedHeight(22);
    ruler_ = new WordRuler(Qt::Horizontal, rulerBar_); ruler_->setObjectName("wordRuler");
    layout->addWidget(rulerBar_);

    scroll_ = new QScrollArea(container); scroll_->setObjectName("wordScroll"); scroll_->setWidgetResizable(true); scroll_->setFrameShape(QFrame::NoFrame);
    canvas_ = new QWidget; canvas_->setObjectName("wordCanvas");
    auto canvasLayout = new QVBoxLayout(canvas_);
    canvasLayout->setContentsMargins(24, 14, 24, 28); canvasLayout->setSpacing(0);
    pageSheet_ = new QFrame(canvas_); pageSheet_->setObjectName("wordPageSheet");
    auto sheetLayout = new QVBoxLayout(pageSheet_);
    sheetLayout->setContentsMargins(0, 0, 0, 0); sheetLayout->setSpacing(0);
    editor_->setParent(pageSheet_);
    editor_->setObjectName("wordEditor");
    editor_->setFrameShape(QFrame::NoFrame);
    editor_->setAcceptRichText(true);
    pageEdit_->setPagePlaceholder(tr("Bắt đầu viết tài liệu của bạn…"));
    editor_->setFont(QFont(QStringLiteral("Sans Serif"), 12));
    sheetLayout->addWidget(editor_, 0, Qt::AlignTop);
    canvasLayout->addWidget(pageSheet_, 0, Qt::AlignHCenter | Qt::AlignTop);
    canvasLayout->addStretch(1);
    scroll_->setWidget(canvas_);
    layout->addWidget(scroll_, 1);
    setCentralWidget(container);

    buildStatusBar();
    navTimer_ = new QTimer(this); navTimer_->setSingleShot(true); navTimer_->setInterval(250); connect(navTimer_, &QTimer::timeout, this, &WordWindow::refreshNavigation);
    pageTimer_ = new QTimer(this); pageTimer_->setSingleShot(true); pageTimer_->setInterval(400); connect(pageTimer_, &QTimer::timeout, this, &WordWindow::updatePageIndicator);
    connect(editor_, &QTextEdit::textChanged, this, [this] { markChanged(); updateStatus(); pageTimer_->start(); if (navDock_ && navDock_->isVisible()) navTimer_->start(); });
    connect(editor_, &QTextEdit::selectionChanged, this, [this] { updateStatus(false); applyPainter(); updatePictureTab(); });
    connect(editor_, &QTextEdit::cursorPositionChanged, this, [this] {
        const int level = editor_->textCursor().blockFormat().headingLevel();
        if (level >= 1 && level <= 3) styles_->setCurrentIndex(level); else if (styles_->currentIndex() >= 1 && styles_->currentIndex() <= 3) styles_->setCurrentIndex(0);
        updatePageIndicator(); updateTableTab(); updatePictureTab();
        QTimer::singleShot(0, this, [this] { ensureCaretVisible(); });
    });
    connect(editor_->document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged, this, [this] { updateEditorHeight(); updatePageIndicator(); });
    connect(scroll_->horizontalScrollBar(), &QScrollBar::valueChanged, this, [this] { positionRuler(); });
    editor_->viewport()->installEventFilter(this);
    editor_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(editor_, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) { showEditorContextMenu(pos); });
    scroll_->viewport()->installEventFilter(this);
    installEventFilter(this); // window title changes feed the title bar
    autoSaveTimer_ = new QTimer(this); autoSaveTimer_->setInterval(30000);
    connect(autoSaveTimer_, &QTimer::timeout, this, &WordWindow::triggerAutoSave);
    autoSaveTimer_->start();
    buildFileMenu();
    buildTellMe();
    darkMode_ = QSettings().value(QStringLiteral("hub/darkMode"), false).toBool();
    if (auto *darkAct = findChild<QAction *>(QStringLiteral("wordDarkMode"))) {
        QSignalBlocker b(darkAct);
        darkAct->setChecked(darkMode_);
    }
    setDarkMode(darkMode_);
    updatePageCanvas();
    updateStatus();
    titleLabel_->setText(windowTitle());
}
QAction *WordWindow::addTool(const QString &text, const QString &id, const QKeySequence &shortcut) {
    auto action = new QAction(text, this); action->setObjectName(id);
    if (const QIcon icon = Simhi::Word::ribbonIcon(id); !icon.isNull()) action->setIcon(icon);
    if (!shortcut.isEmpty()) { action->setShortcut(shortcut); action->setShortcutContext(Qt::WindowShortcut); addAction(action); }
    return action;
}
void WordWindow::buildTitleBar() {
    titleBar_ = new WordTitleBar(this); titleBar_->setFixedHeight(34);
    auto row = new QHBoxLayout(titleBar_); row->setContentsMargins(10, 0, 0, 0); row->setSpacing(8);
    auto logo = new QLabel(titleBar_); logo->setObjectName("wordLogo"); logo->setFixedSize(24, 24);
    QPixmap pm(48, 48); pm.setDevicePixelRatio(2); pm.fill(Qt::transparent);
    { QPainter p(&pm); p.setRenderHint(QPainter::Antialiasing); p.setBrush(QColor("#ffffff")); p.setPen(Qt::NoPen); p.drawRoundedRect(QRectF(1, 1, 22, 22), 4, 4);
      QFont f(QStringLiteral("Sans Serif")); f.setPixelSize(17); f.setBold(true); p.setFont(f); p.setPen(QColor("#2b579a")); p.drawText(QRectF(1, 1, 22, 22), Qt::AlignCenter, QStringLiteral("W")); }
    logo->setPixmap(pm); row->addWidget(logo);
    auto qat = new QFrame(titleBar_); qat->setObjectName("wordQat"); auto qatRow = new QHBoxLayout(qat); qatRow->setContentsMargins(3, 0, 3, 0); qatRow->setSpacing(0);
    auto saveAction = addTool(tr("Lưu"), "wordSave"); saveAction->setToolTip(tr("Lưu (Ctrl+S)")); connect(saveAction, &QAction::triggered, this, [this] { save(); });
    for (QAction *a : {saveAction, undoAction_, redoAction_}) {
        auto b = new QToolButton(qat); b->setObjectName("qatButton"); b->setDefaultAction(a); b->setIconSize(QSize(16, 16)); b->setToolButtonStyle(Qt::ToolButtonIconOnly); b->setAutoRaise(true); b->setFocusPolicy(Qt::NoFocus); qatRow->addWidget(b);
    }
    row->addWidget(qat);
    row->addStretch(1);
    titleLabel_ = new QLabel(titleBar_); titleLabel_->setObjectName("wordTitleText"); titleLabel_->setAlignment(Qt::AlignCenter);
    // Some platform themes paint QLabel with the window colour; make the title unconditionally white on the blue bar.
    titleLabel_->setAutoFillBackground(false); titleLabel_->setAttribute(Qt::WA_TranslucentBackground);
    { QPalette pal = titleLabel_->palette(); pal.setColor(QPalette::WindowText, Qt::white); pal.setColor(QPalette::Window, Qt::transparent); pal.setColor(QPalette::Base, Qt::transparent); titleLabel_->setPalette(pal); }
    titleLabel_->setStyleSheet(QStringLiteral("QLabel#wordTitleText { color: #ffffff; background: transparent; border: none; font-size: 12px; padding: 0 8px; }"));
    row->addWidget(titleLabel_);
    row->addStretch(1);
    static_cast<WordTitleBar *>(titleBar_)->addCaptionButtons(row);
}
void WordWindow::buildRibbonTabs() {
    ribbon_ = new QTabWidget(this); ribbon_->setObjectName("wordRibbon"); ribbon_->setDocumentMode(true); ribbon_->tabBar()->setExpanding(false); ribbon_->tabBar()->setDrawBase(false); ribbon_->tabBar()->setFocusPolicy(Qt::NoFocus);
    auto fileTab = new QWidget; fileTab->setFixedHeight(104); ribbon_->addTab(fileTab, tr("Tệp"));
    const auto add = [this](const QString &name) { auto page = new Page; ribbon_->addTab(page, name); return page; };
    auto home = add(tr("Trang đầu")); auto insert = add(tr("Chèn")); auto layoutPage = add(tr("Bố cục")); auto references = add(tr("Tham chiếu"));
    auto mailings = add(tr("Thư tín")); auto review = add(tr("Xem lại")); auto view = add(tr("Xem"));
    auto table = add(tr("Bố cục bảng")); tablePageIndex_ = ribbon_->indexOf(table); ribbon_->setTabVisible(tablePageIndex_, false);
    auto picture = add(tr("Định dạng ảnh")); picturePageIndex_ = ribbon_->indexOf(picture); ribbon_->setTabVisible(picturePageIndex_, false);
    buildHomeTools(home); buildInsertTools(insert); buildLayoutTools(layoutPage); buildReferenceTools(references); buildMailTools(mailings); buildReviewTools(review); buildViewTools(view); buildTableTools(table); buildPictureTools(picture);
    ribbon_->setCurrentIndex(1); lastRibbonTab_ = 1;
    // The "Tệp" tab opens the file menu instead of switching pages.
    connect(ribbon_, &QTabWidget::currentChanged, this, [this](int index) {
        if (index != 0) { lastRibbonTab_ = index; return; }
        ribbon_->setCurrentIndex(lastRibbonTab_);
        QTimer::singleShot(0, this, [this] {
            if (menuBar()->actions().isEmpty()) return;
            if (auto menu = menuBar()->actions().first()->menu()) menu->popup(ribbon_->tabBar()->mapToGlobal(ribbon_->tabBar()->tabRect(0).bottomLeft()));
        });
    });
}
void WordWindow::buildStatusBar() {
    auto bar = statusBar(); bar->setSizeGripEnabled(false);
    pageLabel_ = new QLabel(tr("Trang 1 / 1"), this); pageLabel_->setObjectName("wordPageLabel"); bar->addPermanentWidget(pageLabel_);
    count_ = new QLabel(this); count_->setObjectName("wordCount"); bar->addPermanentWidget(count_);
    auto lang = new QLabel(tr("Tiếng Việt"), this); lang->setObjectName("wordLanguage"); bar->addPermanentWidget(lang);
    // view buttons, as in Word's status bar
    auto read = new QToolButton(this); read->setObjectName("statusViewButton"); read->setAutoRaise(true); read->setFocusPolicy(Qt::NoFocus);
    if (auto a = findChild<QAction *>("wordReadMode")) { read->setDefaultAction(a); read->setToolButtonStyle(Qt::ToolButtonIconOnly); }
    read->setIconSize(QSize(16, 16)); bar->addPermanentWidget(read);
    auto zoomOutBtn = new QToolButton(this); zoomOutBtn->setObjectName("statusViewButton"); zoomOutBtn->setText(QStringLiteral("\u2212")); zoomOutBtn->setAutoRaise(true); zoomOutBtn->setFocusPolicy(Qt::NoFocus);
    zoomSlider_ = new QSlider(Qt::Horizontal, this); zoomSlider_->setObjectName("wordZoomSlider"); zoomSlider_->setRange(50, 200); zoomSlider_->setValue(100); zoomSlider_->setFixedWidth(110);
    auto zoomInBtn = new QToolButton(this); zoomInBtn->setObjectName("statusViewButton"); zoomInBtn->setText(QStringLiteral("+")); zoomInBtn->setAutoRaise(true); zoomInBtn->setFocusPolicy(Qt::NoFocus);
    zoomLabel_ = new QLabel(QStringLiteral("100%"), this); zoomLabel_->setObjectName("wordZoomLabel"); zoomLabel_->setMinimumWidth(44); zoomLabel_->setAlignment(Qt::AlignCenter);
    connect(zoomOutBtn, &QToolButton::clicked, this, [this] { setZoomPercent(zoomPercent_ - 10); });
    connect(zoomInBtn, &QToolButton::clicked, this, [this] { setZoomPercent(zoomPercent_ + 10); });
    connect(zoomSlider_, &QSlider::valueChanged, this, [this](int v) { setZoomPercent(v); });
    bar->addPermanentWidget(zoomOutBtn); bar->addPermanentWidget(zoomSlider_); bar->addPermanentWidget(zoomInBtn); bar->addPermanentWidget(zoomLabel_);
}
void WordWindow::resizeEvent(QResizeEvent *event) { EditorWindow::resizeEvent(event); positionRuler(); }
Qt::Edges WordWindow::edgesAt(const QPoint &p) const {
    if (isMaximized() || isFullScreen()) return {};
    Qt::Edges e;
    const int corner = 14;
    if (p.x() < kEdge || (p.x() < corner && p.y() < kEdge) || (p.x() < corner && p.y() >= height() - kEdge)) e |= Qt::LeftEdge;
    if (p.x() >= width() - kEdge || (p.x() >= width() - corner && p.y() < kEdge) || (p.x() >= width() - corner && p.y() >= height() - kEdge)) e |= Qt::RightEdge;
    if (p.y() < kEdge || (p.y() < corner && p.x() < kEdge) || (p.y() < corner && p.x() >= width() - kEdge)) e |= Qt::TopEdge;
    if (p.y() >= height() - kEdge || (p.y() >= height() - corner && p.x() < kEdge) || (p.y() >= height() - corner && p.x() >= width() - kEdge)) e |= Qt::BottomEdge;
    return e;
}
void WordWindow::mouseMoveEvent(QMouseEvent *event) {
    const Qt::Edges e = edgesAt(event->position().toPoint());
    if ((e & Qt::LeftEdge && e & Qt::TopEdge) || (e & Qt::RightEdge && e & Qt::BottomEdge)) setCursor(Qt::SizeFDiagCursor);
    else if ((e & Qt::RightEdge && e & Qt::TopEdge) || (e & Qt::LeftEdge && e & Qt::BottomEdge)) setCursor(Qt::SizeBDiagCursor);
    else if (e & (Qt::LeftEdge | Qt::RightEdge)) setCursor(Qt::SizeHorCursor);
    else if (e & (Qt::TopEdge | Qt::BottomEdge)) setCursor(Qt::SizeVerCursor);
    else unsetCursor();
    EditorWindow::mouseMoveEvent(event);
}
void WordWindow::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) if (const Qt::Edges e = edgesAt(event->position().toPoint()); e && windowHandle()) { windowHandle()->startSystemResize(e); event->accept(); return; }
    EditorWindow::mousePressEvent(event);
}
void WordWindow::leaveEvent(QEvent *event) { unsetCursor(); EditorWindow::leaveEvent(event); }
void WordWindow::changeEvent(QEvent *event) {
    EditorWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange) {
        const int m = (isMaximized() || isFullScreen()) ? 0 : kEdge;
        setContentsMargins(m, m, m, m);
        if (titleBar_) static_cast<WordTitleBar *>(titleBar_)->refreshMaximizeState();
    }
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
