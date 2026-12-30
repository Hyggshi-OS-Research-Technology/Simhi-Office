#include "SimhiExcel/SheetWindow.h"
#include "Core/FileIO.h"
#include "SimhiExcel/ExcelFormula.h"
#include "SimhiExcel/ExcelFormats.h"
#include "SimhiExcel/ExcelIcons.h"
#include "SimhiExcel/ExcelModel.h"
#include "SimhiExcel/ExcelWorkbook.h"
#include "SimhiWord/WordRibbon.h"
#include "SimhiWord/WordTitleBar.h"
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCompleter>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QStatusBar>
#include <QStringListModel>
#include <QTabBar>
#include <QTabWidget>
#include <QTableView>
#include <QTimer>
#include <QToolButton>
#include <QUndoCommand>
#include <QUndoStack>
#include <QVBoxLayout>
#include <QWindow>
#include <algorithm>
#include <cmath>

using namespace Simhi::Excel;

namespace {

class EditCellCommand : public QUndoCommand {
public:
    EditCellCommand(QList<Sheet> *sheets, int sheetIdx, int r, int c, QString oldRaw, QString newRaw, std::function<void()> onDone)
        : sheets_(sheets), sheetIdx_(sheetIdx), r_(r), c_(c), oldRaw_(std::move(oldRaw)), newRaw_(std::move(newRaw)), onDone_(std::move(onDone)) {
        setText(QObject::tr("Sửa ô %1").arg(cellAddress(r, c)));
    }
    void undo() override { apply(oldRaw_); }
    void redo() override { apply(newRaw_); }
private:
    void apply(const QString &raw) {
        if (sheetIdx_ < 0 || sheetIdx_ >= sheets_->size()) return;
        Sheet &s = (*sheets_)[sheetIdx_];
        if (raw.isEmpty()) {
            if (Cell *cell = s.findCell(r_, c_)) {
                cell->raw.clear();
                cell->value = QVariant();
                cell->error.clear();
                s.pruneCell(r_, c_);
            }
        } else {
            Cell &cell = s.ensureCell(r_, c_);
            cell.raw = raw;
            cell.value = parseLiteralValue(raw);
            cell.error.clear();
        }
        recalculateWorkbook(*sheets_);
        if (onDone_) onDone_();
    }
    QList<Sheet> *sheets_;
    int sheetIdx_, r_, c_;
    QString oldRaw_, newRaw_;
    std::function<void()> onDone_;
};

} // namespace

