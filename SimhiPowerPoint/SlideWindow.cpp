#include "SimhiPowerPoint/SlideWindow.h"
#include "Core/FileIO.h"
#include "SimhiPowerPoint/PptDocument.h"
#include "SimhiPowerPoint/PptIcons.h"
#include "SimhiPowerPoint/SlideCanvas.h"
#include "SimhiPowerPoint/SlideShowDialog.h"
#include "SimhiWord/WordRibbon.h"
#include "SimhiWord/WordTitleBar.h"
#include <QAction>
#include <QColorDialog>
#include <QComboBox>
#include <QCompleter>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QImageReader>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QPrinter>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QSplitter>
#include <QStatusBar>
#include <QStringListModel>
#include <QTabBar>
#include <QTabWidget>
#include <QTextEdit>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWindow>
#include <algorithm>

using namespace Simhi::Ppt;
using Simhi::Word::RibbonGroup;
using Simhi::Word::RibbonPage;
using Simhi::Word::makeColorMenu;

SlideWindow::SlideWindow(RecentCallback recent)
    : EditorWindow(tr("Simhi PowerPoint"),
                   tr("Bản trình chiếu Simhi (*.simhislides);;PowerPoint (*.pptx)"),
                   QStringLiteral("simhislides"),
                   std::move(recent)) {
    const SlideTheme theme = findTheme(pres_.themeId);
    pres_.slides.append(makeSlideWithLayout(SlideLayout::TitleSlide, theme));

    resize(1260, 800);
    setWindowFlag(Qt::FramelessWindowHint, true);
    setMouseTracking(true);
    setContentsMargins(kEdge, kEdge, kEdge, kEdge);
    menuBar()->setFixedHeight(0);

    auto *container = new QWidget(this);
    container->setObjectName("pptContainer");
    auto *layout = new QVBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    buildTitleBar();
    layout->addWidget(titleBar_);

    buildRibbonTabs();
    layout->addWidget(ribbon_);

    // Main workspace: thumbnail strip on left, slide canvas + speaker notes on right
    auto *hSplit = new QSplitter(Qt::Horizontal, container);
    hSplit->setObjectName("pptSplitter");

    thumbs_ = new QListWidget(hSplit);
    thumbs_->setObjectName("pptThumbs");
    thumbs_->setIconSize(QSize(168, 96));
    thumbs_->setViewMode(QListView::IconMode);
    thumbs_->setFlow(QListView::TopToBottom);
    thumbs_->setWrapping(false);
    thumbs_->setResizeMode(QListView::Adjust);
    thumbs_->setSpacing(8);
    thumbs_->setMinimumWidth(196);
    thumbs_->setMaximumWidth(260);
    thumbs_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(thumbs_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (!syncingUi_ && row >= 0) selectSlide(row);
    });
    connect(thumbs_, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        showSlideListContextMenu(pos);
    });

    auto *vSplit = new QSplitter(Qt::Vertical, hSplit);
    vSplit->setObjectName("pptSplitter");

    canvas_ = new SlideCanvas(vSplit);
    connect(canvas_, &SlideCanvas::selectionChanged, this, [this] { syncFormatControls(); });
    connect(canvas_, &SlideCanvas::slideModified, this, [this] {
        updateThumbnailAt(currentSlide_);
        markChanged();
    });
    connect(canvas_, &SlideCanvas::contextMenuRequestedAt, this, [this](const QPoint &gPos, int hit) {
        showCanvasContextMenu(gPos, hit);
    });

    notesPanel_ = new QWidget(vSplit);
    notesPanel_->setObjectName("pptNotesPanel");
    auto *nLay = new QVBoxLayout(notesPanel_);
    nLay->setContentsMargins(10, 4, 10, 6);
    nLay->setSpacing(2);
    auto *nLabel = new QLabel(tr("Ghi chú diễn giả"), notesPanel_);
    nLabel->setObjectName("pptNotesLabel");
    notesEdit_ = new QTextEdit(notesPanel_);
    notesEdit_->setObjectName("pptNotesEdit");
    notesEdit_->setPlaceholderText(tr("Nhấp để thêm ghi chú…"));
    notesEdit_->setMaximumHeight(90);
    connect(notesEdit_, &QTextEdit::textChanged, this, [this] {
        if (syncingUi_) return;
        if (Slide *s = currentSlide()) { s->notes = notesEdit_->toPlainText(); markChanged(); }
    });
    nLay->addWidget(nLabel);
    nLay->addWidget(notesEdit_);

    vSplit->addWidget(canvas_);
    vSplit->addWidget(notesPanel_);
    vSplit->setStretchFactor(0, 1);
    vSplit->setSizes({520, 96});

    hSplit->addWidget(thumbs_);
    hSplit->addWidget(vSplit);
    hSplit->setStretchFactor(1, 1);
    hSplit->setSizes({212, 1040});
    layout->addWidget(hSplit, 1);

    setCentralWidget(container);

    buildStatusBar();
    buildFileMenu();
    buildTellMe();

    // Shortcuts
    auto addShortcut = [this](const QKeySequence &ks, const std::function<void()> &fn) {
        auto *a = new QAction(this); a->setShortcut(ks); a->setShortcutContext(Qt::WindowShortcut); addAction(a);
        connect(a, &QAction::triggered, this, fn);
    };
    addShortcut(QKeySequence::New, [this] { newPresentation(); });
    addShortcut(QKeySequence::Open, [this] {
        const QString p = QFileDialog::getOpenFileName(this, tr("Mở bản trình chiếu"), {}, tr("Simhi Slides (*.simhislides)"));
        if (!p.isEmpty()) openPath(p);
    });
    addShortcut(QKeySequence::Save, [this] { save(); });
    addShortcut(QKeySequence::SaveAs, [this] {
        const QString p = QFileDialog::getSaveFileName(this, tr("Lưu bản trình chiếu"), {}, tr("Simhi Slides (*.simhislides);;PowerPoint (*.pptx);;OpenDocument (*.odp)"));
        if (p.isEmpty()) return;
        QString err; if (!saveDocument(p, err)) QMessageBox::warning(this, tr("Lỗi lưu"), err);
    });
    addShortcut(QKeySequence(Qt::CTRL | Qt::Key_M), [this] { addSlideWithLayout(SlideLayout::TitleAndContent); });
    addShortcut(QKeySequence(Qt::CTRL | Qt::Key_D), [this] {
        if (canvas_ && canvas_->selectedIndex() >= 0) duplicateSelectedElement();
        else duplicateCurrentSlide();
    });
    addShortcut(QKeySequence::Undo, [this] { undo(); });
    addShortcut(QKeySequence::Redo, [this] { redo(); });
    addShortcut(QKeySequence(Qt::Key_F5), [this] { startSlideShow(0); });
    addShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F5), [this] { startSlideShow(currentSlide_); });

    installEventFilter(this);

    darkMode_ = QSettings().value(QStringLiteral("hub/darkMode"), false).toBool();
    if (darkAct_) { QSignalBlocker b(darkAct_); darkAct_->setChecked(darkMode_); }
    applyPptTheme();
    refreshThumbnails();
    selectSlide(0);
    titleLabel_->setText(windowTitle());
}

QAction *SlideWindow::addTool(const QString &text, const QString &id, const QKeySequence &shortcut) {
    auto *action = new QAction(text, this);
    action->setObjectName(id);
    if (const QIcon icon = pptIcon(id); !icon.isNull()) action->setIcon(icon);
    if (!shortcut.isEmpty()) {
        action->setShortcut(shortcut);
        action->setShortcutContext(Qt::WindowShortcut);
        addAction(action);
    }
    return action;
}

void SlideWindow::buildTitleBar() {
    titleBar_ = new WordTitleBar(this);
    titleBar_->setObjectName("pptTitleBar");
    titleBar_->setFixedHeight(34);
    auto *row = new QHBoxLayout(titleBar_);
    row->setContentsMargins(10, 0, 0, 0);
    row->setSpacing(8);

    auto *logo = new QLabel(titleBar_);
    logo->setFixedSize(24, 24);
    QPixmap pm(48, 48);
    pm.setDevicePixelRatio(2);
    pm.fill(Qt::transparent);
    {
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(QColor("#ffffff"));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(1, 1, 22, 22), 4, 4);
        QFont f(QStringLiteral("Sans Serif"));
        f.setPixelSize(16);
        f.setBold(true);
        p.setFont(f);
        p.setPen(QColor("#c43e1c"));
        p.drawText(QRectF(1, 1, 22, 22), Qt::AlignCenter, QStringLiteral("P"));
    }
    logo->setPixmap(pm);
    row->addWidget(logo);

    auto *qat = new QFrame(titleBar_);
    qat->setObjectName("pptQat");
    auto *qatRow = new QHBoxLayout(qat);
    qatRow->setContentsMargins(3, 0, 3, 0);
    qatRow->setSpacing(0);
    auto *saveAct = addTool(tr("Lưu"), "wordSave");
    saveAct->setToolTip(tr("Lưu (Ctrl+S)"));
    connect(saveAct, &QAction::triggered, this, [this] { save(); });
    auto *playAct = addTool(tr("Trình chiếu"), "ppPlay");
    playAct->setToolTip(tr("Bắt đầu từ đầu (F5)"));
    connect(playAct, &QAction::triggered, this, [this] { startSlideShow(0); });
    for (QAction *a : {saveAct, playAct}) {
        auto *b = new QToolButton(qat);
        b->setObjectName("qatButton");
        b->setDefaultAction(a);
        b->setIconSize(QSize(16, 16));
        b->setToolButtonStyle(Qt::ToolButtonIconOnly);
        b->setAutoRaise(true);
        b->setFocusPolicy(Qt::NoFocus);
        qatRow->addWidget(b);
    }
    row->addWidget(qat);
    row->addStretch(1);

    titleLabel_ = new QLabel(titleBar_);
    titleLabel_->setObjectName("pptTitleText");
    titleLabel_->setAlignment(Qt::AlignCenter);
    titleLabel_->setAutoFillBackground(false);
    titleLabel_->setAttribute(Qt::WA_TranslucentBackground);
    titleLabel_->setStyleSheet(QStringLiteral("QLabel#pptTitleText { color: #ffffff; background: transparent; border: none; font-size: 12px; padding: 0 8px; }"));
    row->addWidget(titleLabel_);
    row->addStretch(1);

    static_cast<WordTitleBar *>(titleBar_)->addCaptionButtons(row);
}