SheetWindow::SheetWindow(RecentCallback recent)
    : EditorWindow(tr("Simhi Excel"),
                   tr("Excel Workbook (*.xlsx);;Bảng tính Simhi (*.simhiexcel);;CSV UTF-8 (*.csv);;TSV UTF-8 (*.tsv);;OpenDocument (*.ods);;Excel 97-2003 (*.xls)"),
                   QStringLiteral("xlsx"),
                   std::move(recent)),
      undoStack_(new QUndoStack(this)) {
    // Initialize with one empty sheet
    Sheet s;
    s.name = QStringLiteral("Sheet1");
    sheets_.append(s);

    resize(1280, 820);
    setWindowFlag(Qt::FramelessWindowHint, true);
    setMouseTracking(true);
    setContentsMargins(kEdge, kEdge, kEdge, kEdge);
    menuBar()->setFixedHeight(0);

    auto *container = new QWidget(this);
    container->setObjectName("excelContainer");
    auto *layout = new QVBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    undoAction_ = addTool(tr("Hoàn tác"), "wordUndo", QKeySequence::Undo);
    redoAction_ = addTool(tr("Làm lại"), "wordRedo", QKeySequence::Redo);
    undoAction_->setEnabled(false);
    redoAction_->setEnabled(false);
    connect(undoAction_, &QAction::triggered, undoStack_, &QUndoStack::undo);
    connect(redoAction_, &QAction::triggered, undoStack_, &QUndoStack::redo);
    connect(undoStack_, &QUndoStack::canUndoChanged, undoAction_, &QAction::setEnabled);
    connect(undoStack_, &QUndoStack::canRedoChanged, redoAction_, &QAction::setEnabled);

    buildTitleBar();
    layout->addWidget(titleBar_);

    buildRibbonTabs();
    layout->addWidget(ribbon_);

    buildFormulaBar(container);
    layout->addWidget(formulaBar_);

    // Main spreadsheet grid
    model_ = new ExcelTableModel(&sheets_, this);
    view_ = new QTableView(container);
    view_->setObjectName("excelGrid");
    view_->setModel(model_);
    view_->setItemDelegate(new ExcelItemDelegate(model_, view_));
    view_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    view_->setSelectionBehavior(QAbstractItemView::SelectItems);
    view_->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::AnyKeyPressed | QAbstractItemView::EditKeyPressed);
    view_->horizontalHeader()->setDefaultSectionSize(kDefaultColWidth);
    view_->verticalHeader()->setDefaultSectionSize(kDefaultRowHeight);
    view_->horizontalHeader()->setMinimumSectionSize(36);
    view_->verticalHeader()->setMinimumSectionSize(18);
    view_->verticalHeader()->setDefaultAlignment(Qt::AlignCenter);
    view_->setWordWrap(false);
    view_->setAlternatingRowColors(false);
    view_->setShowGrid(true);
    view_->setContextMenuPolicy(Qt::CustomContextMenu);
    view_->horizontalHeader()->setContextMenuPolicy(Qt::CustomContextMenu);
    view_->verticalHeader()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(view_, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) { showGridContextMenu(pos); });
    connect(view_->horizontalHeader(), &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        showHeaderContextMenu(Qt::Horizontal, view_->horizontalHeader()->logicalIndexAt(pos), pos);
    });
    connect(view_->verticalHeader(), &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        showHeaderContextMenu(Qt::Vertical, view_->verticalHeader()->logicalIndexAt(pos), pos);
    });
    view_->installEventFilter(this);
    layout->addWidget(view_, 1);

    buildSheetBar(container);
    setCentralWidget(container);

    buildStatusBar();
    buildFileMenu();
    buildTellMe();

    // Wire model & selection signals
    connect(model_, &ExcelTableModel::cellEdited, this, [this](int r, int c, const QString &oldRaw, const QString &newRaw) {
        undoStack_->push(new EditCellCommand(&sheets_, activeSheet_, r, c, oldRaw, newRaw, [this] {
            model_->refreshAll();
            applyMergesToView();
            syncFormulaBar();
            updateStatusStats();
            markChanged();
        }));
    });
    connect(view_->selectionModel(), &QItemSelectionModel::currentChanged, this, [this] {
        syncFormulaBar();
        syncFormatControls();
        if (painterFormat_.has_value()) applyFormatPainter();
    });
    connect(view_->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] {
        updateStatusStats();
        syncFormulaBar();
    });
    connect(view_->horizontalHeader(), &QHeaderView::sectionResized, this, [this](int col, int, int newSize) {
        if (syncingUi_) return;
        if (Sheet *s = currentSheet()) { s->colWidths[col] = newSize; markChanged(); }
    });
    connect(view_->verticalHeader(), &QHeaderView::sectionResized, this, [this](int row, int, int newSize) {
        if (syncingUi_) return;
        if (Sheet *s = currentSheet()) { s->rowHeights[row] = newSize; markChanged(); }
    });

    // Global Excel shortcuts
    auto *scSave = new QAction(this); scSave->setShortcut(QKeySequence::Save); addAction(scSave);
    connect(scSave, &QAction::triggered, this, [this] { save(); });
    auto *scRecalc = new QAction(this); scRecalc->setShortcut(QKeySequence(Qt::Key_F9)); addAction(scRecalc);
    connect(scRecalc, &QAction::triggered, this, [this] { recalculateAndRefresh(); });
    auto *scNextSheet = new QAction(this); scNextSheet->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_PageDown)); addAction(scNextSheet);
    connect(scNextSheet, &QAction::triggered, this, [this] { if (activeSheet_ + 1 < sheets_.size()) switchSheet(activeSheet_ + 1); });
    auto *scPrevSheet = new QAction(this); scPrevSheet->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_PageUp)); addAction(scPrevSheet);
    connect(scPrevSheet, &QAction::triggered, this, [this] { if (activeSheet_ > 0) switchSheet(activeSheet_ - 1); });

    installEventFilter(this);

    darkMode_ = QSettings().value(QStringLiteral("hub/darkMode"), false).toBool();
    if (auto *darkAct = findChild<QAction *>(QStringLiteral("wordDark"))) {
        QSignalBlocker b(darkAct);
        darkAct->setChecked(darkMode_);
    }
    applyExcelTheme();
    rebuildSheetTabs();
    view_->setCurrentIndex(model_->index(0, 0));
    syncFormulaBar();
    syncFormatControls();
    updateStatusStats();
    titleLabel_->setText(windowTitle());
}

QAction *SheetWindow::addTool(const QString &text, const QString &id, const QKeySequence &shortcut) {
    auto *action = new QAction(text, this);
    action->setObjectName(id);
    if (const QIcon icon = excelIcon(id); !icon.isNull()) action->setIcon(icon);
    if (!shortcut.isEmpty()) {
        action->setShortcut(shortcut);
        action->setShortcutContext(Qt::WindowShortcut);
        addAction(action);
    }
    return action;
}