void SlideWindow::buildRibbonTabs() {
    ribbon_ = new QTabWidget(this);
    ribbon_->setObjectName("pptRibbon");
    ribbon_->setDocumentMode(true);
    ribbon_->tabBar()->setExpanding(false);
    ribbon_->tabBar()->setDrawBase(false);
    ribbon_->tabBar()->setFocusPolicy(Qt::NoFocus);

    auto *fileTab = new QWidget;
    fileTab->setFixedHeight(104);
    ribbon_->addTab(fileTab, tr("Tệp"));

    const auto add = [this](const QString &name) {
        auto *page = new Page;
        ribbon_->addTab(page, name);
        return page;
    };
    auto *home = add(tr("Trang đầu"));
    auto *insert = add(tr("Chèn"));
    auto *design = add(tr("Thiết kế"));
    auto *trans = add(tr("Chuyển cảnh"));
    auto *anim = add(tr("Hoạt ảnh"));
    auto *show = add(tr("Trình chiếu"));
    auto *review = add(tr("Xem lại"));
    auto *view = add(tr("Xem"));
    auto *help = add(tr("Trợ giúp"));

    buildHomeTools(home);
    buildInsertTools(insert);
    buildDesignTools(design);
    buildTransitionsTools(trans);
    buildAnimationsTools(anim);
    buildSlideShowTools(show);
    buildReviewTools(review);
    buildViewTools(view);
    buildHelpTools(help);

    ribbon_->setCurrentIndex(1);
    lastRibbonTab_ = 1;

    connect(ribbon_, &QTabWidget::currentChanged, this, [this](int index) {
        if (index != 0) { lastRibbonTab_ = index; return; }
        ribbon_->setCurrentIndex(lastRibbonTab_);
        QTimer::singleShot(0, this, [this] {
            if (fileMenu_)
                fileMenu_->popup(ribbon_->tabBar()->mapToGlobal(ribbon_->tabBar()->tabRect(0).bottomLeft()));
        });
    });
}

void SlideWindow::buildHomeTools(Page *home) {
    // Slides group
    auto *slidesG = home->addGroup(tr("Trang chiếu"));
    auto *newMenu = new QMenu(this);
    connect(newMenu->addAction(tr("Trang tiêu đề")), &QAction::triggered, this, [this] { addSlideWithLayout(SlideLayout::TitleSlide); });
    connect(newMenu->addAction(tr("Tiêu đề & Nội dung")), &QAction::triggered, this, [this] { addSlideWithLayout(SlideLayout::TitleAndContent); });
    connect(newMenu->addAction(tr("Hai cột")), &QAction::triggered, this, [this] { addSlideWithLayout(SlideLayout::TwoColumn); });
    connect(newMenu->addAction(tr("Tiêu đề phần")), &QAction::triggered, this, [this] { addSlideWithLayout(SlideLayout::SectionHeader); });
    connect(newMenu->addAction(tr("Trang trống")), &QAction::triggered, this, [this] { addSlideWithLayout(SlideLayout::Blank); });
    slidesG->addLargeMenu(tr("Trang\nmới"), pptIcon("ppNewSlide"), newMenu);

    auto *sCol = slidesG->addBlock();
    auto *dupAct = addTool(tr("Nhân bản"), "ppDupSlide");
    auto *delAct = addTool(tr("Xóa trang"), "ppDelSlide");
    connect(dupAct, &QAction::triggered, this, [this] { duplicateCurrentSlide(); });
    connect(delAct, &QAction::triggered, this, [this] { deleteCurrentSlide(); });

    auto *layoutMenu = new QMenu(this);
    connect(layoutMenu->addAction(tr("Trang tiêu đề")), &QAction::triggered, this, [this] { applyLayoutToCurrent(SlideLayout::TitleSlide); });
    connect(layoutMenu->addAction(tr("Tiêu đề & Nội dung")), &QAction::triggered, this, [this] { applyLayoutToCurrent(SlideLayout::TitleAndContent); });
    connect(layoutMenu->addAction(tr("Hai cột")), &QAction::triggered, this, [this] { applyLayoutToCurrent(SlideLayout::TwoColumn); });
    connect(layoutMenu->addAction(tr("Tiêu đề phần")), &QAction::triggered, this, [this] { applyLayoutToCurrent(SlideLayout::SectionHeader); });
    connect(layoutMenu->addAction(tr("Trang trống")), &QAction::triggered, this, [this] { applyLayoutToCurrent(SlideLayout::Blank); });
    slidesG->addSmallMenu(sCol, tr("Bố cục"), pptIcon("ppLayout"), layoutMenu, true);
    slidesG->addSmall(sCol, dupAct, true);
    slidesG->addSmall(sCol, delAct, true);

    // Font group
    auto *fontG = home->addGroup(tr("Phông chữ"));
    auto *fCol = fontG->addBlock();
    auto *fRow1 = fontG->addRow(fCol);
    fontBox_ = new QFontComboBox(fontG);
    fontBox_->setFixedWidth(135);
    connect(fontBox_, &QFontComboBox::currentFontChanged, this, [this](const QFont &f) {
        if (syncingUi_) return;
        if (auto *el = selectedElement()) { el->fontFamily = f.family(); canvas_->update(); updateThumbnailAt(currentSlide_); markChanged(); }
    });
    fRow1->addWidget(fontBox_);
    fontSize_ = new QComboBox(fontG);
    fontSize_->setEditable(true);
    fontSize_->setFixedWidth(50);
    for (int sz : {12, 14, 16, 18, 20, 24, 28, 32, 36, 40, 48, 54, 64}) fontSize_->addItem(QString::number(sz));
    fontSize_->setCurrentText(QStringLiteral("20"));
    connect(fontSize_, &QComboBox::currentTextChanged, this, [this](const QString &t) {
        if (syncingUi_) return;
        bool ok = false; const int sz = t.toInt(&ok);
        if (ok && sz >= 8 && sz <= 120) {
            if (auto *el = selectedElement()) { el->fontSize = sz; canvas_->update(); updateThumbnailAt(currentSlide_); markChanged(); }
        }
    });
    fRow1->addWidget(fontSize_);

    auto *fRow2 = fontG->addRow(fCol);
    boldAct_ = addTool(tr("Đậm"), "wordBold", QKeySequence::Bold); boldAct_->setCheckable(true);
    italicAct_ = addTool(tr("Nghiêng"), "wordItalic", QKeySequence::Italic); italicAct_->setCheckable(true);
    underAct_ = addTool(tr("Gạch chân"), "wordUnderline", QKeySequence::Underline); underAct_->setCheckable(true);
    connect(boldAct_, &QAction::toggled, this, [this](bool on) {
        if (!syncingUi_) if (auto *el = selectedElement()) { el->bold = on; canvas_->update(); updateThumbnailAt(currentSlide_); markChanged(); }
    });
    connect(italicAct_, &QAction::toggled, this, [this](bool on) {
        if (!syncingUi_) if (auto *el = selectedElement()) { el->italic = on; canvas_->update(); updateThumbnailAt(currentSlide_); markChanged(); }
    });
    connect(underAct_, &QAction::toggled, this, [this](bool on) {
        if (!syncingUi_) if (auto *el = selectedElement()) { el->underline = on; canvas_->update(); updateThumbnailAt(currentSlide_); markChanged(); }
    });
    fontG->addSmall(fRow2, boldAct_, false);
    fontG->addSmall(fRow2, italicAct_, false);
    fontG->addSmall(fRow2, underAct_, false);

    textColorAct_ = addTool(tr("Màu chữ"), "wordColor");
    textColorAct_->setIcon(pptIcon("wordColor", lastTextColor_));
    auto *tcMenu = makeColorMenu(this, [this](const QColor &c) {
        lastTextColor_ = c;
        textColorAct_->setIcon(pptIcon("wordColor", c));
        if (auto *el = selectedElement()) { el->textColor = c; canvas_->update(); updateThumbnailAt(currentSlide_); markChanged(); }
    }, tr("Màu tự động"), [this] {
        if (auto *el = selectedElement()) { el->textColor = findTheme(pres_.themeId).bodyColor; canvas_->update(); markChanged(); }
    });
    connect(textColorAct_, &QAction::triggered, this, [this] {
        if (auto *el = selectedElement()) { el->textColor = lastTextColor_; canvas_->update(); updateThumbnailAt(currentSlide_); markChanged(); }
    });
    fontG->addSmall(fRow2, textColorAct_, false, tcMenu);

    fillColorAct_ = addTool(tr("Màu nền"), "ppBgColor");
    fillColorAct_->setIcon(pptIcon("ppBgColor", lastFillColor_));
    auto *fcMenu = makeColorMenu(this, [this](const QColor &c) {
        lastFillColor_ = c;
        fillColorAct_->setIcon(pptIcon("ppBgColor", c));
        if (auto *el = selectedElement()) { el->fillColor = c; canvas_->update(); updateThumbnailAt(currentSlide_); markChanged(); }
    }, tr("Không tô"), [this] {
        if (auto *el = selectedElement()) { el->fillColor = Qt::transparent; canvas_->update(); updateThumbnailAt(currentSlide_); markChanged(); }
    });
    connect(fillColorAct_, &QAction::triggered, this, [this] {
        if (auto *el = selectedElement()) { el->fillColor = lastFillColor_; canvas_->update(); updateThumbnailAt(currentSlide_); markChanged(); }
    });
    fontG->addSmall(fRow2, fillColorAct_, false, fcMenu);

    // Alignment
    auto *alignG = home->addGroup(tr("Đoạn văn"));
    auto *aRow = alignG->addRow(alignG->addBlock());
    auto *aL = addTool(tr("Căn trái"), "wordAlignLeft");
    auto *aC = addTool(tr("Căn giữa"), "wordAlignCenter");
    auto *aR = addTool(tr("Căn phải"), "wordAlignRight");
    connect(aL, &QAction::triggered, this, [this] { if (auto *el = selectedElement()) { el->align = Qt::AlignLeft | Qt::AlignTop; canvas_->update(); markChanged(); } });
    connect(aC, &QAction::triggered, this, [this] { if (auto *el = selectedElement()) { el->align = Qt::AlignCenter; canvas_->update(); markChanged(); } });
    connect(aR, &QAction::triggered, this, [this] { if (auto *el = selectedElement()) { el->align = Qt::AlignRight | Qt::AlignTop; canvas_->update(); markChanged(); } });
    alignG->addSmall(aRow, aL, false);
    alignG->addSmall(aRow, aC, false);
    alignG->addSmall(aRow, aR, false);

    // Drawing
    auto *drawG = home->addGroup(tr("Vẽ"));
    auto *tbAct = addTool(tr("Hộp\nvăn bản"), "ppTextBox");
    connect(tbAct, &QAction::triggered, this, [this] { insertElement(ElementKind::TextBox); });
    drawG->addLarge(tbAct);
    auto *shapeMenu = new QMenu(this);
    connect(shapeMenu->addAction(pptIcon("ppRect"), tr("Hình chữ nhật")), &QAction::triggered, this, [this] { insertElement(ElementKind::Rect); });
    connect(shapeMenu->addAction(pptIcon("ppRounded"), tr("Chữ nhật bo góc")), &QAction::triggered, this, [this] { insertElement(ElementKind::RoundedRect); });
    connect(shapeMenu->addAction(pptIcon("ppEllipse"), tr("Hình elip / tròn")), &QAction::triggered, this, [this] { insertElement(ElementKind::Ellipse); });
    connect(shapeMenu->addAction(pptIcon("ppTriangle"), tr("Hình tam giác")), &QAction::triggered, this, [this] { insertElement(ElementKind::Triangle); });
    connect(shapeMenu->addAction(pptIcon("ppLine"), tr("Đường thẳng")), &QAction::triggered, this, [this] { insertElement(ElementKind::Line); });
    drawG->addLargeMenu(tr("Hình\ndạng"), pptIcon("ppRect"), shapeMenu);
}