void SheetWindow::buildTitleBar() {
    titleBar_ = new WordTitleBar(this);
    titleBar_->setObjectName("excelTitleBar");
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
        p.setPen(QColor("#217346"));
        p.drawText(QRectF(1, 1, 22, 22), Qt::AlignCenter, QStringLiteral("X"));
    }
    logo->setPixmap(pm);
    row->addWidget(logo);

    auto *qat = new QFrame(titleBar_);
    qat->setObjectName("excelQat");
    auto *qatRow = new QHBoxLayout(qat);
    qatRow->setContentsMargins(3, 0, 3, 0);
    qatRow->setSpacing(0);
    auto *saveAction = addTool(tr("Lưu"), "wordSave");
    saveAction->setToolTip(tr("Lưu (Ctrl+S)"));
    connect(saveAction, &QAction::triggered, this, [this] { save(); });
    for (QAction *a : {saveAction, undoAction_, redoAction_}) {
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
    titleLabel_->setObjectName("excelTitleText");
    titleLabel_->setAlignment(Qt::AlignCenter);
    titleLabel_->setAutoFillBackground(false);
    titleLabel_->setAttribute(Qt::WA_TranslucentBackground);
    titleLabel_->setStyleSheet(QStringLiteral("QLabel#excelTitleText { color: #ffffff; background: transparent; border: none; font-size: 12px; padding: 0 8px; }"));
    row->addWidget(titleLabel_);
    row->addStretch(1);

    static_cast<WordTitleBar *>(titleBar_)->addCaptionButtons(row);
}

void SheetWindow::buildRibbonTabs() {
    ribbon_ = new QTabWidget(this);
    ribbon_->setObjectName("excelRibbon");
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
    auto *layout = add(tr("Bố cục trang"));
    auto *formulas = add(tr("Công thức"));
    auto *data = add(tr("Dữ liệu"));
    auto *review = add(tr("Xem lại"));
    auto *view = add(tr("Xem"));

    buildHomeTools(home);
    buildInsertTools(insert);
    buildLayoutTools(layout);
    buildFormulasTools(formulas);
    buildDataTools(data);
    buildReviewTools(review);
    buildViewTools(view);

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

void SheetWindow::buildFormulaBar(QWidget *parent) {
    formulaBar_ = new QWidget(parent);
    formulaBar_->setObjectName("excelFormulaBar");
    formulaBar_->setFixedHeight(30);
    auto *row = new QHBoxLayout(formulaBar_);
    row->setContentsMargins(6, 3, 6, 3);
    row->setSpacing(4);

    nameBox_ = new QLineEdit(formulaBar_);
    nameBox_->setObjectName("excelNameBox");
    nameBox_->setFixedWidth(90);
    nameBox_->setAlignment(Qt::AlignCenter);
    nameBox_->setToolTip(tr("Hộp tên — nhập địa chỉ ô (vd: C10 hoặc A1:D5) và nhấn Enter"));
    connect(nameBox_, &QLineEdit::returnPressed, this, [this] {
        CellRange rng;
        if (parseRange(nameBox_->text(), rng)) {
            const auto n = rng.normalized();
            Sheet *s = currentSheet();
            if (s && n.r2 < s->rowCount && n.c2 < s->colCount) {
                view_->selectionModel()->select(
                    QItemSelection(model_->index(n.r1, n.c1), model_->index(n.r2, n.c2)),
                    QItemSelectionModel::ClearAndSelect);
                view_->setCurrentIndex(model_->index(n.r1, n.c1));
                view_->scrollTo(model_->index(n.r1, n.c1));
                view_->setFocus();
                return;
            }
        }
        syncFormulaBar();
    });
    row->addWidget(nameBox_);

    auto *sep = new QFrame(formulaBar_);
    sep->setFrameShape(QFrame::VLine);
    sep->setObjectName("excelFormulaSep");
    row->addWidget(sep);

    auto *cancelBtn = new QToolButton(formulaBar_);
    cancelBtn->setObjectName("formulaBtn");
    cancelBtn->setText(QStringLiteral("✕"));
    cancelBtn->setToolTip(tr("Hủy (Esc)"));
    connect(cancelBtn, &QToolButton::clicked, this, [this] { cancelFormulaBar(); });
    row->addWidget(cancelBtn);

    auto *okBtn = new QToolButton(formulaBar_);
    okBtn->setObjectName("formulaBtn");
    okBtn->setText(QStringLiteral("✓"));
    okBtn->setToolTip(tr("Xác nhận (Enter)"));
    connect(okBtn, &QToolButton::clicked, this, [this] { commitFormulaBar(); });
    row->addWidget(okBtn);

    auto *fxBtn = new QToolButton(formulaBar_);
    fxBtn->setObjectName("formulaBtn");
    fxBtn->setIcon(excelIcon(QStringLiteral("xlFx")));
    fxBtn->setIconSize(QSize(18, 18));
    fxBtn->setToolTip(tr("Chèn hàm (fx)"));
    connect(fxBtn, &QToolButton::clicked, this, [this] { showInsertFunctionDialog(); });
    row->addWidget(fxBtn);

    formulaEdit_ = new QLineEdit(formulaBar_);
    formulaEdit_->setObjectName("excelFormulaEdit");
    formulaEdit_->setPlaceholderText(tr("Nhập giá trị hoặc công thức bắt đầu bằng ="));
    connect(formulaEdit_, &QLineEdit::returnPressed, this, [this] { commitFormulaBar(); });
    row->addWidget(formulaEdit_, 1);
}

void SheetWindow::buildSheetBar(QWidget *parent) {
    auto *bar = new QWidget(parent);
    bar->setObjectName("excelSheetBar");
    bar->setFixedHeight(28);
    auto *row = new QHBoxLayout(bar);
    row->setContentsMargins(6, 0, 6, 0);
    row->setSpacing(4);

    auto *addBtn = new QToolButton(bar);
    addBtn->setObjectName("sheetAddBtn");
    addBtn->setText(QStringLiteral("+"));
    addBtn->setFixedSize(24, 22);
    addBtn->setToolTip(tr("Thêm trang tính mới"));
    connect(addBtn, &QToolButton::clicked, this, [this] { addSheet(); });
    row->addWidget(addBtn);

    sheetTabs_ = new QTabBar(bar);
    sheetTabs_->setObjectName("excelSheetTabs");
    sheetTabs_->setExpanding(false);
    sheetTabs_->setDrawBase(false);
    sheetTabs_->setMovable(false);
    sheetTabs_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(sheetTabs_, &QTabBar::currentChanged, this, [this](int idx) {
        if (!syncingUi_ && idx >= 0) switchSheet(idx);
    });
    connect(sheetTabs_, &QTabBar::tabBarDoubleClicked, this, [this](int idx) {
        if (idx >= 0) renameSheet(idx);
    });
    connect(sheetTabs_, &QTabBar::customContextMenuRequested, this, [this](const QPoint &pos) {
        showSheetTabMenu(pos);
    });
    row->addWidget(sheetTabs_);
    row->addStretch(1);

    parent->layout()->addWidget(bar);
}

void SheetWindow::buildStatusBar() {
    auto *bar = statusBar();
    bar->setSizeGripEnabled(false);

    statusMode_ = new QLabel(tr("Sẵn sàng"), this);
    bar->addWidget(statusMode_);

    statusStats_ = new QLabel(this);
    statusStats_->setObjectName("excelStats");
    bar->addPermanentWidget(statusStats_);

    auto *zoomOutBtn = new QToolButton(this);
    zoomOutBtn->setObjectName("statusViewButton");
    zoomOutBtn->setText(QStringLiteral("\u2212"));
    zoomOutBtn->setAutoRaise(true);
    zoomOutBtn->setFocusPolicy(Qt::NoFocus);

    zoomSlider_ = new QSlider(Qt::Horizontal, this);
    zoomSlider_->setObjectName("excelZoomSlider");
    zoomSlider_->setRange(50, 200);
    zoomSlider_->setValue(100);
    zoomSlider_->setFixedWidth(110);

    auto *zoomInBtn = new QToolButton(this);
    zoomInBtn->setObjectName("statusViewButton");
    zoomInBtn->setText(QStringLiteral("+"));
    zoomInBtn->setAutoRaise(true);
    zoomInBtn->setFocusPolicy(Qt::NoFocus);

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

void SheetWindow::buildFileMenu() {
    QMenu *menu = nullptr;
    if (!menuBar()->actions().isEmpty()) menu = menuBar()->actions().first()->menu();
    if (!menu) menu = menuBar()->addMenu(tr("Tệp"));
    else menu->clear();
    fileMenu_ = menu;
    auto addItem = [menu, this](const QString &text, const QString &iconId, const QKeySequence &sc, const std::function<void()> &fn) {
        auto *a = menu->addAction(iconId.isEmpty() ? QIcon() : excelIcon(iconId), text);
        if (!sc.isEmpty()) { a->setShortcut(sc); a->setShortcutContext(Qt::WindowShortcut); addAction(a); }
        connect(a, &QAction::triggered, this, fn);
        return a;
    };
    addItem(tr("Sổ làm việc mới"), "wordNew", QKeySequence::New, [this] { newWorkbook(); });
    addItem(tr("Mở…"), "wordOpen", QKeySequence::Open, [this] {
        const QString path = QFileDialog::getOpenFileName(this, tr("Mở bảng tính"), {}, tr("Bảng tính (*.xlsx *.simhiexcel *.csv *.tsv)"));
        if (!path.isEmpty()) openPath(path);
    });
    addItem(tr("Lưu"), "wordSave", QKeySequence::Save, [this] { save(); });
    addItem(tr("Lưu thành…"), "wordSave", QKeySequence::SaveAs, [this] {
        const QString path = QFileDialog::getSaveFileName(this, tr("Lưu bảng tính"), {},
            tr("Excel Workbook (*.xlsx);;CSV UTF-8 (*.csv);;OpenDocument (*.ods);;Excel 97-2003 (*.xls);;PDF (*.pdf);;TSV UTF-8 (*.tsv);;Bảng tính Simhi (*.simhiexcel)"));
        if (path.isEmpty()) return;
        QString err;
        if (!saveDocument(path, err)) QMessageBox::warning(this, tr("Lỗi lưu"), err);
    });

    auto *tplMenu = menu->addMenu(tr("Tạo từ mẫu"));
    const QList<QPair<QString, QString>> tpls = {
        {tr("Ngân sách tháng"), "budget"},
        {tr("Hóa đơn bán hàng"), "invoice"},
        {tr("Bảng điểm học sinh"), "grades"},
        {tr("Danh sách công việc"), "todo"}
    };
    for (const auto &t : tpls) {
        auto *a = tplMenu->addAction(t.first);
        connect(a, &QAction::triggered, this, [this, k = t.second] { applyExcelTemplate(k); });
    }

    auto *expMenu = menu->addMenu(tr("Xuất"));
    connect(expMenu->addAction(tr("Excel (.xlsx) — định dạng MS…")), &QAction::triggered, this, [this] { exportAsFormat("xlsx"); });
    connect(expMenu->addAction(excelIcon("xlCsv"), tr("CSV (.csv) — trao đổi dữ liệu…")), &QAction::triggered, this, [this] { exportAsFormat("csv"); });
    connect(expMenu->addAction(tr("ODS (.ods) — tương thích LibreOffice…")), &QAction::triggered, this, [this] { exportAsFormat("ods"); });
    connect(expMenu->addAction(tr("XLS (.xls) — tương thích Excel cũ…")), &QAction::triggered, this, [this] { exportAsFormat("xls"); });
    connect(expMenu->addAction(excelIcon("xlPdf"), tr("PDF (.pdf) — xuất báo cáo…")), &QAction::triggered, this, [this] { exportPdf(); });
    connect(expMenu->addAction(tr("TSV (.tsv) — dữ liệu dạng bảng…")), &QAction::triggered, this, [this] { exportAsFormat("tsv"); });
    connect(expMenu->addAction(tr("Simhi Excel (.simhiexcel)…")), &QAction::triggered, this, [this] { exportAsFormat("simhiexcel"); });

    addItem(tr("Nhập CSV…"), "xlCsv", {}, [this] { importCsvDialog(); });
    addItem(tr("Thiết lập trang…"), "wordMargins", {}, [this] { showPageSetupDialog(); });
    addItem(tr("In…"), "wordPrint", QKeySequence::Print, [this] { printSheet(); });
    menu->addSeparator();
    addItem(tr("Đóng"), "wordClose", QKeySequence::Close, [this] { close(); });
}

void SheetWindow::buildTellMe() {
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

    const auto run = [box, map](const QString &text) {
        if (auto *a = map.value(text.trimmed())) {
            a->trigger();
            box->clear();
            box->clearFocus();
        }
    };
    connect(completer, QOverload<const QString &>::of(&QCompleter::activated), this, run);
    connect(box, &QLineEdit::returnPressed, this, [box, run] { run(box->text()); });

    auto *titleRow = static_cast<QHBoxLayout *>(titleBar_->layout());
    const int at = titleRow->count() - 3;
    titleRow->insertWidget(at, box);
    titleRow->insertSpacing(at + 1, 6);
}

void SheetWindow::applyExcelTheme() {
    const bool d = darkMode_;
    QHash<QString, QString> t{
        {"title", d ? "#23272e" : "#217346"},
        {"tabHover", d ? "#3a3f47" : "#2e8b57"},
        {"fileTab", d ? "#14161a" : "#185c37"},
        {"fileTabHover", d ? "#2d3138" : "#1f6e43"},
        {"pane", d ? "#2b2f36" : "#f3f3f3"},
        {"line", d ? "#3d424b" : "#d6d6d6"},
        {"text", d ? "#e6e6e6" : "#262626"},
        {"muted", d ? "#a3a8b0" : "#5b5b5b"},
        {"hover", d ? "#3a3f47" : "#e1e1e1"},
        {"hoverLine", d ? "#505662" : "#c6c6c6"},
        {"pressed", d ? "#4a505a" : "#cfcfcf"},
        {"checked", d ? "#1f4a35" : "#c8e6d5"},
        {"checkedLine", d ? "#4cc38a" : "#217346"},
        {"accent", d ? "#4cc38a" : "#217346"},
        {"field", d ? "#1f2328" : "#ffffff"},
        {"fieldLine", d ? "#4a505a" : "#c6c6c6"},
        {"disabled", d ? "#6f747c" : "#9a9a9a"},
        {"selection", d ? "#1f4a35" : "#d8eee1"},
        {"menuBg", d ? "#2b2f36" : "#ffffff"},
        {"menuLine", d ? "#4a505a" : "#c6c6c6"},
        {"menuSel", d ? "#264d38" : "#d8eee1"},
        {"menuSelText", d ? "#ffffff" : "#1a1a1a"},
        {"qatBg", d ? "#2b2f36" : "#ffffff"},
        {"qatHover", d ? "#3a3f47" : "#d8eee1"},
        {"tellBg", d ? "#1f2328" : "#ffffff"},
        {"tellText", d ? "#e6e6e6" : "#262626"},
        {"gridBg", d ? "#1f2328" : "#ffffff"},
        {"gridLine", d ? "#383d45" : "#e1e1e1"},
        {"hdrBg", d ? "#2b2f36" : "#f3f2f1"},
        {"hdrText", d ? "#d0d4da" : "#323130"},
        {"status", d ? "#23272e" : "#217346"},
        {"scroll", d ? "#4a505a" : "#b0b0b0"},
        {"scrollHover", d ? "#6a707c" : "#8c8c8c"},
        {"sheetBar", d ? "#23272e" : "#f3f2f1"}
    };

    QString css = QStringLiteral(R"(
QMainWindow { background: @title@; }
QWidget#excelContainer { background: @pane@; }
QWidget#excelTitleBar { background: @title@; }
QLabel#excelTitleText { color: #ffffff; font-size: 12px; background: transparent; border: none; padding: 0 8px; }
QFrame#excelQat { background: @qatBg@; border-radius: 3px; }
QToolButton#qatButton { border: 1px solid transparent; border-radius: 2px; padding: 2px 4px; background: transparent; }
QToolButton#qatButton:hover { background: @qatHover@; }
QLineEdit#tellMe { background: @tellBg@; color: @tellText@; border: 1px solid @tellBg@; border-radius: 2px; padding: 3px 8px; min-width: 240px; max-width: 240px; }
QTabWidget#excelRibbon { background: @title@; }
QTabWidget#excelRibbon::pane { border: none; border-bottom: 1px solid @line@; background: @pane@; }
QTabWidget#excelRibbon QTabBar { background: @title@; }
QTabWidget#excelRibbon QTabBar::tab { background: transparent; color: #ffffff; padding: 6px 14px; margin: 0; border: none; font-size: 13px; }
QTabWidget#excelRibbon QTabBar::tab:hover { background: @tabHover@; }
QTabWidget#excelRibbon QTabBar::tab:selected { background: @pane@; color: @accent@; }
QTabWidget#excelRibbon QTabBar::tab:first { background: @fileTab@; padding: 6px 22px; font-weight: bold; color: #ffffff; }
QTabWidget#excelRibbon QTabBar::tab:first:hover { background: @fileTabHover@; }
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
QMenu { background: @menuBg@; color: @text@; border: 1px solid @menuLine@; padding: 2px; }
QMenu::item { padding: 5px 28px 5px 26px; }
QMenu::item:selected { background: @menuSel@; color: @menuSelText@; }
QMenu::item:disabled { color: @disabled@; }
QMenu::separator { height: 1px; background: @line@; margin: 3px 6px; }
QFrame#excelFormulaSep { background: @line@; border: none; max-width: 1px; margin: 3px 2px; }
QWidget#excelFormulaBar { background: @pane@; border-bottom: 1px solid @line@; }
QLineEdit#excelNameBox, QLineEdit#excelFormulaEdit { background: @field@; color: @text@; border: 1px solid @fieldLine@; padding: 2px 6px; font-size: 12px; }
QLineEdit#excelFormulaEdit:focus, QLineEdit#excelNameBox:focus { border-color: @accent@; }
QToolButton#formulaBtn { color: @text@; background: transparent; border: 1px solid transparent; border-radius: 2px; padding: 1px 5px; font-weight: bold; }
QToolButton#formulaBtn:hover { background: @hover@; border-color: @hoverLine@; }
QTableView#excelGrid { background: @gridBg@; gridline-color: @gridLine@; border: none; color: @text@; }
QTableView#excelGrid QHeaderView::section { background: @hdrBg@; color: @hdrText@; border: 1px solid @gridLine@; font-size: 11px; padding: 2px; }
QTableView#excelGrid QTableCornerButton::section { background: @hdrBg@; border: 1px solid @gridLine@; }
QWidget#excelSheetBar { background: @sheetBar@; border-top: 1px solid @line@; }
QToolButton#sheetAddBtn { color: @accent@; background: transparent; border: 1px solid transparent; border-radius: 11px; font-size: 16px; font-weight: bold; }
QToolButton#sheetAddBtn:hover { background: @hover@; }
QTabBar#excelSheetTabs { background: @sheetBar@; border: none; }
QTabBar#excelSheetTabs::tab { background: @sheetBar@; color: @muted@; padding: 3px 16px; border: none; border-right: 1px solid @line@; font-size: 12px; }
QTabBar#excelSheetTabs::tab:!selected { background: @sheetBar@; color: @muted@; }
QTabBar#excelSheetTabs::tab:hover { background: @hover@; color: @text@; }
QTabBar#excelSheetTabs::tab:selected { background: @field@; color: @accent@; font-weight: bold; border-bottom: 2px solid @accent@; }
QScrollBar:vertical { background: @pane@; width: 14px; margin: 0; }
QScrollBar::handle:vertical { background: @scroll@; min-height: 36px; margin: 2px 3px; border-radius: 2px; }
QScrollBar::handle:vertical:hover { background: @scrollHover@; }
QScrollBar:horizontal { background: @pane@; height: 14px; margin: 0; }
QScrollBar::handle:horizontal { background: @scroll@; min-width: 36px; margin: 3px 2px; border-radius: 2px; }
QScrollBar::handle:horizontal:hover { background: @scrollHover@; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QToolTip { background: @menuBg@; color: @text@; border: 1px solid @menuLine@; padding: 3px 6px; }
)");
    if (d) {
        css += QStringLiteral(R"(
QDialog, QMessageBox, QInputDialog { background: @pane@; color: @text@; }
QDialog QLabel, QMessageBox QLabel { color: @text@; background: transparent; }
QDialog QLineEdit, QDialog QSpinBox, QDialog QDoubleSpinBox, QDialog QComboBox, QDialog QPlainTextEdit, QDialog QTextEdit { background: @field@; color: @text@; border: 1px solid @fieldLine@; padding: 2px 4px; }
QDialog QCheckBox, QDialog QRadioButton, QDialog QGroupBox { color: @text@; background: transparent; }
QPushButton { background: @hover@; color: @text@; border: 1px solid @hoverLine@; padding: 4px 14px; border-radius: 2px; }
QPushButton:hover { background: @pressed@; }
QPushButton:default { border-color: @accent@; }
QDialog QListWidget, QDialog QTableWidget { background: @field@; color: @text@; border: 1px solid @fieldLine@; }
)");
    }
    for (auto it = t.cbegin(); it != t.cend(); ++it)
        css.replace(QLatin1Char('@') + it.key() + QLatin1Char('@'), it.value());
    setStyleSheet(css);

    statusBar()->setStyleSheet(QStringLiteral(
        "QStatusBar { background: %1; color: #ffffff; } QStatusBar::item { border: none; }"
        "QStatusBar QLabel { color: #ffffff; padding: 0 8px; background: transparent; font-size: 12px; }"
        "QToolButton#statusViewButton { color: #ffffff; border: none; padding: 0 6px; font-size: 15px; background: transparent; }"
        "QToolButton#statusViewButton:hover { background: rgba(255,255,255,50); }"
        "QSlider#excelZoomSlider { background: transparent; border: none; min-height: 18px; }"
        "QSlider::groove:horizontal { height: 2px; background: rgba(255,255,255,150); border: none; }"
        "QSlider::sub-page:horizontal { height: 2px; background: #ffffff; }"
        "QSlider::add-page:horizontal { height: 2px; background: rgba(255,255,255,110); }"
        "QSlider::handle:horizontal { width: 6px; height: 14px; background: #ffffff; margin: -6px 0; border-radius: 1px; }")
                                   .arg(t.value("status")));
    setExcelIconDarkTheme(d);
    if (model_) model_->setDarkMode(d);
}

Qt::Edges SheetWindow::edgesAt(const QPoint &p) const {
    if (isMaximized() || isFullScreen()) return {};
    Qt::Edges e;
    const int corner = 14;
    if (p.x() < kEdge || (p.x() < corner && p.y() < kEdge) || (p.x() < corner && p.y() >= height() - kEdge)) e |= Qt::LeftEdge;
    if (p.x() >= width() - kEdge || (p.x() >= width() - corner && p.y() < kEdge) || (p.x() >= width() - corner && p.y() >= height() - kEdge)) e |= Qt::RightEdge;
    if (p.y() < kEdge || (p.y() < corner && p.x() < kEdge) || (p.y() < corner && p.x() >= width() - kEdge)) e |= Qt::TopEdge;
    if (p.y() >= height() - kEdge || (p.y() >= height() - corner && p.x() < kEdge) || (p.y() >= height() - corner && p.x() >= width() - kEdge)) e |= Qt::BottomEdge;
    return e;
}

void SheetWindow::mouseMoveEvent(QMouseEvent *event) {
    const Qt::Edges e = edgesAt(event->position().toPoint());
    if ((e & Qt::LeftEdge && e & Qt::TopEdge) || (e & Qt::RightEdge && e & Qt::BottomEdge)) setCursor(Qt::SizeFDiagCursor);
    else if ((e & Qt::RightEdge && e & Qt::TopEdge) || (e & Qt::LeftEdge && e & Qt::BottomEdge)) setCursor(Qt::SizeBDiagCursor);
    else if (e & (Qt::LeftEdge | Qt::RightEdge)) setCursor(Qt::SizeHorCursor);
    else if (e & (Qt::TopEdge | Qt::BottomEdge)) setCursor(Qt::SizeVerCursor);
    else unsetCursor();
    EditorWindow::mouseMoveEvent(event);
}

void SheetWindow::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        if (const Qt::Edges e = edgesAt(event->position().toPoint()); e && windowHandle()) {
            windowHandle()->startSystemResize(e);
            event->accept();
            return;
        }
    }
    EditorWindow::mousePressEvent(event);
}

void SheetWindow::leaveEvent(QEvent *event) { unsetCursor(); EditorWindow::leaveEvent(event); }

void SheetWindow::changeEvent(QEvent *event) {
    EditorWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange) {
        const int m = (isMaximized() || isFullScreen()) ? 0 : kEdge;
        setContentsMargins(m, m, m, m);
        if (titleBar_) static_cast<WordTitleBar *>(titleBar_)->refreshMaximizeState();
    }
}