void SlideWindow::buildInsertTools(Page *insert) {
    auto *sG = insert->addGroup(tr("Trang chiếu"));
    auto *newS = addTool(tr("Trang\nmới"), "ppNewSlide");
    connect(newS, &QAction::triggered, this, [this] { addSlideWithLayout(SlideLayout::TitleAndContent); });
    sG->addLarge(newS);

    auto *tG = insert->addGroup(tr("Văn bản & Hình ảnh"));
    auto *tb = addTool(tr("Hộp\nvăn bản"), "ppTextBox");
    auto *pic = addTool(tr("Chèn\nảnh"), "ppPicture");
    connect(tb, &QAction::triggered, this, [this] { insertElement(ElementKind::TextBox); });
    connect(pic, &QAction::triggered, this, [this] { insertPicture(); });
    tG->addLarge(tb);
    tG->addLarge(pic);

    auto *shG = insert->addGroup(tr("Hình dạng"));
    for (const auto &pr : QList<QPair<QString, QPair<QString, ElementKind>>>{
             {tr("Chữ nhật"), {"ppRect", ElementKind::Rect}},
             {tr("Bo góc"), {"ppRounded", ElementKind::RoundedRect}},
             {tr("Elip"), {"ppEllipse", ElementKind::Ellipse}},
             {tr("Tam giác"), {"ppTriangle", ElementKind::Triangle}},
             {tr("Mũi tên"), {"ppTransition", ElementKind::Arrow}},
             {tr("Đường"), {"ppLine", ElementKind::Line}}}) {
        auto *a = addTool(pr.first, pr.second.first);
        connect(a, &QAction::triggered, this, [this, k = pr.second.second] { insertElement(k); });
        shG->addLarge(a);
    }

    auto *dataG = insert->addGroup(tr("Bảng & Biểu đồ"));
    auto *tblAct = addTool(tr("Bảng\n3×3"), "ppGrid");
    connect(tblAct, &QAction::triggered, this, [this] { insertTable(3, 3); });
    dataG->addLarge(tblAct);

    auto *chartMenu = new QMenu(this);
    connect(chartMenu->addAction(tr("Biểu đồ Cột (Bar)")), &QAction::triggered, this, [this] { insertChart(ChartKind::Bar); });
    connect(chartMenu->addAction(tr("Biểu đồ Đường (Line)")), &QAction::triggered, this, [this] { insertChart(ChartKind::Line); });
    connect(chartMenu->addAction(tr("Biểu đồ Tròn (Pie)")), &QAction::triggered, this, [this] { insertChart(ChartKind::Pie); });
    connect(chartMenu->addAction(tr("Biểu đồ Vùng (Area)")), &QAction::triggered, this, [this] { insertChart(ChartKind::Area); });
    dataG->addLargeMenu(tr("Biểu\nđồ"), pptIcon("ppTheme"), chartMenu);
}

void SlideWindow::buildDesignTools(Page *design) {
    auto *themeG = design->addGroup(tr("Chủ đề (Themes)"));
    auto *themeMenu = new QMenu(this);
    for (const auto &t : builtinThemes()) {
        auto *a = themeMenu->addAction(t.name);
        connect(a, &QAction::triggered, this, [this, id = t.id] {
            pres_.themeId = id;
            canvas_->setSlide(currentSlide(), findTheme(id), pres_.widescreen);
            refreshThumbnails();
            updateStatusBar();
            markChanged();
        });
    }
    themeG->addLargeMenu(tr("Chọn\nchủ đề"), pptIcon("ppTheme"), themeMenu);

    auto *bgG = design->addGroup(tr("Nền & Kích thước"));
    auto *bgAct = addTool(tr("Màu nền\ntrang"), "ppBgColor");
    connect(bgAct, &QAction::triggered, this, [this] {
        Slide *s = currentSlide();
        if (!s) return;
        const QColor c = QColorDialog::getColor(s->customBg.isValid() ? s->customBg : findTheme(pres_.themeId).background, this);
        if (c.isValid()) {
            s->customBg = c;
            canvas_->update();
            updateThumbnailAt(currentSlide_);
            markChanged();
        }
    });
    bgG->addLarge(bgAct);

    auto *gradAct = addTool(tr("Nền\nGradient"), "ppBgColor");
    gradAct->setCheckable(true);
    connect(gradAct, &QAction::toggled, this, [this](bool on) {
        if (Slide *s = currentSlide()) { s->useGradientBg = on; canvas_->update(); updateThumbnailAt(currentSlide_); markChanged(); }
    });
    bgG->addLarge(gradAct);

    auto *aspMenu = new QMenu(this);
    connect(aspMenu->addAction(tr("Màn ảnh rộng (16:9)")), &QAction::triggered, this, [this] {
        pres_.widescreen = true;
        canvas_->setSlide(currentSlide(), findTheme(pres_.themeId), true);
        markChanged();
    });
    connect(aspMenu->addAction(tr("Chuẩn (4:3)")), &QAction::triggered, this, [this] {
        pres_.widescreen = false;
        canvas_->setSlide(currentSlide(), findTheme(pres_.themeId), false);
        markChanged();
    });
    bgG->addLargeMenu(tr("Tỉ lệ\ntrang"), pptIcon("ppAspect"), aspMenu);
}

void SlideWindow::buildTransitionsTools(Page *trans) {
    auto *g = trans->addGroup(tr("Chuyển trang chiếu"));
    for (const auto &pr : QList<QPair<QString, TransitionType>>{
             {tr("Không"), TransitionType::None},
             {tr("Mờ dần"), TransitionType::Fade},
             {tr("Trượt ngang"), TransitionType::SlideLeft},
             {tr("Thu phóng"), TransitionType::Zoom}}) {
        auto *a = addTool(pr.first, "ppTransition");
        connect(a, &QAction::triggered, this, [this, tt = pr.second] {
            if (Slide *s = currentSlide()) { s->transition = tt; markChanged(); }
        });
        g->addLarge(a);
    }
}

void SlideWindow::buildSlideShowTools(Page *show) {
    auto *g = show->addGroup(tr("Bắt đầu trình chiếu"));
    auto *fromStart = addTool(tr("Từ đầu\n(F5)"), "ppPlay");
    auto *fromCur = addTool(tr("Từ trang\nnày"), "ppPlayCur");
    connect(fromStart, &QAction::triggered, this, [this] { startSlideShow(0); });
    connect(fromCur, &QAction::triggered, this, [this] { startSlideShow(currentSlide_); });
    g->addLarge(fromStart);
    g->addLarge(fromCur);

    auto *notesG = show->addGroup(tr("Diễn giả"));
    notesToggleAct_ = addTool(tr("Ghi chú\ndiễn giả"), "ppNotes");
    notesToggleAct_->setCheckable(true);
    notesToggleAct_->setChecked(true);
    connect(notesToggleAct_, &QAction::toggled, this, [this](bool on) {
        if (notesPanel_) notesPanel_->setVisible(on);
    });
    notesG->addLarge(notesToggleAct_);
}

void SlideWindow::buildViewTools(Page *view) {
    auto *sG = view->addGroup(tr("Hiển thị"));
    guidesAct_ = addTool(tr("Đường\ndẫn căn"), "ppGrid");
    guidesAct_->setCheckable(true);
    connect(guidesAct_, &QAction::toggled, this, [this](bool on) {
        if (canvas_) canvas_->setShowGuides(on);
    });
    sG->addLarge(guidesAct_);

    auto *zG = view->addGroup(tr("Thu phóng"));
    auto *z100 = addTool(tr("100%"), "wordZoom100");
    auto *zIn = addTool(tr("Phóng to"), "wordZoomIn");
    auto *zOut = addTool(tr("Thu nhỏ"), "wordZoomOut");
    connect(z100, &QAction::triggered, this, [this] { setZoomPercent(100); });
    connect(zIn, &QAction::triggered, this, [this] { setZoomPercent(zoomPercent_ + 15); });
    connect(zOut, &QAction::triggered, this, [this] { setZoomPercent(zoomPercent_ - 15); });
    zG->addLarge(z100);
    auto *zCol = zG->addBlock();
    zG->addSmall(zCol, zIn, true);
    zG->addSmall(zCol, zOut, true);

    auto *thG = view->addGroup(tr("Giao diện"));
    darkAct_ = addTool(tr("Chế độ\ntối"), "wordDark");
    darkAct_->setCheckable(true);
    connect(darkAct_, &QAction::toggled, this, [this](bool on) { setDarkMode(on); });
    thG->addLarge(darkAct_);
}

void SlideWindow::buildFileMenu() {
    QMenu *menu = nullptr;
    if (!menuBar()->actions().isEmpty()) menu = menuBar()->actions().first()->menu();
    if (!menu) menu = menuBar()->addMenu(tr("Tệp"));
    else menu->clear();
    fileMenu_ = menu;

    auto addItem = [menu, this](const QString &text, const QString &iconId, const QKeySequence &sc, const std::function<void()> &fn) {
        auto *a = menu->addAction(iconId.isEmpty() ? QIcon() : pptIcon(iconId), text);
        if (!sc.isEmpty()) { a->setShortcut(sc); a->setShortcutContext(Qt::WindowShortcut); addAction(a); }
        connect(a, &QAction::triggered, this, fn);
        return a;
    };
    addItem(tr("Bản trình chiếu mới"), "wordNew", QKeySequence::New, [this] { newPresentation(); });
    addItem(tr("Mở…"), "wordOpen", QKeySequence::Open, [this] {
        const QString p = QFileDialog::getOpenFileName(this, tr("Mở bản trình chiếu"), {}, tr("Simhi Slides (*.simhislides)"));
        if (!p.isEmpty()) openPath(p);
    });
    addItem(tr("Lưu"), "wordSave", QKeySequence::Save, [this] { save(); });
    addItem(tr("Lưu thành…"), "wordSave", QKeySequence::SaveAs, [this] {
        const QString p = QFileDialog::getSaveFileName(this, tr("Lưu bản trình chiếu"), {}, tr("Simhi Slides (*.simhislides);;PowerPoint (*.pptx)"));
        if (p.isEmpty()) return;
        QString err;
        if (!saveDocument(p, err)) QMessageBox::warning(this, tr("Lỗi lưu"), err);
    });

    auto *expMenu = menu->addMenu(pptIcon("ppPptx"), tr("Xuất"));
    connect(expMenu->addAction(pptIcon("ppPptx"), tr("PowerPoint (.pptx)…")), &QAction::triggered, this, [this] { exportPptxDialog(); });
    connect(expMenu->addAction(pptIcon("ppLayout"), tr("OpenDocument (.odp)…")), &QAction::triggered, this, [this] { exportOdpDialog(); });
    connect(expMenu->addAction(pptIcon("ppPdf"), tr("PDF (.pdf)…")), &QAction::triggered, this, [this] { exportPdf(); });
    connect(expMenu->addAction(pptIcon("ppPicture"), tr("Ảnh PNG (.png)…")), &QAction::triggered, this, [this] { exportImagesDialog(QStringLiteral("png")); });
    connect(expMenu->addAction(pptIcon("ppPicture"), tr("Ảnh JPG (.jpg)…")), &QAction::triggered, this, [this] { exportImagesDialog(QStringLiteral("jpg")); });

    menu->addSeparator();
    addItem(tr("Đóng"), "wordClose", QKeySequence::Close, [this] { close(); });
}

void SlideWindow::buildTellMe() {
    auto *box = new QLineEdit(titleBar_);
    box->setObjectName("tellMe");
    box->setPlaceholderText(tr("Cho tôi biết bạn muốn làm gì…"));
    box->setClearButtonEnabled(true);

    auto *sc = new QAction(this);
    sc->setShortcut(QKeySequence(Qt::ALT | Qt::Key_Q));
    addAction(sc);
    connect(sc, &QAction::triggered, box, [box] { box->setFocus(); box->selectAll(); });

    QStringList names;
    QHash<QString, QAction *> map;
    for (QAction *a : findChildren<QAction *>()) {
        const QString label = a->text().remove(QLatin1Char('&')).trimmed();
        if (label.isEmpty() || label.length() < 2 || map.contains(label)) continue;
        names << label;
        map.insert(label, a);
    }
    names.sort(Qt::CaseInsensitive);
    auto *completer = new QCompleter(new QStringListModel(names, box), box);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    completer->setFilterMode(Qt::MatchContains);
    completer->setMaxVisibleItems(10);
    box->setCompleter(completer);
    connect(completer, QOverload<const QString &>::of(&QCompleter::activated), this, [box, map](const QString &text) {
        if (auto *a = map.value(text.trimmed())) { a->trigger(); box->clear(); box->clearFocus(); }
    });

    auto *titleRow = static_cast<QHBoxLayout *>(titleBar_->layout());
    const int at = titleRow->count() - 3;
    titleRow->insertWidget(at, box);
    titleRow->insertSpacing(at + 1, 6);
}

void SlideWindow::buildStatusBar() {
    auto *bar = statusBar();
    bar->setSizeGripEnabled(false);

    slideLabel_ = new QLabel(this);
    themeLabel_ = new QLabel(this);
    bar->addWidget(slideLabel_);
    bar->addPermanentWidget(themeLabel_);

    auto *playBtn = new QToolButton(this);
    playBtn->setObjectName("statusViewButton");
    playBtn->setText(QStringLiteral("▶"));
    playBtn->setToolTip(tr("Bắt đầu trình chiếu (F5)"));
    playBtn->setAutoRaise(true);
    connect(playBtn, &QToolButton::clicked, this, [this] { startSlideShow(currentSlide_); });
    bar->addPermanentWidget(playBtn);

    auto *zoomOutBtn = new QToolButton(this);
    zoomOutBtn->setObjectName("statusViewButton");
    zoomOutBtn->setText(QStringLiteral("\u2212"));
    zoomOutBtn->setAutoRaise(true);
    zoomSlider_ = new QSlider(Qt::Horizontal, this);
    zoomSlider_->setObjectName("pptZoomSlider");
    zoomSlider_->setRange(50, 200);
    zoomSlider_->setValue(100);
    zoomSlider_->setFixedWidth(110);
    auto *zoomInBtn = new QToolButton(this);
    zoomInBtn->setObjectName("statusViewButton");
    zoomInBtn->setText(QStringLiteral("+"));
    zoomInBtn->setAutoRaise(true);
    zoomLabel_ = new QLabel(QStringLiteral("100%"), this);
    zoomLabel_->setMinimumWidth(44);
    zoomLabel_->setAlignment(Qt::AlignCenter);

    connect(zoomOutBtn, &QToolButton::clicked, this, [this] { setZoomPercent(zoomPercent_ - 10); });
    connect(zoomInBtn, &QToolButton::clicked, this, [this] { setZoomPercent(zoomPercent_ + 10); });
    connect(zoomSlider_, &QSlider::valueChanged, this, [this](int v) { setZoomPercent(v); });
    bar->addPermanentWidget(zoomOutBtn);
    bar->addPermanentWidget(zoomSlider_);
    bar->addPermanentWidget(zoomInBtn);
    bar->addPermanentWidget(zoomLabel_);
}