bool SheetWindow::eventFilter(QObject *watched, QEvent *event) {
    if (watched == this && event->type() == QEvent::WindowTitleChange && titleLabel_) {
        titleLabel_->setText(windowTitle());
    }
    if (watched == view_ && event->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() == Qt::Key_Delete || ke->key() == Qt::Key_Backspace) {
            if (!view_->isPersistentEditorOpen(view_->currentIndex()) && qApp->focusWidget() == view_) {
                clearSelection(QStringLiteral("contents"));
                return true;
            }
        }
        if (ke->key() == Qt::Key_Escape && painterFormat_.has_value()) {
            painterFormat_.reset();
            if (painterAction_) painterAction_->setChecked(false);
            return true;
        }
        if (ke->matches(QKeySequence::Copy)) { copySelection(); return true; }
        if (ke->matches(QKeySequence::Cut)) { cutSelection(); return true; }
        if (ke->matches(QKeySequence::Paste)) { pasteSelection(); return true; }
    }
    return EditorWindow::eventFilter(watched, event);
}

bool SheetWindow::supportsPath(const QString &path) const {
    const QString ext = QFileInfo(path).suffix().toLower();
    return ext == "simhiexcel" || ext == "xlsx" || ext == "csv" || ext == "tsv";
}

bool SheetWindow::loadDocument(const QString &path, QString &error) {
    QByteArray data;
    if (!Simhi::readFile(path, data, error)) return false;
    const QString ext = QFileInfo(path).suffix().toLower();
    if (ext == QStringLiteral("csv")) {
        Sheet s;
        s.name = QFileInfo(path).baseName();
        if (s.name.isEmpty()) s.name = QStringLiteral("Sheet1");
        if (!importCsvToSheet(data, s, error)) return false;
        sheets_ = {s};
        activeSheet_ = 0;
    } else if (ext == QStringLiteral("tsv")) {
        Sheet s;
        s.name = QFileInfo(path).baseName();
        if (s.name.isEmpty()) s.name = QStringLiteral("Sheet1");
        if (!importTsvToSheet(data, s, error)) return false;
        sheets_ = {s};
        activeSheet_ = 0;
    } else if (ext == QStringLiteral("xlsx")) {
        if (!importXlsx(data, sheets_, error)) return false;
        activeSheet_ = 0;
    } else {
        if (!decodeWorkbook(data, sheets_, activeSheet_, error)) return false;
    }
    undoStack_->clear();
    rebuildSheetTabs();
    switchSheet(activeSheet_);
    return true;
}