void SlideWindow::applyPptTheme() {
    const bool d = darkMode_;
    QHash<QString, QString> t{
        {"title", d ? "#23272e" : "#c43e1c"},
        {"tabHover", d ? "#3a3f47" : "#d9532f"},
        {"fileTab", d ? "#14161a" : "#a13215"},
        {"fileTabHover", d ? "#2d3138" : "#b23718"},
        {"pane", d ? "#2b2f36" : "#f3f3f3"},
        {"line", d ? "#3d424b" : "#d6d6d6"},
        {"text", d ? "#e6e6e6" : "#262626"},
        {"muted", d ? "#a3a8b0" : "#5b5b5b"},
        {"hover", d ? "#3a3f47" : "#e1e1e1"},
        {"hoverLine", d ? "#505662" : "#c6c6c6"},
        {"pressed", d ? "#4a505a" : "#cfcfcf"},
        {"checked", d ? "#4f261c" : "#fae2db"},
        {"checkedLine", d ? "#f47c5a" : "#c43e1c"},
        {"accent", d ? "#f47c5a" : "#c43e1c"},
        {"field", d ? "#1f2328" : "#ffffff"},
        {"fieldLine", d ? "#4a505a" : "#c6c6c6"},
        {"disabled", d ? "#6f747c" : "#9a9a9a"},
        {"selection", d ? "#4f261c" : "#fae2db"},
        {"menuBg", d ? "#2b2f36" : "#ffffff"},
        {"menuLine", d ? "#4a505a" : "#c6c6c6"},
        {"menuSel", d ? "#4f261c" : "#fae2db"},
        {"menuSelText", d ? "#ffffff" : "#1a1a1a"},
        {"desk", d ? "#14171c" : "#e6e6e6"},
        {"status", d ? "#23272e" : "#c43e1c"}
    };

    QString css = QStringLiteral(R"(
QMainWindow { background: @title@; }
QWidget#pptContainer { background: @pane@; }
QWidget#pptTitleBar { background: @title@; }
QFrame#pptQat { background: @field@; border-radius: 3px; }
QToolButton#qatButton { border: 1px solid transparent; border-radius: 2px; padding: 2px 4px; background: transparent; }
QToolButton#qatButton:hover { background: @selection@; }
QLineEdit#tellMe { background: @field@; color: @text@; border: 1px solid @field@; border-radius: 2px; padding: 3px 8px; min-width: 240px; max-width: 240px; }
QTabWidget#pptRibbon { background: @title@; }
QTabWidget#pptRibbon::pane { border: none; border-bottom: 1px solid @line@; background: @pane@; }
QTabWidget#pptRibbon QTabBar { background: @title@; }
QTabWidget#pptRibbon QTabBar::tab { background: transparent; color: #ffffff; padding: 6px 14px; margin: 0; border: none; font-size: 13px; }
QTabWidget#pptRibbon QTabBar::tab:hover { background: @tabHover@; }
QTabWidget#pptRibbon QTabBar::tab:selected { background: @pane@; color: @accent@; }
QTabWidget#pptRibbon QTabBar::tab:first { background: @fileTab@; padding: 6px 22px; font-weight: bold; color: #ffffff; }
QTabWidget#pptRibbon QTabBar::tab:first:hover { background: @fileTabHover@; }
QScrollArea#ribbonPage, QWidget#ribbonPageContent, #ribbonPage QWidget#qt_scrollarea_viewport { background: @pane@; }
QFrame#ribbonGroup { background: transparent; border: none; border-right: 1px solid @line@; }
QLabel#ribbonGroupTitle { color: @muted@; font-size: 11px; background: transparent; padding: 0 0 3px 0; min-height: 16px; }
QToolButton#ribbonLarge, QToolButton#ribbonSmall { color: @text@; background: transparent; border: 1px solid transparent; border-radius: 2px; padding: 2px 4px; font-size: 12px; }
QToolButton#ribbonLarge { padding: 3px 4px 0 4px; }
QToolButton#ribbonLarge:hover, QToolButton#ribbonSmall:hover { background: @hover@; border-color: @hoverLine@; }
QToolButton#ribbonLarge:pressed, QToolButton#ribbonSmall:pressed { background: @pressed@; }
QToolButton#ribbonLarge:checked, QToolButton#ribbonSmall:checked { background: @checked@; border-color: @checkedLine@; }
QToolButton#ribbonLarge:disabled, QToolButton#ribbonSmall:disabled { color: @disabled@; }
QToolButton::menu-indicator { image: none; width: 0; }
QToolButton::menu-button { background: transparent; border: none; width: 11px; }
QToolButton::menu-arrow { width: 7px; height: 7px; }
QComboBox, QFontComboBox { background: @field@; color: @text@; border: 1px solid @fieldLine@; padding: 1px 4px; border-radius: 0; font-size: 12px; }
QComboBox:hover, QFontComboBox:hover { border-color: @accent@; }
QComboBox QAbstractItemView { background: @field@; color: @text@; selection-background-color: @selection@; selection-color: @text@; border: 1px solid @fieldLine@; }
QMenu { background: @menuBg@; color: @text@; border: 1px solid @menuLine@; padding: 2px; }
QMenu::item { padding: 5px 28px 5px 26px; }
QMenu::item:selected { background: @menuSel@; color: @menuSelText@; }
QMenu::item:disabled { color: @disabled@; }
QMenu::separator { height: 1px; background: @line@; margin: 3px 6px; }
QToolTip { background: @menuBg@; color: @text@; border: 1px solid @menuLine@; padding: 3px 6px; }
QListWidget#pptThumbs { background: @pane@; border: none; border-right: 1px solid @line@; padding: 6px; outline: none; }
QListWidget#pptThumbs::item { border: 2px solid transparent; border-radius: 4px; padding: 2px; }
QListWidget#pptThumbs::item:selected { border: 2px solid @accent@; background: @selection@; }
QWidget#pptNotesPanel { background: @pane@; border-top: 1px solid @line@; }
QLabel#pptNotesLabel { color: @muted@; font-size: 11px; background: transparent; }
QTextEdit#pptNotesEdit { background: @field@; color: @text@; border: 1px solid @fieldLine@; font-size: 12px; }
QSplitter::handle { background: @line@; }
)");
    for (auto it = t.cbegin(); it != t.cend(); ++it)
        css.replace(QLatin1Char('@') + it.key() + QLatin1Char('@'), it.value());
    setStyleSheet(css);

    statusBar()->setStyleSheet(QStringLiteral(
        "QStatusBar { background: %1; color: #ffffff; } QStatusBar::item { border: none; }"
        "QStatusBar QLabel { color: #ffffff; padding: 0 8px; background: transparent; font-size: 12px; }"
        "QToolButton#statusViewButton { color: #ffffff; border: none; padding: 0 6px; font-size: 15px; background: transparent; }"
        "QSlider#pptZoomSlider { background: transparent; border: none; min-height: 18px; }"
        "QSlider::groove:horizontal { height: 2px; background: rgba(255,255,255,150); }"
        "QSlider::sub-page:horizontal { height: 2px; background: #ffffff; }"
        "QSlider::handle:horizontal { width: 6px; height: 14px; background: #ffffff; margin: -6px 0; border-radius: 1px; }")
                                   .arg(t.value("status")));
    setPptIconDarkTheme(d);
    if (canvas_) canvas_->setDarkDesk(d);
}

void SlideWindow::setDarkMode(bool on) {
    darkMode_ = on;
    if (darkAct_ && darkAct_->isChecked() != on) {
        QSignalBlocker b(darkAct_);
        darkAct_->setChecked(on);
    }
    applyPptTheme();
}

Slide *SlideWindow::currentSlide() {
    if (currentSlide_ < 0 || currentSlide_ >= pres_.slides.size()) return nullptr;
    return &pres_.slides[currentSlide_];
}

SlideElement *SlideWindow::selectedElement() {
    Slide *s = currentSlide();
    if (!s || !canvas_) return nullptr;
    const int idx = canvas_->selectedIndex();
    return (idx >= 0 && idx < s->elements.size()) ? &s->elements[idx] : nullptr;
}

void SlideWindow::refreshThumbnails() {
    if (!thumbs_) return;
    syncingUi_ = true;
    thumbs_->clear();
    const SlideTheme theme = findTheme(pres_.themeId);
    for (int i = 0; i < pres_.slides.size(); ++i) {
        auto *item = new QListWidgetItem(
            QIcon(renderThumbnail(pres_.slides[i], theme, QSize(168, 96), i + 1)),
            QString(), thumbs_);
        item->setSizeHint(QSize(176, 104));
        item->setToolTip(pres_.slides[i].summaryTitle());
    }
    thumbs_->setCurrentRow(std::clamp(currentSlide_, 0, std::max(0, thumbs_->count() - 1)));
    syncingUi_ = false;
}

void SlideWindow::updateThumbnailAt(int index) {
    if (!thumbs_ || index < 0 || index >= pres_.slides.size() || index >= thumbs_->count()) return;
    const SlideTheme theme = findTheme(pres_.themeId);
    thumbs_->item(index)->setIcon(QIcon(renderThumbnail(pres_.slides[index], theme, QSize(168, 96), index + 1)));
}

void SlideWindow::selectSlide(int index) {
    if (index < 0 || index >= pres_.slides.size()) return;
    currentSlide_ = index;
    syncingUi_ = true;
    if (thumbs_) thumbs_->setCurrentRow(index);
    if (notesEdit_) notesEdit_->setPlainText(pres_.slides[index].notes);
    syncingUi_ = false;
    if (canvas_) canvas_->setSlide(&pres_.slides[index], findTheme(pres_.themeId), pres_.widescreen);
    syncFormatControls();
    updateStatusBar();
}

void SlideWindow::syncFormatControls() {
    if (syncingUi_) return;
    syncingUi_ = true;
    const SlideElement *el = selectedElement();
    if (el) {
        if (fontBox_) fontBox_->setCurrentFont(QFont(el->fontFamily));
        if (fontSize_) fontSize_->setCurrentText(QString::number(el->fontSize));
        if (boldAct_) boldAct_->setChecked(el->bold);
        if (italicAct_) italicAct_->setChecked(el->italic);
        if (underAct_) underAct_->setChecked(el->underline);
    }
    syncingUi_ = false;
}

void SlideWindow::updateStatusBar() {
    if (slideLabel_) slideLabel_->setText(tr("Trang %1 / %2").arg(currentSlide_ + 1).arg(pres_.slides.size()));
    if (themeLabel_) themeLabel_->setText(findTheme(pres_.themeId).name);
}

void SlideWindow::setZoomPercent(int percent) {
    zoomPercent_ = std::clamp(percent, 50, 200);
    if (zoomSlider_ && zoomSlider_->value() != zoomPercent_) {
        QSignalBlocker b(zoomSlider_);
        zoomSlider_->setValue(zoomPercent_);
    }
    if (zoomLabel_) zoomLabel_->setText(QString::number(zoomPercent_) + QLatin1Char('%'));
    if (canvas_) canvas_->setZoomPercent(zoomPercent_);
}

void SlideWindow::addSlideWithLayout(SlideLayout layout) {
    const int pos = std::min(currentSlide_ + 1, int(pres_.slides.size()));
    pres_.slides.insert(pos, makeSlideWithLayout(layout, findTheme(pres_.themeId)));
    currentSlide_ = pos;
    refreshThumbnails();
    selectSlide(pos);
    markChanged();
}

void SlideWindow::duplicateCurrentSlide() {
    if (Slide *s = currentSlide()) {
        pres_.slides.insert(currentSlide_ + 1, *s);
        currentSlide_ += 1;
        refreshThumbnails();
        selectSlide(currentSlide_);
        markChanged();
    }
}

void SlideWindow::deleteCurrentSlide() {
    if (pres_.slides.size() <= 1) return;
    pres_.slides.removeAt(currentSlide_);
    currentSlide_ = std::clamp(currentSlide_, 0, int(pres_.slides.size()) - 1);
    refreshThumbnails();
    selectSlide(currentSlide_);
    markChanged();
}

void SlideWindow::moveSlide(int from, int to) {
    if (from < 0 || to < 0 || from >= pres_.slides.size() || to >= pres_.slides.size() || from == to) return;
    pres_.slides.move(from, to);
    currentSlide_ = to;
    refreshThumbnails();
    selectSlide(to);
    markChanged();
}

void SlideWindow::applyLayoutToCurrent(SlideLayout layout) {
    Slide *s = currentSlide();
    if (!s) return;
    const QString oldNotes = s->notes;
    *s = makeSlideWithLayout(layout, findTheme(pres_.themeId));
    s->notes = oldNotes;
    canvas_->setSlide(s, findTheme(pres_.themeId), pres_.widescreen);
    updateThumbnailAt(currentSlide_);
    markChanged();
}

void SlideWindow::insertElement(ElementKind kind) {
    Slide *s = currentSlide();
    if (!s) return;
    const SlideTheme theme = findTheme(pres_.themeId);
    SlideElement el;
    el.kind = kind;
    el.rect = QRectF(0.32, 0.34, 0.34, 0.24);
    if (kind == ElementKind::TextBox) {
        el.text = tr("Nhập văn bản…");
        el.textColor = theme.bodyColor;
    } else {
        el.fillColor = QColor(theme.accent.red(), theme.accent.green(), theme.accent.blue(), 190);
        el.strokeColor = theme.accent;
    }
    s->elements.append(el);
    canvas_->setSelectedIndex(int(s->elements.size()) - 1);
    canvas_->update();
    updateThumbnailAt(currentSlide_);
    markChanged();
}

void SlideWindow::insertPicture() {
    Slide *s = currentSlide();
    if (!s) return;
    const QString path = QFileDialog::getOpenFileName(this, tr("Chèn ảnh"), {}, tr("Ảnh (*.png *.jpg *.jpeg *.bmp *.webp)"));
    if (path.isEmpty()) return;
    QImage img(path);
    if (img.isNull()) { QMessageBox::warning(this, tr("Lỗi"), tr("Không thể đọc tệp ảnh.")); return; }
    SlideElement el;
    el.kind = ElementKind::Image;
    el.image = img;
    el.rect = QRectF(0.25, 0.22, 0.45, 0.45);
    s->elements.append(el);
    canvas_->setSelectedIndex(int(s->elements.size()) - 1);
    canvas_->update();
    updateThumbnailAt(currentSlide_);
    markChanged();
}

void SlideWindow::deleteSelectedElement() {
    Slide *s = currentSlide();
    if (!s || !canvas_) return;
    const int idx = canvas_->selectedIndex();
    if (idx >= 0 && idx < s->elements.size()) {
        s->elements.removeAt(idx);
        canvas_->setSelectedIndex(-1);
        canvas_->update();
        updateThumbnailAt(currentSlide_);
        markChanged();
    }
}

void SlideWindow::duplicateSelectedElement() {
    Slide *s = currentSlide();
    if (!s || !canvas_) return;
    const int idx = canvas_->selectedIndex();
    if (idx >= 0 && idx < s->elements.size()) {
        SlideElement copy = s->elements[idx];
        copy.rect.translate(0.03, 0.03);
        s->elements.append(copy);
        canvas_->setSelectedIndex(int(s->elements.size()) - 1);
        canvas_->update();
        updateThumbnailAt(currentSlide_);
        markChanged();
    }
}

void SlideWindow::reorderElement(bool bringForward) {
    Slide *s = currentSlide();
    if (!s || !canvas_) return;
    const int idx = canvas_->selectedIndex();
    if (idx < 0 || idx >= s->elements.size()) return;
    const int target = bringForward ? std::min(int(s->elements.size()) - 1, idx + 1) : std::max(0, idx - 1);
    if (target == idx) return;
    s->elements.move(idx, target);
    canvas_->setSelectedIndex(target);
    canvas_->update();
    updateThumbnailAt(currentSlide_);
    markChanged();
}

void SlideWindow::startSlideShow(int startIndex) {
    canvas_->commitInlineEdit();
    SlideShowDialog dlg(pres_, startIndex, this);
    dlg.exec();
}

void SlideWindow::exportPdf() {
    const QString path = QFileDialog::getSaveFileName(this, tr("Xuất PDF"), QStringLiteral("presentation.pdf"), tr("PDF (*.pdf)"));
    if (path.isEmpty()) return;
    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(path);
    printer.setPageOrientation(QPageLayout::Landscape);
    QPainter p(&printer);
    const SlideTheme theme = findTheme(pres_.themeId);
    for (int i = 0; i < pres_.slides.size(); ++i) {
        if (i > 0) printer.newPage();
        renderSlide(p, p.viewport(), pres_.slides[i], theme, -1, false);
    }
    p.end();
    statusBar()->showMessage(tr("Đã xuất PDF: %1").arg(QFileInfo(path).fileName()), 4000);
}

void SlideWindow::exportPptxDialog() {
    QString path = QFileDialog::getSaveFileName(this, tr("Xuất PowerPoint (.pptx)"), QStringLiteral("presentation.pptx"), tr("PowerPoint (*.pptx)"));
    if (path.isEmpty()) return;
    if (QFileInfo(path).suffix().isEmpty()) path += QStringLiteral(".pptx");
    QByteArray out; QString err;
    if (!exportPptx(pres_, out, err) || !Simhi::writeFile(path, out, err))
        QMessageBox::warning(this, tr("Lỗi xuất PPTX"), err);
    else
        statusBar()->showMessage(tr("Đã xuất PPTX: %1").arg(QFileInfo(path).fileName()), 4000);
}

void SlideWindow::newPresentation() {
    if (!confirmDiscard()) return;
    pres_ = Presentation{};
    pres_.slides.append(makeSlideWithLayout(SlideLayout::TitleSlide, findTheme(pres_.themeId)));
    currentSlide_ = 0;
    refreshThumbnails();
    selectSlide(0);
    resetToUntitled();
}