bool SheetWindow::saveDocument(const QString &path, QString &error) {
    const QString ext = QFileInfo(path).suffix().toLower();
    QByteArray out;
    if (ext == QStringLiteral("csv")) {
        if (sheets_.size() > 1) {
            const auto btn = QMessageBox::warning(
                this, tr("Lưu CSV"),
                tr("CSV chỉ lưu trang tính hiện tại (%1) và không lưu công thức hay định dạng. Tiếp tục?")
                    .arg(sheets_[activeSheet_].name),
                QMessageBox::Save | QMessageBox::Cancel, QMessageBox::Cancel);
            if (btn != QMessageBox::Save) return false;
        }
        return Simhi::writeFile(path, exportSheetToCsv(sheets_[activeSheet_], true), error);
    }
    if (ext == QStringLiteral("tsv")) {
        return Simhi::writeFile(path, exportSheetToTsv(sheets_[activeSheet_], true), error);
    }
    if (ext == QStringLiteral("xlsx")) {
        if (!exportXlsx(sheets_, out, error)) return false;
        return Simhi::writeFile(path, out, error);
    }
    if (ext == QStringLiteral("ods")) {
        if (!exportOds(sheets_, out, error)) return false;
        return Simhi::writeFile(path, out, error);
    }
    if (ext == QStringLiteral("xls")) {
        if (!exportXlsXml(sheets_, out, error)) return false;
        return Simhi::writeFile(path, out, error);
    }
    if (!encodeWorkbook(sheets_, activeSheet_, out, error)) return false;
    return Simhi::writeFile(path, out, error);
}

QString SheetWindow::cellDisplay(int row, int col) const {
    const Sheet *s = currentSheet();
    if (!s) return {};
    const Cell *c = s->findCell(row, col);
    return c ? formatCellValue(*c) : QString();
}

QString SheetWindow::cellRaw(int row, int col) const {
    const Sheet *s = currentSheet();
    if (!s) return {};
    const Cell *c = s->findCell(row, col);
    return c ? c->raw : QString();
}

void SheetWindow::setCellRaw(int row, int col, const QString &raw) {
    Sheet *s = currentSheet();
    if (!s) return;
    if (raw.isEmpty()) {
        if (Cell *cell = s->findCell(row, col)) {
            cell->raw.clear();
            cell->value = QVariant();
            cell->error.clear();
            s->pruneCell(row, col);
        }
    } else {
        Cell &cell = s->ensureCell(row, col);
        cell.raw = raw;
        cell.value = parseLiteralValue(raw);
    }
    recalculateAndRefresh();
}