void SlideWindow::showSlideListContextMenu(const QPoint &pos) {
    QMenu menu(this);
    connect(menu.addAction(pptIcon("ppNewSlide"), tr("Trang mới")), &QAction::triggered, this, [this] { addSlideWithLayout(SlideLayout::TitleAndContent); });
    connect(menu.addAction(pptIcon("ppDupSlide"), tr("Nhân bản trang")), &QAction::triggered, this, [this] { duplicateCurrentSlide(); });
    auto *layoutSub = menu.addMenu(pptIcon("ppLayout"), tr("Đổi bố cục"));
    connect(layoutSub->addAction(tr("Trang tiêu đề")), &QAction::triggered, this, [this] { applyLayoutToCurrent(SlideLayout::TitleSlide); });
    connect(layoutSub->addAction(tr("Tiêu đề & Nội dung")), &QAction::triggered, this, [this] { applyLayoutToCurrent(SlideLayout::TitleAndContent); });
    connect(layoutSub->addAction(tr("Hai cột")), &QAction::triggered, this, [this] { applyLayoutToCurrent(SlideLayout::TwoColumn); });
    connect(layoutSub->addAction(tr("Tiêu đề phần")), &QAction::triggered, this, [this] { applyLayoutToCurrent(SlideLayout::SectionHeader); });
    connect(layoutSub->addAction(tr("Trang trống")), &QAction::triggered, this, [this] { applyLayoutToCurrent(SlideLayout::Blank); });
    menu.addSeparator();
    connect(menu.addAction(pptIcon("ppNotes"), tr("Nhận xét trang…")), &QAction::triggered, this, [this] { showCommentsDialog(); });
    connect(menu.addAction(pptIcon("ppPlayCur"), tr("Trình chiếu từ trang này")), &QAction::triggered, this, [this] { startSlideShow(currentSlide_); });
    menu.addSeparator();
    connect(menu.addAction(tr("Di chuyển lên")), &QAction::triggered, this, [this] { moveSlide(currentSlide_, currentSlide_ - 1); });
    connect(menu.addAction(tr("Di chuyển xuống")), &QAction::triggered, this, [this] { moveSlide(currentSlide_, currentSlide_ + 1); });
    menu.addSeparator();
    auto *del = menu.addAction(pptIcon("ppDelSlide"), tr("Xóa trang"));
    del->setEnabled(pres_.slides.size() > 1);
    connect(del, &QAction::triggered, this, [this] { deleteCurrentSlide(); });
    menu.exec(thumbs_->mapToGlobal(pos));
}

void SlideWindow::showCanvasContextMenu(const QPoint &globalPos, int hitIndex) {
    QMenu menu(this);
    if (hitIndex >= 0) {
        connect(menu.addAction(pptIcon("ppDupSlide"), tr("Nhân bản đối tượng")), &QAction::triggered, this, [this] { duplicateSelectedElement(); });
        connect(menu.addAction(pptIcon("ppBringFront"), tr("Đưa lên trước")), &QAction::triggered, this, [this] { reorderElement(true); });
        connect(menu.addAction(pptIcon("ppSendBack"), tr("Đưa ra sau")), &QAction::triggered, this, [this] { reorderElement(false); });
        auto *animSub = menu.addMenu(pptIcon("ppTransition"), tr("Hoạt ảnh đối tượng"));
        connect(animSub->addAction(tr("Không")), &QAction::triggered, this, [this] { if (auto *el = selectedElement()) { el->animation = AnimationType::None; markChanged(); } });
        connect(animSub->addAction(tr("Mờ vào (Fade In)")), &QAction::triggered, this, [this] { if (auto *el = selectedElement()) { el->animation = AnimationType::FadeIn; markChanged(); } });
        connect(animSub->addAction(tr("Bay vào (Fly In)")), &QAction::triggered, this, [this] { if (auto *el = selectedElement()) { el->animation = AnimationType::FlyIn; markChanged(); } });
        connect(animSub->addAction(tr("Thu phóng (Zoom)")), &QAction::triggered, this, [this] { if (auto *el = selectedElement()) { el->animation = AnimationType::Zoom; markChanged(); } });
        connect(menu.addAction(pptIcon("ppTextBox"), tr("Văn bản thay thế (Alt Text)…")), &QAction::triggered, this, [this] { showAltTextDialog(); });
        menu.addSeparator();
        connect(menu.addAction(pptIcon("ppDelSlide"), tr("Xóa đối tượng")), &QAction::triggered, this, [this] { deleteSelectedElement(); });
    } else {
        connect(menu.addAction(pptIcon("ppTextBox"), tr("Thêm hộp văn bản")), &QAction::triggered, this, [this] { insertElement(ElementKind::TextBox); });
        auto *shapeSub = menu.addMenu(pptIcon("ppRect"), tr("Thêm hình dạng"));
        connect(shapeSub->addAction(pptIcon("ppRect"), tr("Hình chữ nhật")), &QAction::triggered, this, [this] { insertElement(ElementKind::Rect); });
        connect(shapeSub->addAction(pptIcon("ppRounded"), tr("Chữ nhật bo góc")), &QAction::triggered, this, [this] { insertElement(ElementKind::RoundedRect); });
        connect(shapeSub->addAction(pptIcon("ppEllipse"), tr("Hình elip")), &QAction::triggered, this, [this] { insertElement(ElementKind::Ellipse); });
        connect(shapeSub->addAction(pptIcon("ppTriangle"), tr("Hình tam giác")), &QAction::triggered, this, [this] { insertElement(ElementKind::Triangle); });
        connect(shapeSub->addAction(pptIcon("ppTransition"), tr("Mũi tên")), &QAction::triggered, this, [this] { insertElement(ElementKind::Arrow); });
        connect(shapeSub->addAction(pptIcon("ppLine"), tr("Đường thẳng")), &QAction::triggered, this, [this] { insertElement(ElementKind::Line); });
        connect(menu.addAction(pptIcon("ppGrid"), tr("Thêm bảng 3×3")), &QAction::triggered, this, [this] { insertTable(3, 3); });
        auto *chartSub = menu.addMenu(pptIcon("ppTheme"), tr("Thêm biểu đồ"));
        connect(chartSub->addAction(tr("Biểu đồ Cột (Bar)")), &QAction::triggered, this, [this] { insertChart(ChartKind::Bar); });
        connect(chartSub->addAction(tr("Biểu đồ Đường (Line)")), &QAction::triggered, this, [this] { insertChart(ChartKind::Line); });
        connect(chartSub->addAction(tr("Biểu đồ Tròn (Pie)")), &QAction::triggered, this, [this] { insertChart(ChartKind::Pie); });
        connect(chartSub->addAction(tr("Biểu đồ Vùng (Area)")), &QAction::triggered, this, [this] { insertChart(ChartKind::Area); });
        connect(menu.addAction(pptIcon("ppPicture"), tr("Chèn ảnh…")), &QAction::triggered, this, [this] { insertPicture(); });
        menu.addSeparator();
        connect(menu.addAction(pptIcon("ppNotes"), tr("Nhận xét trang…")), &QAction::triggered, this, [this] { showCommentsDialog(); });
        connect(menu.addAction(pptIcon("ppBgColor"), tr("Đổi màu nền trang…")), &QAction::triggered, this, [this] {
            Slide *s = currentSlide();
            if (!s) return;
            const QColor c = QColorDialog::getColor(s->customBg.isValid() ? s->customBg : findTheme(pres_.themeId).background, this);
            if (c.isValid()) { s->customBg = c; canvas_->update(); updateThumbnailAt(currentSlide_); markChanged(); }
        });
        connect(menu.addAction(pptIcon("ppPlayCur"), tr("Trình chiếu từ trang này")), &QAction::triggered, this, [this] { startSlideShow(currentSlide_); });
    }
    menu.exec(globalPos);
}

Qt::Edges SlideWindow::edgesAt(const QPoint &p) const {
    if (isMaximized() || isFullScreen()) return {};
    Qt::Edges e;
    const int corner = 14;
    if (p.x() < kEdge || (p.x() < corner && p.y() < kEdge) || (p.x() < corner && p.y() >= height() - kEdge)) e |= Qt::LeftEdge;
    if (p.x() >= width() - kEdge || (p.x() >= width() - corner && p.y() < kEdge) || (p.x() >= width() - corner && p.y() >= height() - kEdge)) e |= Qt::RightEdge;
    if (p.y() < kEdge || (p.y() < corner && p.x() < kEdge) || (p.y() < corner && p.x() >= width() - kEdge)) e |= Qt::TopEdge;
    if (p.y() >= height() - kEdge || (p.y() >= height() - corner && p.x() < kEdge) || (p.y() >= height() - corner && p.x() >= width() - kEdge)) e |= Qt::BottomEdge;
    return e;
}

void SlideWindow::mouseMoveEvent(QMouseEvent *event) {
    const Qt::Edges e = edgesAt(event->position().toPoint());
    if ((e & Qt::LeftEdge && e & Qt::TopEdge) || (e & Qt::RightEdge && e & Qt::BottomEdge)) setCursor(Qt::SizeFDiagCursor);
    else if ((e & Qt::RightEdge && e & Qt::TopEdge) || (e & Qt::LeftEdge && e & Qt::BottomEdge)) setCursor(Qt::SizeBDiagCursor);
    else if (e & (Qt::LeftEdge | Qt::RightEdge)) setCursor(Qt::SizeHorCursor);
    else if (e & (Qt::TopEdge | Qt::BottomEdge)) setCursor(Qt::SizeVerCursor);
    else unsetCursor();
    EditorWindow::mouseMoveEvent(event);
}

void SlideWindow::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        if (const Qt::Edges e = edgesAt(event->position().toPoint()); e && windowHandle()) {
            windowHandle()->startSystemResize(e);
            event->accept();
            return;
        }
    }
    EditorWindow::mousePressEvent(event);
}

void SlideWindow::leaveEvent(QEvent *event) { unsetCursor(); EditorWindow::leaveEvent(event); }

void SlideWindow::changeEvent(QEvent *event) {
    EditorWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange) {
        const int m = (isMaximized() || isFullScreen()) ? 0 : kEdge;
        setContentsMargins(m, m, m, m);
        if (titleBar_) static_cast<WordTitleBar *>(titleBar_)->refreshMaximizeState();
    }
}

bool SlideWindow::eventFilter(QObject *watched, QEvent *event) {
    if (watched == this && event->type() == QEvent::WindowTitleChange && titleLabel_)
        titleLabel_->setText(windowTitle());
    return EditorWindow::eventFilter(watched, event);
}

bool SlideWindow::supportsPath(const QString &path) const {
    return QFileInfo(path).suffix().compare(QStringLiteral("simhislides"), Qt::CaseInsensitive) == 0;
}

bool SlideWindow::loadDocument(const QString &path, QString &error) {
    QByteArray data;
    if (!Simhi::readFile(path, data, error)) return false;
    if (!decodePresentation(data, pres_, error)) return false;
    currentSlide_ = 0;
    refreshThumbnails();
    selectSlide(0);
    return true;
}

bool SlideWindow::saveDocument(const QString &path, QString &error) {
    canvas_->commitInlineEdit();
    QByteArray out;
    const QString ext = QFileInfo(path).suffix().toLower();
    if (ext == QStringLiteral("pptx")) {
        if (!exportPptx(pres_, out, error)) return false;
    } else if (ext == QStringLiteral("odp")) {
        if (!exportOdp(pres_, out, error)) return false;
    } else {
        if (!encodePresentation(pres_, out, error)) return false;
    }
    return Simhi::writeFile(path, out, error);
}

void SlideWindow::buildAnimationsTools(Page *anim) {
    auto *g = anim->addGroup(tr("Hiệu ứng đối tượng"));
    for (const auto &pr : QList<QPair<QString, AnimationType>>{
             {tr("Không"), AnimationType::None},
             {tr("Mờ vào\n(Fade In)"), AnimationType::FadeIn},
             {tr("Bay vào\n(Fly In)"), AnimationType::FlyIn},
             {tr("Thu phóng\n(Zoom)"), AnimationType::Zoom}}) {
        auto *a = addTool(pr.first, "ppTransition");
        connect(a, &QAction::triggered, this, [this, at = pr.second] {
            if (auto *el = selectedElement()) {
                pushUndoSnapshot();
                el->animation = at;
                statusBar()->showMessage(tr("Đã gán hoạt ảnh cho đối tượng"), 2500);
                markChanged();
            } else {
                QMessageBox::information(this, tr("Hoạt ảnh"), tr("Hãy chọn một đối tượng trên slide trước."));
            }
        });
        g->addLarge(a);
    }
    auto *tG = anim->addGroup(tr("Thời gian"));
    auto *durAct = addTool(tr("Thời lượng\n& Độ trễ"), "ppNotes");
    connect(durAct, &QAction::triggered, this, [this] {
        auto *el = selectedElement();
        if (!el) return;
        bool ok = false;
        const int ms = QInputDialog::getInt(this, tr("Thời lượng hoạt ảnh"), tr("Thời lượng (ms):"), el->animDurationMs, 100, 5000, 100, &ok);
        if (ok) { el->animDurationMs = ms; markChanged(); }
    });
    tG->addLarge(durAct);
}

void SlideWindow::buildReviewTools(Page *review) {
    auto *cG = review->addGroup(tr("Nhận xét"));
    auto *cmtAct = addTool(tr("Ghi chú &\nNhận xét"), "ppNotes");
    connect(cmtAct, &QAction::triggered, this, [this] { showCommentsDialog(); });
    cG->addLarge(cmtAct);

    auto *aG = review->addGroup(tr("Trợ năng (Accessibility)"));
    auto *altAct = addTool(tr("Văn bản\nthay thế"), "ppTextBox");
    connect(altAct, &QAction::triggered, this, [this] { showAltTextDialog(); });
    aG->addLarge(altAct);
}

void SlideWindow::buildHelpTools(Page *help) {
    auto *hG = help->addGroup(tr("Hỗ trợ"));
    auto *scAct = addTool(tr("Bảng\nphím tắt"), "ppNotes");
    auto *abAct = addTool(tr("Về Simhi\nPowerPoint"), "ppPlay");
    connect(scAct, &QAction::triggered, this, [this] { showShortcutsDialog(); });
    connect(abAct, &QAction::triggered, this, [this] { showAboutDialog(); });
    hG->addLarge(scAct);
    hG->addLarge(abAct);
}

void SlideWindow::pushUndoSnapshot() {
    undoStack_.append(pres_);
    if (undoStack_.size() > 30) undoStack_.removeFirst();
    redoStack_.clear();
}

void SlideWindow::undo() {
    if (undoStack_.isEmpty()) return;
    redoStack_.append(pres_);
    pres_ = undoStack_.takeLast();
    currentSlide_ = std::clamp(currentSlide_, 0, std::max(0, int(pres_.slides.size()) - 1));
    refreshThumbnails();
    selectSlide(currentSlide_);
}

void SlideWindow::redo() {
    if (redoStack_.isEmpty()) return;
    undoStack_.append(pres_);
    pres_ = redoStack_.takeLast();
    currentSlide_ = std::clamp(currentSlide_, 0, std::max(0, int(pres_.slides.size()) - 1));
    refreshThumbnails();
    selectSlide(currentSlide_);
}

void SlideWindow::insertChart(ChartKind kind) {
    Slide *s = currentSlide();
    if (!s) return;
    pushUndoSnapshot();
    SlideElement el;
    el.kind = ElementKind::Chart;
    el.chartKind = kind;
    el.rect = QRectF(0.22, 0.24, 0.56, 0.52);
    s->elements.append(el);
    canvas_->setSelectedIndex(int(s->elements.size()) - 1);
    canvas_->update();
    updateThumbnailAt(currentSlide_);
    markChanged();
}

void SlideWindow::insertTable(int rows, int cols) {
    Slide *s = currentSlide();
    if (!s) return;
    pushUndoSnapshot();
    SlideElement el;
    el.kind = ElementKind::Table;
    el.tableRows = rows;
    el.tableCols = cols;
    el.rect = QRectF(0.20, 0.28, 0.60, 0.42);
    s->elements.append(el);
    canvas_->setSelectedIndex(int(s->elements.size()) - 1);
    canvas_->update();
    updateThumbnailAt(currentSlide_);
    markChanged();
}

void SlideWindow::exportImagesDialog(const QString &format) {
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Chọn thư mục xuất ảnh %1").arg(format.toUpper()));
    if (dir.isEmpty()) return;
    QString err;
    if (!exportSlidesAsImages(pres_, dir, format, err))
        QMessageBox::warning(this, tr("Lỗi xuất ảnh"), err);
    else
        statusBar()->showMessage(tr("Đã xuất %1 ảnh %2 tới %3").arg(pres_.slides.size()).arg(format.toUpper(), dir), 4000);
}

void SlideWindow::exportOdpDialog() {
    QString path = QFileDialog::getSaveFileName(this, tr("Xuất OpenDocument (.odp)"), QStringLiteral("presentation.odp"), tr("OpenDocument Presentation (*.odp)"));
    if (path.isEmpty()) return;
    if (QFileInfo(path).suffix().isEmpty()) path += QStringLiteral(".odp");
    QByteArray out; QString err;
    if (!exportOdp(pres_, out, err) || !Simhi::writeFile(path, out, err))
        QMessageBox::warning(this, tr("Lỗi xuất ODP"), err);
    else
        statusBar()->showMessage(tr("Đã xuất ODP: %1").arg(QFileInfo(path).fileName()), 4000);
}

void SlideWindow::showCommentsDialog() {
    Slide *s = currentSlide();
    if (!s) return;
    bool ok = false;
    const QString existing = s->comments.join(QLatin1Char('\n'));
    const QString updated = QInputDialog::getMultiLineText(this, tr("Nhận xét trang %1").arg(currentSlide_ + 1),
        tr("Mỗi dòng một nhận xét:"), existing, &ok);
    if (!ok) return;
    s->comments = updated.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    markChanged();
}

void SlideWindow::showAltTextDialog() {
    SlideElement *el = selectedElement();
    if (!el) { QMessageBox::information(this, tr("Trợ năng"), tr("Hãy chọn một đối tượng trên slide trước.")); return; }
    bool ok = false;
    const QString alt = QInputDialog::getText(this, tr("Văn bản thay thế (Alt Text)"),
        tr("Mô tả đối tượng cho trình đọc màn hình:"), QLineEdit::Normal, el->altText, &ok);
    if (ok) { el->altText = alt; markChanged(); }
}

void SlideWindow::showShortcutsDialog() {
    QMessageBox::information(this, tr("Phím tắt Simhi PowerPoint"),
        tr("Ctrl+N: Bản trình chiếu mới\n"
           "Ctrl+O: Mở tệp\n"
           "Ctrl+S: Lưu\n"
           "Ctrl+Shift+S: Lưu thành…\n"
           "Ctrl+M: Trang chiếu mới\n"
           "Ctrl+D: Nhân bản slide / đối tượng\n"
           "Ctrl+Z / Ctrl+Y: Hoàn tác / Làm lại\n"
           "F5: Trình chiếu từ đầu\n"
           "Shift+F5: Trình chiếu từ trang hiện tại\n"
           "L (khi trình chiếu): Bật/tắt bút laser\n"
           "N (khi trình chiếu): Hiện/ẩn ghi chú diễn giả\n"
           "Esc: Thoát trình chiếu"));
}

void SlideWindow::showAboutDialog() {
    QMessageBox::information(this, tr("Về Simhi PowerPoint"),
        tr("Simhi PowerPoint 0.1\nThuộc bộ ứng dụng Simhi Office offline-first (C++23 & Qt 6).\n"
           "Hỗ trợ: .simhislides (v1/v2), xuất .pptx, .odp, .pdf, .png, .jpg."));
}
