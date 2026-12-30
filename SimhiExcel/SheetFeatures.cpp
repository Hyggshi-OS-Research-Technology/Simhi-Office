#include "SimhiExcel/SheetWindow.h"
#include "Core/FileIO.h"
#include "SimhiExcel/ExcelFormula.h"
#include "SimhiExcel/ExcelIcons.h"
#include "SimhiExcel/ExcelModel.h"
#include "SimhiExcel/ExcelWorkbook.h"
#include "SimhiWord/WordRibbon.h"
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QColorDialog>
#include <QComboBox>
#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPrintDialog>
#include <QPrinter>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QSet>
#include <QSlider>
#include <QSpinBox>
#include <QTabBar>
#include <QTableView>
#include <QTableWidget>
#include <QTextDocument>
#include <QTextEdit>
#include <QToolButton>
#include <QUndoStack>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

using namespace Simhi::Excel;
using Simhi::Word::RibbonGroup;
using Simhi::Word::RibbonPage;
using Simhi::Word::makeColorMenu;

namespace {

class ChartPreviewWidget : public QWidget {
public:
    enum Kind { Bar, Line, Pie };
    ChartPreviewWidget(QStringList labels, QList<double> values, Kind kind, QWidget *parent = nullptr)
        : QWidget(parent), labels_(std::move(labels)), values_(std::move(values)), kind_(kind) {
        setMinimumSize(460, 280);
    }
    void setKind(Kind k) { kind_ = k; update(); }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(rect(), Qt::white);
        if (values_.isEmpty()) {
            p.setPen(Qt::gray);
            p.drawText(rect(), Qt::AlignCenter, QObject::tr("Không có dữ liệu số trong vùng đã chọn."));
            return;
        }
        static const QColor kPalette[] = {
            QColor("#217346"), QColor("#2b579a"), QColor("#d83b01"), QColor("#744da9"),
            QColor("#038387"), QColor("#c4314b"), QColor("#ffb900"), QColor("#498205")
        };
        const QRectF plot = rect().adjusted(50, 24, -24, -44);

        if (kind_ == Pie) {
            double total = 0;
            for (double v : values_) if (v > 0) total += v;
            if (total <= 0) {
                p.setPen(Qt::gray);
                p.drawText(rect(), Qt::AlignCenter, QObject::tr("Cần ít nhất một giá trị dương cho biểu đồ tròn."));
                return;
            }
            const double side = std::min(plot.width(), plot.height());
            const QRectF circle(plot.center().x() - side / 2, plot.center().y() - side / 2, side, side);
            double angle = 0;
            for (int i = 0; i < values_.size(); ++i) {
                if (values_[i] <= 0) continue;
                const double span = 360.0 * (values_[i] / total);
                p.setBrush(kPalette[i % 8]);
                p.setPen(QPen(Qt::white, 1.5));
                p.drawPie(circle, int(angle * 16), int(span * 16));
                angle += span;
            }
            // Legend
            int ly = 24;
            for (int i = 0; i < values_.size() && i < 8; ++i) {
                p.fillRect(QRectF(12, ly, 12, 12), kPalette[i % 8]);
                p.setPen(Qt::black);
                const QString lbl = i < labels_.size() ? labels_[i] : QString::number(i + 1);
                p.drawText(QRectF(28, ly - 1, 140, 14), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("%1 (%2)").arg(lbl).arg(values_[i]));
                ly += 18;
            }
            return;
        }

        double maxV = 0, minV = 0;
        for (double v : values_) { maxV = std::max(maxV, v); minV = std::min(minV, v); }
        if (maxV == minV) maxV = minV + 1;
        const double range = maxV - minV;

        // Axes & grid
        p.setPen(QColor("#e1e1e1"));
        for (int i = 0; i <= 4; ++i) {
            const double y = plot.bottom() - plot.height() * i / 4.0;
            p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
            p.setPen(QColor("#5b5b5b"));
            p.drawText(QRectF(2, y - 8, 44, 16), Qt::AlignRight | Qt::AlignVCenter,
                       QString::number(minV + range * i / 4.0, 'g', 4));
            p.setPen(QColor("#e1e1e1"));
        }
        p.setPen(QColor("#8a8886"));
        p.drawLine(plot.bottomLeft(), plot.bottomRight());
        p.drawLine(plot.topLeft(), plot.bottomLeft());

        const int n = int(values_.size());
        const double step = plot.width() / std::max(1, n);
        if (kind_ == Bar) {
            const double bw = std::max(6.0, step * 0.62);
            for (int i = 0; i < n; ++i) {
                const double x = plot.left() + step * i + (step - bw) / 2.0;
                const double h = (values_[i] - minV) / range * plot.height();
                p.setPen(Qt::NoPen);
                p.setBrush(kPalette[i % 8]);
                p.drawRect(QRectF(x, plot.bottom() - h, bw, h));
                p.setPen(Qt::black);
                const QString lbl = i < labels_.size() ? labels_[i] : QString::number(i + 1);
                p.drawText(QRectF(plot.left() + step * i, plot.bottom() + 4, step, 24),
                           Qt::AlignCenter | Qt::TextWordWrap, lbl);
            }
        } else {
            QPolygonF poly;
            for (int i = 0; i < n; ++i) {
                const double x = plot.left() + step * i + step / 2.0;
                const double y = plot.bottom() - (values_[i] - minV) / range * plot.height();
                poly << QPointF(x, y);
            }
            p.setPen(QPen(QColor("#217346"), 2.5));
            p.drawPolyline(poly);
            for (int i = 0; i < n; ++i) {
                p.setBrush(QColor("#217346"));
                p.setPen(QPen(Qt::white, 1.5));
                p.drawEllipse(poly[i], 4.5, 4.5);
                p.setPen(Qt::black);
                const QString lbl = i < labels_.size() ? labels_[i] : QString::number(i + 1);
                p.drawText(QRectF(plot.left() + step * i, plot.bottom() + 4, step, 24),
                           Qt::AlignCenter | Qt::TextWordWrap, lbl);
            }
        }
    }
private:
    QStringList labels_;
    QList<double> values_;
    Kind kind_;
};

} // namespace

// ---------------------------------------------------------------------------
// Sheet access & selection helpers
// ---------------------------------------------------------------------------

Sheet *SheetWindow::currentSheet() {
    if (activeSheet_ < 0 || activeSheet_ >= sheets_.size()) return nullptr;
    return &sheets_[activeSheet_];
}

const Sheet *SheetWindow::currentSheet() const {
    if (activeSheet_ < 0 || activeSheet_ >= sheets_.size()) return nullptr;
    return &sheets_[activeSheet_];
}

CellRange SheetWindow::selectedRange() const {
    const auto idx = view_->selectionModel() ? view_->selectionModel()->selectedIndexes() : QModelIndexList{};
    if (idx.isEmpty()) {
        const auto cur = view_->currentIndex();
        if (cur.isValid()) return {cur.row(), cur.column(), cur.row(), cur.column()};
        return {0, 0, 0, 0};
    }
    int r1 = idx.first().row(), c1 = idx.first().column(), r2 = r1, c2 = c1;
    for (const auto &i : idx) {
        r1 = std::min(r1, i.row()); c1 = std::min(c1, i.column());
        r2 = std::max(r2, i.row()); c2 = std::max(c2, i.column());
    }
    return {r1, c1, r2, c2};
}

void SheetWindow::forEachSelectedCell(const std::function<void(int, int, Cell &)> &fn) {
    Sheet *s = currentSheet();
    if (!s) return;
    const auto rng = selectedRange().normalized();
    for (int r = rng.r1; r <= rng.r2; ++r) {
        for (int c = rng.c1; c <= rng.c2; ++c) {
            Cell &cell = s->ensureCell(r, c);
            fn(r, c, cell);
            s->pruneCell(r, c);
        }
    }
}

void SheetWindow::modifySelectedFormat(const std::function<void(CellFormat &)> &fn) {
    forEachSelectedCell([&fn](int, int, Cell &cell) { fn(cell.format); });
    model_->refreshRange(selectedRange());
    markChanged();
    syncFormatControls();
}

void SheetWindow::syncFormulaBar() {
    if (!nameBox_ || !formulaEdit_) return;
    const auto rng = selectedRange();
    nameBox_->setText(rangeAddress(rng));
    const auto cur = view_->currentIndex();
    const Sheet *s = currentSheet();
    const Cell *cell = (s && cur.isValid()) ? s->findCell(cur.row(), cur.column()) : nullptr;
    formulaEdit_->setText(cell ? cell->raw : QString());
}

void SheetWindow::syncFormatControls() {
    if (syncingUi_) return;
    syncingUi_ = true;
    const auto cur = view_->currentIndex();
    const Sheet *s = currentSheet();
    const Cell *cell = (s && cur.isValid()) ? s->findCell(cur.row(), cur.column()) : nullptr;
    const CellFormat f = cell ? cell->format : CellFormat{};
    if (boldAction_) boldAction_->setChecked(f.bold);
    if (italicAction_) italicAction_->setChecked(f.italic);
    if (underlineAction_) underlineAction_->setChecked(f.underline);
    if (strikeAction_) strikeAction_->setChecked(f.strikethrough);
    if (wrapAction_) wrapAction_->setChecked(f.wrapText);
    if (fontBox_ && !f.fontFamily.isEmpty()) fontBox_->setCurrentFont(QFont(f.fontFamily));
    if (fontSize_) fontSize_->setCurrentText(QString::number(f.fontSize));
    if (numFormatBox_) numFormatBox_->setCurrentIndex(int(f.numFormat));
    if (gridAction_ && s) gridAction_->setChecked(s->showGridlines);
    if (headAction_ && s) headAction_->setChecked(s->showHeadings);
    syncingUi_ = false;
}

void SheetWindow::updateStatusStats() {
    if (!statusStats_) return;
    const Sheet *s = currentSheet();
    if (!s) { statusStats_->clear(); return; }
    const auto rng = selectedRange().normalized();
    const int totalCells = (rng.r2 - rng.r1 + 1) * (rng.c2 - rng.c1 + 1);
    if (totalCells <= 1) { statusStats_->clear(); return; }
    int countNonEmpty = 0, countNum = 0;
    double sum = 0.0;
    for (int r = rng.r1; r <= rng.r2; ++r) {
        for (int c = rng.c1; c <= rng.c2; ++c) {
            const Cell *cell = s->findCell(r, c);
            if (!cell || cell->raw.isEmpty()) continue;
            ++countNonEmpty;
            if (cell->error.isEmpty() && (cell->value.metaType().id() == QMetaType::Double || cell->value.metaType().id() == QMetaType::Int)) {
                sum += cell->value.toDouble();
                ++countNum;
            }
        }
    }
    if (countNonEmpty == 0) { statusStats_->clear(); return; }
    QStringList parts;
    if (countNum > 0) parts << tr("Trung bình: %1").arg(QString::number(sum / countNum, 'g', 8));
    parts << tr("Đếm: %1").arg(countNonEmpty);
    if (countNum > 0) parts << tr("Tổng: %1").arg(QString::number(sum, 'g', 10));
    statusStats_->setText(parts.join(QStringLiteral("   |   ")));
}

void SheetWindow::commitFormulaBar() {
    const auto cur = view_->currentIndex();
    if (!cur.isValid()) return;
    model_->setData(cur, formulaEdit_->text(), Qt::EditRole);
    const int nextRow = std::min(cur.row() + 1, model_->rowCount() - 1);
    view_->setCurrentIndex(model_->index(nextRow, cur.column()));
    view_->setFocus();
}

void SheetWindow::cancelFormulaBar() {
    syncFormulaBar();
    view_->setFocus();
}

void SheetWindow::applyMergesToView() {
    if (!view_) return;
    view_->clearSpans();
    const Sheet *s = currentSheet();
    if (!s) return;
    for (const auto &m : s->merges) {
        const auto n = m.normalized();
        const int rs = n.r2 - n.r1 + 1;
        const int cs = n.c2 - n.c1 + 1;
        if (rs > 1 || cs > 1) view_->setSpan(n.r1, n.c1, rs, cs);
    }
}

void SheetWindow::applyColRowSizesToView() {
    if (!view_) return;
    const Sheet *s = currentSheet();
    if (!s) return;
    syncingUi_ = true;
    const double scale = zoomPercent_ / 100.0;
    view_->horizontalHeader()->setDefaultSectionSize(int(kDefaultColWidth * scale));
    view_->verticalHeader()->setDefaultSectionSize(int(kDefaultRowHeight * scale));
    for (auto it = s->colWidths.cbegin(); it != s->colWidths.cend(); ++it)
        view_->setColumnWidth(it.key(), std::max(24, int(it.value() * scale)));
    for (auto it = s->rowHeights.cbegin(); it != s->rowHeights.cend(); ++it)
        view_->setRowHeight(it.key(), std::max(16, int(it.value() * scale)));
    view_->setShowGrid(s->showGridlines);
    view_->horizontalHeader()->setVisible(s->showHeadings);
    view_->verticalHeader()->setVisible(s->showHeadings);
    syncingUi_ = false;
}

void SheetWindow::recalculateAndRefresh() {
    recalculateWorkbook(sheets_);
    model_->refreshAll();
    applyMergesToView();
    syncFormulaBar();
    updateStatusStats();
}

// ---------------------------------------------------------------------------
// Ribbon Pages
// ---------------------------------------------------------------------------

void SheetWindow::buildHomeTools(Page *home) {
    // 1. Clipboard
    auto *clip = home->addGroup(tr("Bảng tạm"));
    auto *pasteAct = addTool(tr("Dán"), "wordPaste", QKeySequence::Paste);
    connect(pasteAct, &QAction::triggered, this, [this] { pasteSelection(); });
    clip->addLarge(pasteAct);
    auto *clipCol = clip->addBlock();
    auto *cutAct = addTool(tr("Cắt"), "wordCut", QKeySequence::Cut);
    auto *copyAct = addTool(tr("Sao chép"), "wordCopy", QKeySequence::Copy);
    painterAction_ = addTool(tr("Cọ định dạng"), "wordFormatPainter");
    painterAction_->setCheckable(true);
    connect(cutAct, &QAction::triggered, this, [this] { cutSelection(); });
    connect(copyAct, &QAction::triggered, this, [this] { copySelection(); });
    connect(painterAction_, &QAction::toggled, this, [this](bool on) {
        if (on) {
            const auto cur = view_->currentIndex();
            const Sheet *s = currentSheet();
            const Cell *cell = (s && cur.isValid()) ? s->findCell(cur.row(), cur.column()) : nullptr;
            painterFormat_ = cell ? cell->format : CellFormat{};
        } else {
            painterFormat_.reset();
        }
    });
    clip->addSmall(clipCol, cutAct, true);
    clip->addSmall(clipCol, copyAct, true);
    clip->addSmall(clipCol, painterAction_, true);

    // 2. Font
    auto *fontG = home->addGroup(tr("Phông chữ"));
    auto *fontCol = fontG->addBlock();
    auto *fontRow1 = fontG->addRow(fontCol);
    fontBox_ = new QFontComboBox(fontG);
    fontBox_->setFixedWidth(135);
    connect(fontBox_, &QFontComboBox::currentFontChanged, this, [this](const QFont &f) {
        if (!syncingUi_) modifySelectedFormat([&f](CellFormat &cf) { cf.fontFamily = f.family(); });
    });
    fontRow1->addWidget(fontBox_);
    fontSize_ = new QComboBox(fontG);
    fontSize_->setEditable(true);
    fontSize_->setFixedWidth(48);
    for (int sz : {8, 9, 10, 11, 12, 14, 16, 18, 20, 24, 28, 36}) fontSize_->addItem(QString::number(sz));
    fontSize_->setCurrentText(QStringLiteral("10"));
    connect(fontSize_, &QComboBox::currentTextChanged, this, [this](const QString &t) {
        if (syncingUi_) return;
        bool ok = false; const int pt = t.toInt(&ok);
        if (ok && pt >= 6 && pt <= 96) modifySelectedFormat([pt](CellFormat &cf) { cf.fontSize = pt; });
    });
    fontRow1->addWidget(fontSize_);

    auto *growAct = addTool(tr("Tăng cỡ chữ"), "xlFontGrow");
    auto *shrinkAct = addTool(tr("Giảm cỡ chữ"), "xlFontShrink");
    connect(growAct, &QAction::triggered, this, [this] { modifySelectedFormat([](CellFormat &cf) { cf.fontSize = std::min(72, cf.fontSize + 1); }); });
    connect(shrinkAct, &QAction::triggered, this, [this] { modifySelectedFormat([](CellFormat &cf) { cf.fontSize = std::max(6, cf.fontSize - 1); }); });
    fontG->addSmall(fontRow1, growAct, false);
    fontG->addSmall(fontRow1, shrinkAct, false);

    auto *fontRow2 = fontG->addRow(fontCol);
    boldAction_ = addTool(tr("Đậm"), "wordBold", QKeySequence::Bold); boldAction_->setCheckable(true);
    italicAction_ = addTool(tr("Nghiêng"), "wordItalic", QKeySequence::Italic); italicAction_->setCheckable(true);
    underlineAction_ = addTool(tr("Gạch chân"), "wordUnderline", QKeySequence::Underline); underlineAction_->setCheckable(true);
    strikeAction_ = addTool(tr("Gạch ngang"), "wordStrike"); strikeAction_->setCheckable(true);
    connect(boldAction_, &QAction::toggled, this, [this](bool on) { if (!syncingUi_) modifySelectedFormat([on](CellFormat &cf) { cf.bold = on; }); });
    connect(italicAction_, &QAction::toggled, this, [this](bool on) { if (!syncingUi_) modifySelectedFormat([on](CellFormat &cf) { cf.italic = on; }); });
    connect(underlineAction_, &QAction::toggled, this, [this](bool on) { if (!syncingUi_) modifySelectedFormat([on](CellFormat &cf) { cf.underline = on; }); });
    connect(strikeAction_, &QAction::toggled, this, [this](bool on) { if (!syncingUi_) modifySelectedFormat([on](CellFormat &cf) { cf.strikethrough = on; }); });
    fontG->addSmall(fontRow2, boldAction_, false);
    fontG->addSmall(fontRow2, italicAction_, false);
    fontG->addSmall(fontRow2, underlineAction_, false);
    fontG->addSmall(fontRow2, strikeAction_, false);

    auto *borderMenu = new QMenu(this);
    const QList<QPair<QString, QString>> presets = {
        {tr("Tất cả viền"), "all"}, {tr("Viền ngoài"), "outer"}, {tr("Viền dưới"), "bottom"},
        {tr("Viền trên"), "top"}, {tr("Viền trái"), "left"}, {tr("Viền phải"), "right"},
        {tr("Viền ngoài dày"), "thick"}, {tr("Không viền"), "none"}
    };
    for (const auto &pr : presets) {
        auto *a = borderMenu->addAction(pr.first);
        connect(a, &QAction::triggered, this, [this, k = pr.second] { applyBorderPreset(k); });
    }
    fontG->addSmallMenu(fontRow2, tr("Viền"), excelIcon("xlBorders"), borderMenu, false);

    fillColorAction_ = addTool(tr("Màu nền"), "xlFill");
    fillColorAction_->setIcon(excelIcon("xlFill", fillColor_));
    connect(fillColorAction_, &QAction::triggered, this, [this] { setFillColorValue(fillColor_); });
    auto *fillMenu = makeColorMenu(this, [this](const QColor &c) { setFillColorValue(c); },
                                   tr("Không màu nền"), [this] { setFillColorValue(QColor()); });
    fontG->addSmall(fontRow2, fillColorAction_, false, fillMenu);

    textColorAction_ = addTool(tr("Màu chữ"), "wordColor");
    textColorAction_->setIcon(excelIcon("wordColor", textColor_));
    connect(textColorAction_, &QAction::triggered, this, [this] { setTextColorValue(textColor_); });
    auto *colorMenu = makeColorMenu(this, [this](const QColor &c) { setTextColorValue(c); },
                                    tr("Màu tự động"), [this] { setTextColorValue(QColor()); });
    fontG->addSmall(fontRow2, textColorAction_, false, colorMenu);
    fontG->setLauncher([this] { showFormatCellsDialog(); }, tr("Định dạng ô…"));

    // 3. Alignment
    auto *alignG = home->addGroup(tr("Căn chỉnh"));
    auto *alignCol = alignG->addBlock();
    auto *aRow1 = alignG->addRow(alignCol);
    auto *topAct = addTool(tr("Căn trên"), "xlAlignTop");
    auto *midAct = addTool(tr("Căn giữa dọc"), "xlAlignMiddle");
    auto *botAct = addTool(tr("Căn dưới"), "xlAlignBottom");
    connect(topAct, &QAction::triggered, this, [this] { modifySelectedFormat([](CellFormat &cf) { cf.vAlign = VAlign::Top; }); });
    connect(midAct, &QAction::triggered, this, [this] { modifySelectedFormat([](CellFormat &cf) { cf.vAlign = VAlign::Middle; }); });
    connect(botAct, &QAction::triggered, this, [this] { modifySelectedFormat([](CellFormat &cf) { cf.vAlign = VAlign::Bottom; }); });
    alignG->addSmall(aRow1, topAct, false);
    alignG->addSmall(aRow1, midAct, false);
    alignG->addSmall(aRow1, botAct, false);

    auto *aRow2 = alignG->addRow(alignCol);
    auto *leftAct = addTool(tr("Căn trái"), "wordAlignLeft");
    auto *centerAct = addTool(tr("Căn giữa"), "wordAlignCenter");
    auto *rightAct = addTool(tr("Căn phải"), "wordAlignRight");
    connect(leftAct, &QAction::triggered, this, [this] { modifySelectedFormat([](CellFormat &cf) { cf.hAlign = HAlign::Left; }); });
    connect(centerAct, &QAction::triggered, this, [this] { modifySelectedFormat([](CellFormat &cf) { cf.hAlign = HAlign::Center; }); });
    connect(rightAct, &QAction::triggered, this, [this] { modifySelectedFormat([](CellFormat &cf) { cf.hAlign = HAlign::Right; }); });
    alignG->addSmall(aRow2, leftAct, false);
    alignG->addSmall(aRow2, centerAct, false);
    alignG->addSmall(aRow2, rightAct, false);

    auto *wmCol = alignG->addBlock();
    wrapAction_ = addTool(tr("Ngắt dòng"), "xlWrapText"); wrapAction_->setCheckable(true);
    mergeAction_ = addTool(tr("Gộp && giữa"), "xlMerge");
    connect(wrapAction_, &QAction::toggled, this, [this](bool on) { if (!syncingUi_) modifySelectedFormat([on](CellFormat &cf) { cf.wrapText = on; }); });
    connect(mergeAction_, &QAction::triggered, this, [this] { toggleMergeSelection(); });
    alignG->addSmall(wmCol, wrapAction_, true);
    alignG->addSmall(wmCol, mergeAction_, true);

    // 4. Number
    auto *numG = home->addGroup(tr("Số"));
    auto *numCol = numG->addBlock();
    numFormatBox_ = new QComboBox(numG);
    numFormatBox_->setFixedWidth(120);
    numFormatBox_->addItems({tr("Chung"), tr("Số"), tr("Tiền tệ"), tr("Phần trăm"), tr("Ngày"), tr("Văn bản")});
    connect(numFormatBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        if (!syncingUi_) applyNumberFormat(static_cast<NumberFormat>(idx));
    });
    numCol->addWidget(numFormatBox_);

    auto *nRow2 = numG->addRow(numCol);
    auto *curAct = addTool(tr("Tiền tệ"), "xlCurrency");
    auto *pctAct = addTool(tr("Phần trăm"), "xlPercent");
    auto *comAct = addTool(tr("Dấu phẩy"), "xlComma");
    auto *incAct = addTool(tr("Tăng số lẻ"), "xlDecInc");
    auto *decAct = addTool(tr("Giảm số lẻ"), "xlDecDec");
    connect(curAct, &QAction::triggered, this, [this] { applyNumberFormat(NumberFormat::Currency); });
    connect(pctAct, &QAction::triggered, this, [this] { applyNumberFormat(NumberFormat::Percentage); });
    connect(comAct, &QAction::triggered, this, [this] { modifySelectedFormat([](CellFormat &cf) { cf.numFormat = NumberFormat::Number; cf.useThousands = true; }); });
    connect(incAct, &QAction::triggered, this, [this] { adjustDecimals(1); });
    connect(decAct, &QAction::triggered, this, [this] { adjustDecimals(-1); });
    numG->addSmall(nRow2, curAct, false);
    numG->addSmall(nRow2, pctAct, false);
    numG->addSmall(nRow2, comAct, false);
    numG->addSmall(nRow2, incAct, false);
    numG->addSmall(nRow2, decAct, false);
    numG->setLauncher([this] { showFormatCellsDialog(); }, tr("Định dạng số…"));

    // 5. Styles
    auto *styleG = home->addGroup(tr("Kiểu"));
    auto *condAct = addTool(tr("Định dạng\nđiều kiện"), "xlCondFormat");
    connect(condAct, &QAction::triggered, this, [this] { showConditionalFormatDialog(); });
    styleG->addLarge(condAct);
    auto *tblAct = addTool(tr("Định dạng\nbảng"), "xlFormatTable");
    connect(tblAct, &QAction::triggered, this, [this] {
        const auto rng = selectedRange().normalized();
        Sheet *s = currentSheet();
        if (!s) return;
        for (int r = rng.r1; r <= rng.r2; ++r) {
            for (int c = rng.c1; c <= rng.c2; ++c) {
                Cell &cell = s->ensureCell(r, c);
                if (r == rng.r1) {
                    cell.format.bgColor = QColor("#217346");
                    cell.format.textColor = Qt::white;
                    cell.format.bold = true;
                } else if ((r - rng.r1) % 2 == 1) {
                    cell.format.bgColor = QColor("#e9f3ee");
                    cell.format.textColor = QColor("#1f1f1f");
                } else {
                    cell.format.bgColor = QColor("#ffffff");
                    cell.format.textColor = QColor("#1f1f1f");
                }
                cell.format.borders = {r == rng.r1, r == rng.r2, c == rng.c1, c == rng.c2, QColor("#217346"), 1};
            }
        }
        model_->refreshRange(rng);
        markChanged();
    });
    styleG->addLarge(tblAct);

    // 6. Cells
    auto *cellsG = home->addGroup(tr("Ô"));
    auto *cCol = cellsG->addBlock();
    auto *insRow = addTool(tr("Chèn hàng"), "xlInsertRow");
    auto *insCol = addTool(tr("Chèn cột"), "xlInsertCol");
    auto *fmtCell = addTool(tr("Định dạng ô"), "xlFormatCells");
    connect(insRow, &QAction::triggered, this, [this] { insertRowAtSelection(); });
    connect(insCol, &QAction::triggered, this, [this] { insertColAtSelection(); });
    connect(fmtCell, &QAction::triggered, this, [this] { showFormatCellsDialog(); });
    cellsG->addSmall(cCol, insRow, true);
    cellsG->addSmall(cCol, insCol, true);
    cellsG->addSmall(cCol, fmtCell, true);

    auto *dCol = cellsG->addBlock();
    auto *delRow = addTool(tr("Xóa hàng"), "xlDeleteRow");
    auto *delCol = addTool(tr("Xóa cột"), "xlDeleteCol");
    connect(delRow, &QAction::triggered, this, [this] { deleteRowAtSelection(); });
    connect(delCol, &QAction::triggered, this, [this] { deleteColAtSelection(); });
    cellsG->addSmall(dCol, delRow, true);
    cellsG->addSmall(dCol, delCol, true);

    // 7. Editing
    auto *editG = home->addGroup(tr("Chỉnh sửa"));
    auto *sumMenu = new QMenu(this);
    for (const QString &fn : {"SUM", "AVERAGE", "COUNT", "MAX", "MIN"}) {
        auto *a = sumMenu->addAction(fn);
        connect(a, &QAction::triggered, this, [this, fn] { insertAutoSum(fn); });
    }
    auto *sumAct = addTool(tr("Tổng tự động"), "xlAutoSum");
    connect(sumAct, &QAction::triggered, this, [this] { insertAutoSum(QStringLiteral("SUM")); });
    editG->addLargeMenu(tr("Tổng\ntự động"), excelIcon("xlAutoSum"), sumMenu);

    auto *eCol = editG->addBlock();
    auto *clearMenu = new QMenu(this);
    connect(clearMenu->addAction(tr("Xóa nội dung")), &QAction::triggered, this, [this] { clearSelection("contents"); });
    connect(clearMenu->addAction(tr("Xóa định dạng")), &QAction::triggered, this, [this] { clearSelection("formats"); });
    connect(clearMenu->addAction(tr("Xóa ghi chú")), &QAction::triggered, this, [this] { clearSelection("comments"); });
    connect(clearMenu->addAction(tr("Xóa tất cả")), &QAction::triggered, this, [this] { clearSelection("all"); });
    editG->addSmallMenu(eCol, tr("Xóa"), excelIcon("xlClear"), clearMenu, true);

    auto *sortAZ = addTool(tr("Sắp xếp A–Z"), "xlSortAZ");
    connect(sortAZ, &QAction::triggered, this, [this] { sortSelection(true); });
    editG->addSmall(eCol, sortAZ, true);

    auto *findAct = addTool(tr("Tìm && Chọn"), "wordFind", QKeySequence::Find);
    connect(findAct, &QAction::triggered, this, [this] { showFindReplaceDialog(); });
    editG->addSmall(eCol, findAct, true);
}

void SheetWindow::buildInsertTools(Page *insert) {
    auto *structG = insert->addGroup(tr("Hàng & Cột"));
    auto *insRow = addTool(tr("Chèn hàng"), "xlInsertRow");
    auto *insCol = addTool(tr("Chèn cột"), "xlInsertCol");
    connect(insRow, &QAction::triggered, this, [this] { insertRowAtSelection(); });
    connect(insCol, &QAction::triggered, this, [this] { insertColAtSelection(); });
    structG->addLarge(insRow);
    structG->addLarge(insCol);

    auto *chartG = insert->addGroup(tr("Biểu đồ"));
    auto *chartAct = addTool(tr("Biểu đồ"), "xlChart");
    connect(chartAct, &QAction::triggered, this, [this] { showChartDialog(); });
    chartG->addLarge(chartAct);

    auto *noteG = insert->addGroup(tr("Ghi chú"));
    auto *commentAct = addTool(tr("Ghi chú"), "xlComment");
    connect(commentAct, &QAction::triggered, this, [this] { showCommentDialog(); });
    noteG->addLarge(commentAct);

    auto *textG = insert->addGroup(tr("Văn bản & Ngày"));
    auto *dateAct = addTool(tr("Ngày\nhôm nay"), "xlDate");
    connect(dateAct, &QAction::triggered, this, [this] {
        const auto cur = view_->currentIndex();
        if (cur.isValid()) model_->setData(cur, QDate::currentDate().toString(QStringLiteral("dd/MM/yyyy")), Qt::EditRole);
    });
    textG->addLarge(dateAct);
    auto *fxAct = addTool(tr("Chèn hàm"), "xlFx");
    connect(fxAct, &QAction::triggered, this, [this] { showInsertFunctionDialog(); });
    textG->addLarge(fxAct);
}

void SheetWindow::buildLayoutTools(Page *layout) {
    auto *pageG = layout->addGroup(tr("Thiết lập trang"));
    auto *setupAct = addTool(tr("Cỡ giấy & Lề"), "wordMargins");
    connect(setupAct, &QAction::triggered, this, [this] { showPageSetupDialog(); });
    pageG->addLarge(setupAct);
    auto *printAct = addTool(tr("In trang tính"), "wordPrint", QKeySequence::Print);
    connect(printAct, &QAction::triggered, this, [this] { printSheet(); });
    pageG->addLarge(printAct);
    auto *pdfAct = addTool(tr("Xuất PDF"), "xlPdf");
    connect(pdfAct, &QAction::triggered, this, [this] { exportPdf(); });
    pageG->addLarge(pdfAct);

    auto *optG = layout->addGroup(tr("Tùy chọn trang tính"));
    auto *col = optG->addBlock();
    auto *grid = addTool(tr("Đường lưới"), "xlGridlines"); grid->setCheckable(true); grid->setChecked(true);
    connect(grid, &QAction::toggled, this, [this](bool on) {
        if (Sheet *s = currentSheet()) { s->showGridlines = on; view_->setShowGrid(on); markChanged(); }
    });
    auto *head = addTool(tr("Tiêu đề"), "xlHeadings"); head->setCheckable(true); head->setChecked(true);
    connect(head, &QAction::toggled, this, [this](bool on) {
        if (Sheet *s = currentSheet()) { s->showHeadings = on; view_->horizontalHeader()->setVisible(on); view_->verticalHeader()->setVisible(on); markChanged(); }
    });
    optG->addSmall(col, grid, true);
    optG->addSmall(col, head, true);
}

void SheetWindow::buildFormulasTools(Page *formulas) {
    auto *libG = formulas->addGroup(tr("Thư viện hàm"));
    auto *fxAct = addTool(tr("Chèn hàm\n(fx)"), "xlFx");
    connect(fxAct, &QAction::triggered, this, [this] { showInsertFunctionDialog(); });
    libG->addLarge(fxAct);

    auto *autoG = formulas->addGroup(tr("Tính nhanh"));
    auto *col = autoG->addBlock();
    for (const auto &pair : QList<QPair<QString, QString>>{{"SUM", tr("Tổng (SUM)")}, {"AVERAGE", tr("Trung bình")}, {"COUNT", tr("Đếm (COUNT)")}}) {
        auto *a = addTool(pair.second, "xlAutoSum");
        connect(a, &QAction::triggered, this, [this, fn = pair.first] { insertAutoSum(fn); });
        autoG->addSmall(col, a, true);
    }
    auto *col2 = autoG->addBlock();
    for (const auto &pair : QList<QPair<QString, QString>>{{"MAX", tr("Lớn nhất (MAX)")}, {"MIN", tr("Nhỏ nhất (MIN)")}}) {
        auto *a = addTool(pair.second, "xlAutoSum");
        connect(a, &QAction::triggered, this, [this, fn = pair.first] { insertAutoSum(fn); });
        autoG->addSmall(col2, a, true);
    }

    auto *auditG = formulas->addGroup(tr("Kiểm tra & Tính toán"));
    showFormulasAction_ = addTool(tr("Hiện\ncông thức"), "xlShowFormulas");
    showFormulasAction_->setCheckable(true);
    connect(showFormulasAction_, &QAction::toggled, this, [this](bool on) { model_->setShowFormulas(on); });
    auditG->addLarge(showFormulasAction_);

    auto *recalcAct = addTool(tr("Tính lại\n(F9)"), "xlRecalc");
    connect(recalcAct, &QAction::triggered, this, [this] { recalculateAndRefresh(); });
    auditG->addLarge(recalcAct);
}

void SheetWindow::buildDataTools(Page *data) {
    auto *ioG = data->addGroup(tr("CSV"));
    auto *impAct = addTool(tr("Nhập CSV"), "xlCsv");
    auto *expAct = addTool(tr("Xuất CSV"), "xlCsv");
    connect(impAct, &QAction::triggered, this, [this] { importCsvDialog(); });
    connect(expAct, &QAction::triggered, this, [this] { exportCsvDialog(); });
    ioG->addLarge(impAct);
    ioG->addLarge(expAct);

    auto *sfG = data->addGroup(tr("Sắp xếp & Lọc"));
    auto *az = addTool(tr("Sắp xếp A→Z"), "xlSortAZ");
    auto *za = addTool(tr("Sắp xếp Z→A"), "xlSortZA");
    auto *flt = addTool(tr("Bộ lọc"), "xlFilter");
    connect(az, &QAction::triggered, this, [this] { sortSelection(true); });
    connect(za, &QAction::triggered, this, [this] { sortSelection(false); });
    connect(flt, &QAction::triggered, this, [this] { showFilterDialog(); });
    sfG->addLarge(az);
    sfG->addLarge(za);
    sfG->addLarge(flt);

    auto *toolsG = data->addGroup(tr("Công cụ dữ liệu"));
    auto *dedupe = addTool(tr("Xóa\ntrùng lặp"), "xlDedupe");
    connect(dedupe, &QAction::triggered, this, [this] { removeDuplicates(); });
    toolsG->addLarge(dedupe);
    auto *advSort = addTool(tr("Sắp xếp\nnâng cao"), "xlSortAZ");
    connect(advSort, &QAction::triggered, this, [this] { showAdvancedSortDialog(); });
    toolsG->addLarge(advSort);
}

void SheetWindow::buildReviewTools(Page *review) {
    auto *findG = review->addGroup(tr("Tìm kiếm"));
    auto *findAct = addTool(tr("Tìm &&\nThay thế"), "wordFind", QKeySequence::Replace);
    connect(findAct, &QAction::triggered, this, [this] { showFindReplaceDialog(); });
    findG->addLarge(findAct);

    auto *noteG = review->addGroup(tr("Ghi chú"));
    auto *commentAct = addTool(tr("Thêm / Sửa\nghi chú"), "xlComment");
    connect(commentAct, &QAction::triggered, this, [this] { showCommentDialog(); });
    noteG->addLarge(commentAct);

    auto *infoG = review->addGroup(tr("Thống kê"));
    auto *statAct = addTool(tr("Thống kê\ntrang"), "wordStats");
    connect(statAct, &QAction::triggered, this, [this] {
        const Sheet *s = currentSheet();
        if (!s) return;
        int filled = 0, formulas = 0, comments = 0;
        for (const auto &c : s->cells) {
            if (!c.raw.isEmpty()) ++filled;
            if (c.isFormula()) ++formulas;
            if (!c.comment.isEmpty()) ++comments;
        }
        QMessageBox::information(this, tr("Thống kê trang tính"),
            tr("Trang tính: %1\nSố ô có dữ liệu: %2\nSố công thức: %3\nSố ghi chú: %4\nSố vùng gộp: %5")
                .arg(s->name).arg(filled).arg(formulas).arg(comments).arg(s->merges.size()));
    });
    infoG->addLarge(statAct);
}

void SheetWindow::buildViewTools(Page *viewPage) {
    auto *showG = viewPage->addGroup(tr("Hiển thị"));
    auto *col = showG->addBlock();
    gridAction_ = addTool(tr("Đường lưới"), "xlGridlines"); gridAction_->setCheckable(true); gridAction_->setChecked(true);
    headAction_ = addTool(tr("Tiêu đề hàng/cột"), "xlHeadings"); headAction_->setCheckable(true); headAction_->setChecked(true);
    formulaBarToggleAction_ = addTool(tr("Thanh công thức"), "xlFx"); formulaBarToggleAction_->setCheckable(true); formulaBarToggleAction_->setChecked(true);
    connect(gridAction_, &QAction::toggled, this, [this](bool on) {
        if (syncingUi_) return;
        if (Sheet *s = currentSheet()) { s->showGridlines = on; view_->setShowGrid(on); markChanged(); }
    });
    connect(headAction_, &QAction::toggled, this, [this](bool on) {
        if (syncingUi_) return;
        if (Sheet *s = currentSheet()) {
            s->showHeadings = on;
            view_->horizontalHeader()->setVisible(on);
            view_->verticalHeader()->setVisible(on);
            markChanged();
        }
    });
    connect(formulaBarToggleAction_, &QAction::toggled, this, [this](bool on) {
        if (formulaBar_) formulaBar_->setVisible(on);
    });
    showG->addSmall(col, gridAction_, true);
    showG->addSmall(col, headAction_, true);
    showG->addSmall(col, formulaBarToggleAction_, true);

    auto *zoomG = viewPage->addGroup(tr("Thu phóng"));
    auto *z100 = addTool(tr("100%"), "xlZoom100");
    auto *zIn = addTool(tr("Phóng to"), "wordZoomIn");
    auto *zOut = addTool(tr("Thu nhỏ"), "wordZoomOut");
    connect(z100, &QAction::triggered, this, [this] { setZoomPercent(100); });
    connect(zIn, &QAction::triggered, this, [this] { setZoomPercent(zoomPercent_ + 15); });
    connect(zOut, &QAction::triggered, this, [this] { setZoomPercent(zoomPercent_ - 15); });
    zoomG->addLarge(z100);
    auto *zCol = zoomG->addBlock();
    zoomG->addSmall(zCol, zIn, true);
    zoomG->addSmall(zCol, zOut, true);

    auto *winG = viewPage->addGroup(tr("Cửa sổ & Giao diện"));
    auto *freeze = addTool(tr("Cố định\nkhung"), "xlFreeze");
    connect(freeze, &QAction::triggered, this, [this] { toggleFreezePanes(); });
    winG->addLarge(freeze);

    auto *darkAct = addTool(tr("Chế độ\ntối"), "wordDark");
    darkAct->setCheckable(true);
    connect(darkAct, &QAction::toggled, this, [this](bool on) { setDarkMode(on); });
    winG->addLarge(darkAct);
}

// ---------------------------------------------------------------------------
// Formatting & Feature implementations
// ---------------------------------------------------------------------------

void SheetWindow::setTextColorValue(const QColor &color) {
    if (color.isValid()) textColor_ = color;
    if (textColorAction_) textColorAction_->setIcon(excelIcon("wordColor", textColor_));
    modifySelectedFormat([&color](CellFormat &cf) { cf.textColor = color; });
}

void SheetWindow::setFillColorValue(const QColor &color) {
    if (color.isValid()) fillColor_ = color;
    if (fillColorAction_) fillColorAction_->setIcon(excelIcon("xlFill", fillColor_));
    modifySelectedFormat([&color](CellFormat &cf) { cf.bgColor = color; });
}

void SheetWindow::applyBorderPreset(const QString &preset) {
    Sheet *s = currentSheet();
    if (!s) return;
    const auto rng = selectedRange().normalized();
    for (int r = rng.r1; r <= rng.r2; ++r) {
        for (int c = rng.c1; c <= rng.c2; ++c) {
            Cell &cell = s->ensureCell(r, c);
            auto &b = cell.format.borders;
            if (preset == "none") b = {};
            else if (preset == "all") b = {true, true, true, true, QColor(Qt::black), 1};
            else if (preset == "outer") {
                b.top = b.top || (r == rng.r1);
                b.bottom = b.bottom || (r == rng.r2);
                b.left = b.left || (c == rng.c1);
                b.right = b.right || (c == rng.c2);
                b.color = QColor(Qt::black); b.width = 1;
            } else if (preset == "thick") {
                if (r == rng.r1) { b.top = true; b.width = 2; }
                if (r == rng.r2) { b.bottom = true; b.width = 2; }
                if (c == rng.c1) { b.left = true; b.width = 2; }
                if (c == rng.c2) { b.right = true; b.width = 2; }
                b.color = QColor(Qt::black);
            } else if (preset == "top" && r == rng.r1) b.top = true;
            else if (preset == "bottom" && r == rng.r2) b.bottom = true;
            else if (preset == "left" && c == rng.c1) b.left = true;
            else if (preset == "right" && c == rng.c2) b.right = true;
            s->pruneCell(r, c);
        }
    }
    model_->refreshRange(rng);
    markChanged();
}

void SheetWindow::toggleMergeSelection() {
    Sheet *s = currentSheet();
    if (!s) return;
    const auto rng = selectedRange().normalized();
    if (rng.r1 == rng.r2 && rng.c1 == rng.c2) return;

    // If an identical merge already exists, unmerge it
    for (int i = 0; i < s->merges.size(); ++i) {
        if (s->merges[i].normalized() == rng) {
            s->merges.removeAt(i);
            applyMergesToView();
            markChanged();
            return;
        }
    }
    // Remove overlapping merges
    for (int i = s->merges.size() - 1; i >= 0; --i) {
        if (s->merges[i].intersects(rng)) s->merges.removeAt(i);
    }
    s->merges.append(rng);
    s->ensureCell(rng.r1, rng.c1).format.hAlign = HAlign::Center;
    applyMergesToView();
    model_->refreshRange(rng);
    markChanged();
}

void SheetWindow::applyNumberFormat(NumberFormat nf) {
    modifySelectedFormat([nf](CellFormat &cf) { cf.numFormat = nf; });
}

void SheetWindow::adjustDecimals(int delta) {
    modifySelectedFormat([delta](CellFormat &cf) {
        if (cf.numFormat == NumberFormat::General) cf.numFormat = NumberFormat::Number;
        cf.decimals = std::clamp(cf.decimals + delta, 0, 10);
    });
}

void SheetWindow::insertAutoSum(const QString &funcName) {
    Sheet *s = currentSheet();
    if (!s) return;
    const auto rng = selectedRange().normalized();
    if (rng.r1 != rng.r2 || rng.c1 != rng.c2) {
        // Put formula below the selected range
        const int targetR = std::min(rng.r2 + 1, s->rowCount - 1);
        const QString formula = QStringLiteral("=%1(%2)").arg(funcName, rangeAddress(rng));
        model_->setData(model_->index(targetR, rng.c1), formula, Qt::EditRole);
        view_->setCurrentIndex(model_->index(targetR, rng.c1));
        return;
    }
    // Single cell: look upward for contiguous numbers
    const int r = rng.r1, c = rng.c1;
    int top = r - 1;
    while (top >= 0) {
        const Cell *cell = s->findCell(top, c);
        if (!cell || cell->raw.isEmpty() || (cell->value.metaType().id() != QMetaType::Double && cell->value.metaType().id() != QMetaType::Int))
            break;
        --top;
    }
    if (top < r - 1) {
        const QString formula = QStringLiteral("=%1(%2)").arg(funcName, rangeAddress({top + 1, c, r - 1, c}));
        model_->setData(model_->index(r, c), formula, Qt::EditRole);
    } else {
        formulaEdit_->setText(QStringLiteral("=%1()").arg(funcName));
        formulaEdit_->setFocus();
        formulaEdit_->setCursorPosition(formulaEdit_->text().size() - 1);
    }
}

void SheetWindow::showInsertFunctionDialog() {
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Chèn hàm (fx)"));
    dlg.resize(520, 420);
    auto *lay = new QVBoxLayout(&dlg);
    auto *search = new QLineEdit(&dlg);
    search->setPlaceholderText(tr("Tìm hàm (vd: SUM, IF, VLOOKUP)..."));
    lay->addWidget(search);

    auto *list = new QListWidget(&dlg);
    const auto &funcs = builtinFunctions();
    auto populate = [&](const QString &filter) {
        list->clear();
        for (const auto &f : funcs) {
            if (!filter.isEmpty() && !f.name.contains(filter, Qt::CaseInsensitive) && !f.description.contains(filter, Qt::CaseInsensitive))
                continue;
            auto *item = new QListWidgetItem(QStringLiteral("%1  —  %2").arg(f.name, f.category), list);
            item->setData(Qt::UserRole, f.name);
        }
        if (list->count() > 0) list->setCurrentRow(0);
    };
    populate({});
    lay->addWidget(list, 1);

    auto *info = new QLabel(&dlg);
    info->setWordWrap(true);
    lay->addWidget(info);
    connect(list, &QListWidget::currentItemChanged, &dlg, [&](QListWidgetItem *cur) {
        if (!cur) { info->clear(); return; }
        const QString name = cur->data(Qt::UserRole).toString();
        for (const auto &f : funcs) {
            if (f.name == name) {
                info->setText(QStringLiteral("<b>%1</b><br>%2").arg(f.signature, f.description));
                break;
            }
        }
    });
    connect(search, &QLineEdit::textChanged, &dlg, populate);
    auto *btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(list, &QListWidget::itemDoubleClicked, &dlg, &QDialog::accept);
    lay->addWidget(btns);

    if (dlg.exec() == QDialog::Accepted && list->currentItem()) {
        const QString name = list->currentItem()->data(Qt::UserRole).toString();
        formulaEdit_->setText(QStringLiteral("=%1()").arg(name));
        formulaEdit_->setFocus();
        formulaEdit_->setCursorPosition(formulaEdit_->text().size() - 1);
    }
}

void SheetWindow::clearSelection(const QString &mode) {
    Sheet *s = currentSheet();
    if (!s) return;
    const auto rng = selectedRange().normalized();
    for (int r = rng.r1; r <= rng.r2; ++r) {
        for (int c = rng.c1; c <= rng.c2; ++c) {
            Cell *cell = s->findCell(r, c);
            if (!cell) continue;
            if (mode == "contents" || mode == "all") { cell->raw.clear(); cell->value = QVariant(); cell->error.clear(); }
            if (mode == "formats" || mode == "all") cell->format = CellFormat{};
            if (mode == "comments" || mode == "all") cell->comment.clear();
            s->pruneCell(r, c);
        }
    }
    recalculateAndRefresh();
    markChanged();
}

void SheetWindow::sortSelection(bool ascending) {
    Sheet *s = currentSheet();
    if (!s) return;
    const auto rng = selectedRange().normalized();
    if (rng.r1 == rng.r2) return;
    const int keyCol = view_->currentIndex().isValid() ? view_->currentIndex().column() : rng.c1;
    const int width = rng.c2 - rng.c1 + 1;
    QList<QList<Cell>> rows;
    for (int r = rng.r1; r <= rng.r2; ++r) {
        QList<Cell> row;
        for (int c = rng.c1; c <= rng.c2; ++c) {
            const Cell *cell = s->findCell(r, c);
            row.append(cell ? *cell : Cell{});
        }
        rows.append(row);
    }
    const int k = std::clamp(keyCol - rng.c1, 0, width - 1);
    std::stable_sort(rows.begin(), rows.end(), [ascending, k](const QList<Cell> &a, const QList<Cell> &b) {
        const auto &va = a[k].value;
        const auto &vb = b[k].value;
        const bool na = va.metaType().id() == QMetaType::Double || va.metaType().id() == QMetaType::Int;
        const bool nb = vb.metaType().id() == QMetaType::Double || vb.metaType().id() == QMetaType::Int;
        if (na && nb) return ascending ? va.toDouble() < vb.toDouble() : va.toDouble() > vb.toDouble();
        const int cmp = formatCellValue(a[k]).compare(formatCellValue(b[k]), Qt::CaseInsensitive);
        return ascending ? cmp < 0 : cmp > 0;
    });
    for (int i = 0; i < rows.size(); ++i) {
        for (int j = 0; j < width; ++j) {
            const int r = rng.r1 + i, c = rng.c1 + j;
            if (rows[i][j].isEmpty()) s->cells.remove({r, c});
            else s->cells[{r, c}] = rows[i][j];
        }
    }
    recalculateAndRefresh();
    markChanged();
}

void SheetWindow::showAdvancedSortDialog() {
    const auto rng = selectedRange().normalized();
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Sắp xếp nâng cao"));
    auto *lay = new QFormLayout(&dlg);
    auto *colBox = new QComboBox(&dlg);
    for (int c = rng.c1; c <= rng.c2; ++c) colBox->addItem(tr("Cột %1").arg(colToName(c)), c);
    auto *orderBox = new QComboBox(&dlg);
    orderBox->addItems({tr("Tăng dần (A → Z / 0 → 9)"), tr("Giảm dần (Z → A / 9 → 0)")});
    lay->addRow(tr("Sắp xếp theo:"), colBox);
    lay->addRow(tr("Thứ tự:"), orderBox);
    auto *btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addRow(btns);
    if (dlg.exec() == QDialog::Accepted) {
        view_->setCurrentIndex(model_->index(rng.r1, colBox->currentData().toInt()));
        sortSelection(orderBox->currentIndex() == 0);
    }
}

void SheetWindow::showFilterDialog() {
    Sheet *s = currentSheet();
    if (!s) return;
    const auto rng = selectedRange().normalized();
    bool ok = false;
    const QString term = QInputDialog::getText(this, tr("Lọc hàng"),
        tr("Hiển thị các hàng chứa văn bản (để trống để bỏ lọc):"), QLineEdit::Normal, {}, &ok);
    if (!ok) return;
    const int filterCol = view_->currentIndex().isValid() ? view_->currentIndex().column() : rng.c1;
    for (int r = 0; r < s->rowCount; ++r) {
        if (term.isEmpty()) {
            view_->setRowHidden(r, false);
        } else {
            const Cell *cell = s->findCell(r, filterCol);
            const QString val = cell ? formatCellValue(*cell) : QString();
            view_->setRowHidden(r, !val.contains(term, Qt::CaseInsensitive));
        }
    }
}

void SheetWindow::removeDuplicates() {
    Sheet *s = currentSheet();
    if (!s) return;
    const auto rng = selectedRange().normalized();
    if (rng.r1 == rng.r2) return;
    QSet<QString> seen;
    int removed = 0;
    QList<QList<Cell>> kept;
    for (int r = rng.r1; r <= rng.r2; ++r) {
        QStringList keyParts;
        QList<Cell> row;
        for (int c = rng.c1; c <= rng.c2; ++c) {
            const Cell *cell = s->findCell(r, c);
            keyParts << (cell ? formatCellValue(*cell) : QString());
            row.append(cell ? *cell : Cell{});
        }
        const QString key = keyParts.join(QChar('\x1f'));
        if (seen.contains(key)) { ++removed; continue; }
        seen.insert(key);
        kept.append(row);
    }
    for (int r = rng.r1; r <= rng.r2; ++r)
        for (int c = rng.c1; c <= rng.c2; ++c)
            s->cells.remove({r, c});
    for (int i = 0; i < kept.size(); ++i)
        for (int j = 0; j < kept[i].size(); ++j)
            if (!kept[i][j].isEmpty()) s->cells[{rng.r1 + i, rng.c1 + j}] = kept[i][j];
    recalculateAndRefresh();
    markChanged();
    QMessageBox::information(this, tr("Xóa trùng lặp"), tr("Đã xóa %1 hàng trùng lặp.").arg(removed));
}

void SheetWindow::showFindReplaceDialog() {
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Tìm và Thay thế"));
    dlg.resize(400, 180);
    auto *lay = new QFormLayout(&dlg);
    auto *findEdit = new QLineEdit(&dlg);
    auto *repEdit = new QLineEdit(&dlg);
    auto *caseChk = new QCheckBox(tr("Phân biệt hoa/thường"), &dlg);
    lay->addRow(tr("Tìm:"), findEdit);
    lay->addRow(tr("Thay bằng:"), repEdit);
    lay->addRow(QString(), caseChk);
    auto *btnRow = new QHBoxLayout;
    auto *findBtn = new QPushButton(tr("Tìm tiếp"), &dlg);
    auto *repAllBtn = new QPushButton(tr("Thay thế tất cả"), &dlg);
    auto *closeBtn = new QPushButton(tr("Đóng"), &dlg);
    btnRow->addWidget(findBtn); btnRow->addWidget(repAllBtn); btnRow->addWidget(closeBtn);
    lay->addRow(btnRow);

    connect(findBtn, &QPushButton::clicked, &dlg, [&] {
        Sheet *s = currentSheet();
        const QString needle = findEdit->text();
        if (!s || needle.isEmpty()) return;
        const auto cs = caseChk->isChecked() ? Qt::CaseSensitive : Qt::CaseInsensitive;
        const auto cur = view_->currentIndex();
        const int startR = cur.isValid() ? cur.row() : 0;
        const int startC = cur.isValid() ? cur.column() + 1 : 0;
        for (int pass = 0; pass < 2; ++pass) {
            for (int r = (pass == 0 ? startR : 0); r < s->rowCount; ++r) {
                const int cBegin = (pass == 0 && r == startR) ? startC : 0;
                for (int c = cBegin; c < s->colCount; ++c) {
                    const Cell *cell = s->findCell(r, c);
                    if (cell && cell->raw.contains(needle, cs)) {
                        view_->setCurrentIndex(model_->index(r, c));
                        view_->scrollTo(model_->index(r, c));
                        return;
                    }
                }
            }
        }
        QMessageBox::information(&dlg, tr("Tìm kiếm"), tr("Không tìm thấy \"%1\".").arg(needle));
    });
    connect(repAllBtn, &QPushButton::clicked, &dlg, [&] {
        Sheet *s = currentSheet();
        const QString needle = findEdit->text();
        if (!s || needle.isEmpty()) return;
        const auto cs = caseChk->isChecked() ? Qt::CaseSensitive : Qt::CaseInsensitive;
        int count = 0;
        for (auto &cell : s->cells) {
            if (cell.raw.contains(needle, cs)) {
                cell.raw.replace(needle, repEdit->text(), cs);
                ++count;
            }
        }
        if (count > 0) { recalculateAndRefresh(); markChanged(); }
        QMessageBox::information(&dlg, tr("Thay thế"), tr("Đã thay thế %1 ô.").arg(count));
    });
    connect(closeBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
    dlg.exec();
}

void SheetWindow::showChartDialog() {
    Sheet *s = currentSheet();
    if (!s) return;
    const auto rng = selectedRange().normalized();
    QStringList labels;
    QList<double> values;
    const bool twoCols = (rng.c2 > rng.c1);
    for (int r = rng.r1; r <= rng.r2; ++r) {
        const Cell *vc = s->findCell(r, twoCols ? rng.c1 + 1 : rng.c1);
        if (!vc || vc->raw.isEmpty()) continue;
        if (vc->value.metaType().id() != QMetaType::Double && vc->value.metaType().id() != QMetaType::Int) continue;
        const Cell *lc = twoCols ? s->findCell(r, rng.c1) : nullptr;
        labels << (lc ? formatCellValue(*lc) : cellAddress(r, rng.c1));
        values << vc->value.toDouble();
    }

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Xem trước biểu đồ"));
    dlg.resize(540, 380);
    auto *lay = new QVBoxLayout(&dlg);
    auto *typeRow = new QHBoxLayout;
    auto *barR = new QRadioButton(tr("Cột"), &dlg); barR->setChecked(true);
    auto *lineR = new QRadioButton(tr("Đường"), &dlg);
    auto *pieR = new QRadioButton(tr("Tròn"), &dlg);
    typeRow->addWidget(barR); typeRow->addWidget(lineR); typeRow->addWidget(pieR); typeRow->addStretch();
    lay->addLayout(typeRow);
    auto *preview = new ChartPreviewWidget(labels, values, ChartPreviewWidget::Bar, &dlg);
    lay->addWidget(preview, 1);
    connect(barR, &QRadioButton::toggled, preview, [preview](bool on) { if (on) preview->setKind(ChartPreviewWidget::Bar); });
    connect(lineR, &QRadioButton::toggled, preview, [preview](bool on) { if (on) preview->setKind(ChartPreviewWidget::Line); });
    connect(pieR, &QRadioButton::toggled, preview, [preview](bool on) { if (on) preview->setKind(ChartPreviewWidget::Pie); });
    auto *close = new QPushButton(tr("Đóng"), &dlg);
    connect(close, &QPushButton::clicked, &dlg, &QDialog::accept);
    lay->addWidget(close, 0, Qt::AlignRight);
    dlg.exec();
}

void SheetWindow::showCommentDialog() {
    Sheet *s = currentSheet();
    const auto cur = view_->currentIndex();
    if (!s || !cur.isValid()) return;
    Cell *existing = s->findCell(cur.row(), cur.column());
    bool ok = false;
    const QString text = QInputDialog::getMultiLineText(
        this, tr("Ghi chú ô %1").arg(cellAddress(cur.row(), cur.column())),
        tr("Nội dung ghi chú (để trống để xóa):"),
        existing ? existing->comment : QString(), &ok);
    if (!ok) return;
    Cell &cell = s->ensureCell(cur.row(), cur.column());
    cell.comment = text.trimmed();
    s->pruneCell(cur.row(), cur.column());
    model_->notifyCellChanged(cur.row(), cur.column());
    markChanged();
}

void SheetWindow::showConditionalFormatDialog() {
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Định dạng có điều kiện"));
    auto *lay = new QFormLayout(&dlg);
    auto *opBox = new QComboBox(&dlg);
    opBox->addItems({tr("Lớn hơn (>)"), tr("Nhỏ hơn (<)"), tr("Bằng (=)"), tr("Khác (<>)")});
    auto *valSpin = new QDoubleSpinBox(&dlg);
    valSpin->setRange(-1e12, 1e12);
    auto *colorBtn = new QPushButton(tr("Chọn màu tô…"), &dlg);
    QColor chosen("#c6efce");
    connect(colorBtn, &QPushButton::clicked, &dlg, [&] {
        const QColor c = QColorDialog::getColor(chosen, &dlg);
        if (c.isValid()) chosen = c;
    });
    lay->addRow(tr("Điều kiện:"), opBox);
    lay->addRow(tr("Giá trị:"), valSpin);
    lay->addRow(tr("Màu nền:"), colorBtn);
    auto *btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addRow(btns);

    if (dlg.exec() != QDialog::Accepted) return;
    const int op = opBox->currentIndex();
    const double target = valSpin->value();
    forEachSelectedCell([&](int, int, Cell &cell) {
        if (cell.value.metaType().id() != QMetaType::Double && cell.value.metaType().id() != QMetaType::Int) return;
        const double v = cell.value.toDouble();
        bool match = false;
        if (op == 0) match = v > target;
        else if (op == 1) match = v < target;
        else if (op == 2) match = std::abs(v - target) < 1e-9;
        else match = std::abs(v - target) >= 1e-9;
        if (match) cell.format.bgColor = chosen;
    });
    model_->refreshRange(selectedRange());
    markChanged();
}

void SheetWindow::showFormatCellsDialog() {
    const auto cur = view_->currentIndex();
    const Sheet *s = currentSheet();
    const Cell *existing = (s && cur.isValid()) ? s->findCell(cur.row(), cur.column()) : nullptr;
    CellFormat f = existing ? existing->format : CellFormat{};

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Định dạng ô"));
    auto *lay = new QFormLayout(&dlg);
    auto *nfBox = new QComboBox(&dlg);
    nfBox->addItems({tr("Chung"), tr("Số"), tr("Tiền tệ"), tr("Phần trăm"), tr("Ngày"), tr("Văn bản")});
    nfBox->setCurrentIndex(int(f.numFormat));
    auto *decSpin = new QSpinBox(&dlg); decSpin->setRange(0, 10); decSpin->setValue(f.decimals);
    auto *thChk = new QCheckBox(tr("Dùng dấu phân cách hàng nghìn"), &dlg); thChk->setChecked(f.useThousands);
    auto *curEdit = new QLineEdit(f.currencySymbol, &dlg);
    auto *fsSpin = new QSpinBox(&dlg); fsSpin->setRange(6, 72); fsSpin->setValue(f.fontSize);
    auto *wrapChk = new QCheckBox(tr("Tự động xuống dòng trong ô"), &dlg); wrapChk->setChecked(f.wrapText);
    lay->addRow(tr("Định dạng số:"), nfBox);
    lay->addRow(tr("Số chữ số thập phân:"), decSpin);
    lay->addRow(QString(), thChk);
    lay->addRow(tr("Ký hiệu tiền tệ:"), curEdit);
    lay->addRow(tr("Cỡ chữ:"), fsSpin);
    lay->addRow(QString(), wrapChk);
    auto *btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addRow(btns);

    if (dlg.exec() == QDialog::Accepted) {
        modifySelectedFormat([&](CellFormat &cf) {
            cf.numFormat = static_cast<NumberFormat>(nfBox->currentIndex());
            cf.decimals = decSpin->value();
            cf.useThousands = thChk->isChecked();
            cf.currencySymbol = curEdit->text();
            cf.fontSize = fsSpin->value();
            cf.wrapText = wrapChk->isChecked();
        });
    }
}

void SheetWindow::showPageSetupDialog() {
    Sheet *s = currentSheet();
    if (!s) return;
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Thiết lập trang"));
    auto *lay = new QFormLayout(&dlg);
    auto *paperBox = new QComboBox(&dlg);
    paperBox->addItems({"A4", "A3", "Letter", "Legal"});
    paperBox->setCurrentText(s->pageSettings.paperSize);
    auto *orientBox = new QComboBox(&dlg);
    orientBox->addItems({tr("Dọc (Portrait)"), tr("Ngang (Landscape)")});
    orientBox->setCurrentIndex(s->pageSettings.landscape ? 1 : 0);
    auto *marginSpin = new QSpinBox(&dlg);
    marginSpin->setRange(0, 50);
    marginSpin->setValue(s->pageSettings.marginMm);
    auto *gridChk = new QCheckBox(tr("In kèm đường lưới"), &dlg);
    gridChk->setChecked(s->pageSettings.showGridlinesOnPrint);
    lay->addRow(tr("Khổ giấy:"), paperBox);
    lay->addRow(tr("Hướng giấy:"), orientBox);
    lay->addRow(tr("Lề (mm):"), marginSpin);
    lay->addRow(QString(), gridChk);
    auto *btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addRow(btns);
    if (dlg.exec() == QDialog::Accepted) {
        s->pageSettings.paperSize = paperBox->currentText();
        s->pageSettings.landscape = orientBox->currentIndex() == 1;
        s->pageSettings.marginMm = marginSpin->value();
        s->pageSettings.showGridlinesOnPrint = gridChk->isChecked();
        markChanged();
    }
}

void SheetWindow::insertRowAtSelection() {
    Sheet *s = currentSheet();
    if (!s) return;
    const int at = selectedRange().normalized().r1;
    QHash<CellPos, Cell> next;
    for (auto it = s->cells.cbegin(); it != s->cells.cend(); ++it) {
        CellPos p = it.key();
        if (p.row >= at) ++p.row;
        next[p] = it.value();
    }
    s->cells = std::move(next);
    ++s->rowCount;
    recalculateAndRefresh();
    markChanged();
}

void SheetWindow::deleteRowAtSelection() {
    Sheet *s = currentSheet();
    if (!s) return;
    const int at = selectedRange().normalized().r1;
    QHash<CellPos, Cell> next;
    for (auto it = s->cells.cbegin(); it != s->cells.cend(); ++it) {
        CellPos p = it.key();
        if (p.row == at) continue;
        if (p.row > at) --p.row;
        next[p] = it.value();
    }
    s->cells = std::move(next);
    s->rowCount = std::max(kDefaultRows, s->rowCount - 1);
    recalculateAndRefresh();
    markChanged();
}

void SheetWindow::insertColAtSelection() {
    Sheet *s = currentSheet();
    if (!s) return;
    const int at = selectedRange().normalized().c1;
    QHash<CellPos, Cell> next;
    for (auto it = s->cells.cbegin(); it != s->cells.cend(); ++it) {
        CellPos p = it.key();
        if (p.col >= at) ++p.col;
        next[p] = it.value();
    }
    s->cells = std::move(next);
    ++s->colCount;
    recalculateAndRefresh();
    markChanged();
}

void SheetWindow::deleteColAtSelection() {
    Sheet *s = currentSheet();
    if (!s) return;
    const int at = selectedRange().normalized().c1;
    QHash<CellPos, Cell> next;
    for (auto it = s->cells.cbegin(); it != s->cells.cend(); ++it) {
        CellPos p = it.key();
        if (p.col == at) continue;
        if (p.col > at) --p.col;
        next[p] = it.value();
    }
    s->cells = std::move(next);
    s->colCount = std::max(kDefaultCols, s->colCount - 1);
    recalculateAndRefresh();
    markChanged();
}

void SheetWindow::toggleFreezePanes() {
    Sheet *s = currentSheet();
    if (!s) return;
    const auto cur = view_->currentIndex();
    if (s->freezeRows > 0 || s->freezeCols > 0) {
        s->freezeRows = 0; s->freezeCols = 0;
        statusMode_->setText(tr("Đã bỏ cố định khung"));
    } else if (cur.isValid()) {
        s->freezeRows = cur.row(); s->freezeCols = cur.column();
        statusMode_->setText(tr("Đã đánh dấu cố định tại %1").arg(cellAddress(cur.row(), cur.column())));
    }
    markChanged();
}

void SheetWindow::setZoomPercent(int percent) {
    zoomPercent_ = std::clamp(percent, 50, 200);
    if (zoomSlider_ && zoomSlider_->value() != zoomPercent_) {
        const QSignalBlocker b(zoomSlider_);
        zoomSlider_->setValue(zoomPercent_);
    }
    if (zoomLabel_) zoomLabel_->setText(QString::number(zoomPercent_) + QLatin1Char('%'));
    QFont f = view_->font();
    f.setPointSizeF(10.0 * zoomPercent_ / 100.0);
    view_->setFont(f);
    applyColRowSizesToView();
}

void SheetWindow::setDarkMode(bool on) {
    darkMode_ = on;
    if (auto *darkAct = findChild<QAction *>(QStringLiteral("wordDark"))) {
        if (darkAct->isChecked() != on) {
            QSignalBlocker b(darkAct);
            darkAct->setChecked(on);
        }
    }
    applyExcelTheme();
}

void SheetWindow::copySelection() {
    const Sheet *s = currentSheet();
    if (!s) return;
    const auto rng = selectedRange().normalized();
    QStringList lines;
    for (int r = rng.r1; r <= rng.r2; ++r) {
        QStringList cols;
        for (int c = rng.c1; c <= rng.c2; ++c) {
            const Cell *cell = s->findCell(r, c);
            cols << (cell ? cell->raw : QString());
        }
        lines << cols.join(QLatin1Char('\t'));
    }
    QApplication::clipboard()->setText(lines.join(QLatin1Char('\n')));
}

void SheetWindow::cutSelection() {
    copySelection();
    clearSelection(QStringLiteral("contents"));
}

void SheetWindow::pasteSelection() {
    const QString text = QApplication::clipboard()->text();
    if (text.isEmpty()) return;
    const auto cur = view_->currentIndex();
    const int baseR = cur.isValid() ? cur.row() : 0;
    const int baseC = cur.isValid() ? cur.column() : 0;
    Sheet *s = currentSheet();
    if (!s) return;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (int i = 0; i < lines.size(); ++i) {
        QString line = lines[i];
        if (line.endsWith(QLatin1Char('\r'))) line.chop(1);
        const QStringList cols = line.split(QLatin1Char('\t'));
        for (int j = 0; j < cols.size(); ++j) {
            const int r = baseR + i, c = baseC + j;
            if (r >= kMaxRows || c >= kMaxCols) continue;
            s->rowCount = std::max(s->rowCount, r + 1);
            s->colCount = std::max(s->colCount, c + 1);
            Cell &cell = s->ensureCell(r, c);
            cell.raw = cols[j];
            cell.value = parseLiteralValue(cell.raw);
            s->pruneCell(r, c);
        }
    }
    recalculateAndRefresh();
    markChanged();
}

void SheetWindow::applyFormatPainter() {
    if (!painterFormat_.has_value()) return;
    const CellFormat fmt = *painterFormat_;
    painterFormat_.reset();
    if (painterAction_) painterAction_->setChecked(false);
    modifySelectedFormat([&fmt](CellFormat &cf) { cf = fmt; });
}

static QString sheetToHtml(const Sheet &s) {
    int lastRow = 0, lastCol = 0;
    for (auto it = s.cells.cbegin(); it != s.cells.cend(); ++it) {
        if (it->raw.isEmpty()) continue;
        lastRow = std::max(lastRow, it.key().row + 1);
        lastCol = std::max(lastCol, it.key().col + 1);
    }
    QString html = QStringLiteral("<html><body><h3>%1</h3><table border='1' cellspacing='0' cellpadding='4' style='border-collapse:collapse;font-family:sans-serif;font-size:10pt;'>")
        .arg(s.name.toHtmlEscaped());
    for (int r = 0; r < lastRow; ++r) {
        html += QStringLiteral("<tr>");
        for (int c = 0; c < lastCol; ++c) {
            const Cell *cell = s.findCell(r, c);
            const QString txt = cell ? formatCellValue(*cell).toHtmlEscaped() : QString();
            QString style;
            if (cell) {
                if (cell->format.bold) style += "font-weight:bold;";
                if (cell->format.italic) style += "font-style:italic;";
                if (cell->format.bgColor.isValid()) style += QStringLiteral("background:%1;").arg(cell->format.bgColor.name());
                if (cell->format.textColor.isValid()) style += QStringLiteral("color:%1;").arg(cell->format.textColor.name());
            }
            html += QStringLiteral("<td style='%1'>%2</td>").arg(style, txt);
        }
        html += QStringLiteral("</tr>");
    }
    html += QStringLiteral("</table></body></html>");
    return html;
}

void SheetWindow::printSheet() {
    const Sheet *s = currentSheet();
    if (!s) return;
    QPrinter printer(QPrinter::HighResolution);
    if (s->pageSettings.landscape) printer.setPageOrientation(QPageLayout::Landscape);
    QPrintDialog dlg(&printer, this);
    if (dlg.exec() != QDialog::Accepted) return;
    QTextDocument doc;
    doc.setHtml(sheetToHtml(*s));
    doc.print(&printer);
}

void SheetWindow::exportPdf() {
    const Sheet *s = currentSheet();
    if (!s) return;
    const QString path = QFileDialog::getSaveFileName(this, tr("Xuất PDF"), s->name + QStringLiteral(".pdf"), tr("PDF (*.pdf)"));
    if (path.isEmpty()) return;
    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(path);
    if (s->pageSettings.landscape) printer.setPageOrientation(QPageLayout::Landscape);
    QTextDocument doc;
    doc.setHtml(sheetToHtml(*s));
    doc.print(&printer);
    statusMode_->setText(tr("Đã xuất PDF: %1").arg(QFileInfo(path).fileName()));
}

void SheetWindow::importCsvDialog() {
    const QString path = QFileDialog::getOpenFileName(this, tr("Nhập CSV"), {}, tr("CSV (*.csv)"));
    if (path.isEmpty()) return;
    QByteArray data; QString err;
    if (!Simhi::readFile(path, data, err)) { QMessageBox::warning(this, tr("Lỗi"), err); return; }
    Sheet s;
    s.name = QFileInfo(path).baseName();
    if (!importCsvToSheet(data, s, err)) { QMessageBox::warning(this, tr("Lỗi nhập CSV"), err); return; }
    sheets_.append(s);
    rebuildSheetTabs();
    switchSheet(int(sheets_.size()) - 1);
    markChanged();
}

void SheetWindow::exportCsvDialog() {
    exportAsFormat(QStringLiteral("csv"));
}

void SheetWindow::exportAsFormat(const QString &ext) {
    const Sheet *s = currentSheet();
    if (!s) return;
    QString filter;
    if (ext == "xlsx") filter = tr("Excel Workbook (*.xlsx)");
    else if (ext == "csv") filter = tr("CSV UTF-8 (*.csv)");
    else if (ext == "ods") filter = tr("OpenDocument Spreadsheet (*.ods)");
    else if (ext == "xls") filter = tr("Excel 97-2003 (*.xls)");
    else if (ext == "tsv") filter = tr("TSV UTF-8 (*.tsv)");
    else filter = tr("Bảng tính Simhi (*.simhiexcel)");

    QString path = QFileDialog::getSaveFileName(this, tr("Xuất %1").arg(ext.toUpper()),
                                                s->name + QLatin1Char('.') + ext, filter);
    if (path.isEmpty()) return;
    if (QFileInfo(path).suffix().isEmpty()) path += QLatin1Char('.') + ext;
    QString err;
    if (!saveDocument(path, err))
        QMessageBox::warning(this, tr("Lỗi xuất tệp"), err);
    else
        statusMode_->setText(tr("Đã xuất %1: %2").arg(ext.toUpper(), QFileInfo(path).fileName()));
}

void SheetWindow::newWorkbook() {
    if (!confirmDiscard()) return;
    Sheet s;
    s.name = QStringLiteral("Sheet1");
    sheets_ = {s};
    activeSheet_ = 0;
    undoStack_->clear();
    rebuildSheetTabs();
    switchSheet(0);
    resetToUntitled();
}

// ---------------------------------------------------------------------------
// Sheet tab operations
// ---------------------------------------------------------------------------

void SheetWindow::rebuildSheetTabs() {
    if (!sheetTabs_) return;
    syncingUi_ = true;
    while (sheetTabs_->count() > 0) sheetTabs_->removeTab(0);
    for (const auto &s : sheets_) {
        const int idx = sheetTabs_->addTab(s.name);
        if (s.tabColor.isValid()) sheetTabs_->setTabTextColor(idx, s.tabColor);
    }
    sheetTabs_->setCurrentIndex(std::clamp(activeSheet_, 0, std::max(0, sheetTabs_->count() - 1)));
    syncingUi_ = false;
}

void SheetWindow::switchSheet(int index) {
    if (index < 0 || index >= sheets_.size()) return;
    activeSheet_ = index;
    syncingUi_ = true;
    if (sheetTabs_) sheetTabs_->setCurrentIndex(index);
    syncingUi_ = false;
    model_->setActiveSheet(index);
    applyMergesToView();
    applyColRowSizesToView();
    view_->setCurrentIndex(model_->index(0, 0));
    syncFormulaBar();
    syncFormatControls();
    updateStatusStats();
}

void SheetWindow::addSheet(const QString &name) {
    QString n = name;
    if (n.isEmpty()) {
        int num = int(sheets_.size()) + 1;
        while (true) {
            n = QStringLiteral("Sheet%1").arg(num++);
            bool exists = false;
            for (const auto &s : sheets_) if (s.name == n) { exists = true; break; }
            if (!exists) break;
        }
    }
    Sheet s;
    s.name = n;
    sheets_.append(s);
    rebuildSheetTabs();
    switchSheet(int(sheets_.size()) - 1);
    markChanged();
}

void SheetWindow::renameSheet(int index) {
    if (index < 0 || index >= sheets_.size()) return;
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Đổi tên trang tính"), tr("Tên mới:"), QLineEdit::Normal, sheets_[index].name, &ok).trimmed();
    if (!ok || name.isEmpty()) return;
    sheets_[index].name = name;
    rebuildSheetTabs();
    recalculateAndRefresh();
    markChanged();
}

void SheetWindow::duplicateSheet(int index) {
    if (index < 0 || index >= sheets_.size()) return;
    Sheet copy = sheets_[index];
    copy.name = copy.name + tr(" (bản sao)");
    sheets_.insert(index + 1, copy);
    rebuildSheetTabs();
    switchSheet(index + 1);
    markChanged();
}

void SheetWindow::deleteSheet(int index) {
    if (sheets_.size() <= 1) {
        QMessageBox::information(this, tr("Xóa trang tính"), tr("Sổ làm việc phải có ít nhất một trang tính."));
        return;
    }
    if (index < 0 || index >= sheets_.size()) return;
    sheets_.removeAt(index);
    activeSheet_ = std::clamp(activeSheet_, 0, int(sheets_.size()) - 1);
    rebuildSheetTabs();
    switchSheet(activeSheet_);
    markChanged();
}

void SheetWindow::showSheetTabMenu(const QPoint &pos) {
    const int idx = sheetTabs_->tabAt(pos);
    if (idx < 0) return;
    QMenu menu(this);
    connect(menu.addAction(tr("Đổi tên")), &QAction::triggered, this, [this, idx] { renameSheet(idx); });
    connect(menu.addAction(tr("Nhân bản")), &QAction::triggered, this, [this, idx] { duplicateSheet(idx); });
    connect(menu.addAction(tr("Thêm trang mới")), &QAction::triggered, this, [this] { addSheet(); });
    menu.addSeparator();
    connect(menu.addAction(tr("Màu tab…")), &QAction::triggered, this, [this, idx] {
        const QColor c = QColorDialog::getColor(sheets_[idx].tabColor, this);
        if (c.isValid()) { sheets_[idx].tabColor = c; rebuildSheetTabs(); markChanged(); }
    });
    auto *delAct = menu.addAction(tr("Xóa trang"));
    delAct->setEnabled(sheets_.size() > 1);
    connect(delAct, &QAction::triggered, this, [this, idx] { deleteSheet(idx); });
    menu.exec(sheetTabs_->mapToGlobal(pos));
}

void SheetWindow::applyExcelTemplate(const QString &kind) {
    if (!confirmDiscard()) return;
    Sheet s;
    auto styleHeader = [](Sheet &sh, int row, int cols) {
        for (int c = 0; c < cols; ++c) {
            Cell &cell = sh.ensureCell(row, c);
            cell.format.bold = true;
            cell.format.bgColor = QColor("#217346");
            cell.format.textColor = Qt::white;
            cell.format.hAlign = HAlign::Center;
        }
    };
    if (kind == "budget") {
        s.name = QStringLiteral("NganSach");
        const QStringList hdr = {tr("Hạng mục"), tr("Dự toán"), tr("Thực chi"), tr("Chênh lệch")};
        for (int c = 0; c < hdr.size(); ++c) s.cells[{0, c}].raw = hdr[c];
        styleHeader(s, 0, 4);
        const QList<std::tuple<QString, QString, QString>> rows = {
            {tr("Nhà ở / Thuê"), "5000000", "5000000"},
            {tr("Ăn uống"), "3500000", "3200000"},
            {tr("Đi lại"), "800000", "950000"},
            {tr("Hóa đơn điện nước"), "1000000", "850000"},
            {tr("Tiết kiệm"), "2000000", "2000000"},
        };
        for (int i = 0; i < rows.size(); ++i) {
            const int r = i + 1;
            s.cells[{r, 0}].raw = std::get<0>(rows[i]);
            s.cells[{r, 1}].raw = std::get<1>(rows[i]);
            s.cells[{r, 2}].raw = std::get<2>(rows[i]);
            s.cells[{r, 3}].raw = QStringLiteral("=B%1-C%1").arg(r + 1);
            for (int c = 1; c <= 3; ++c) {
                s.cells[{r, c}].format.numFormat = NumberFormat::Currency;
                s.cells[{r, c}].format.decimals = 0;
            }
        }
        s.cells[{6, 0}].raw = tr("TỔNG CỘNG"); s.cells[{6, 0}].format.bold = true;
        s.cells[{6, 1}].raw = QStringLiteral("=SUM(B2:B6)");
        s.cells[{6, 2}].raw = QStringLiteral("=SUM(C2:C6)");
        s.cells[{6, 3}].raw = QStringLiteral("=SUM(D2:D6)");
        for (int c = 1; c <= 3; ++c) {
            s.cells[{6, c}].format.bold = true;
            s.cells[{6, c}].format.numFormat = NumberFormat::Currency;
            s.cells[{6, c}].format.decimals = 0;
        }
        s.colWidths[0] = 190; s.colWidths[1] = 130; s.colWidths[2] = 130; s.colWidths[3] = 130;
    } else if (kind == "invoice") {
        s.name = QStringLiteral("HoaDon");
        const QStringList hdr = {tr("Sản phẩm / Dịch vụ"), tr("Số lượng"), tr("Đơn giá"), tr("Thành tiền")};
        for (int c = 0; c < hdr.size(); ++c) s.cells[{0, c}].raw = hdr[c];
        styleHeader(s, 0, 4);
        s.cells[{1, 0}].raw = tr("Thiết kế giao diện"); s.cells[{1, 1}].raw = "1"; s.cells[{1, 2}].raw = "5000000";
        s.cells[{2, 0}].raw = tr("Phát triển tính năng"); s.cells[{2, 1}].raw = "2"; s.cells[{2, 2}].raw = "4000000";
        s.cells[{3, 0}].raw = tr("Bảo trì hàng tháng"); s.cells[{3, 1}].raw = "3"; s.cells[{3, 2}].raw = "1500000";
        for (int r = 1; r <= 3; ++r) {
            s.cells[{r, 3}].raw = QStringLiteral("=B%1*C%1").arg(r + 1);
            s.cells[{r, 2}].format.numFormat = NumberFormat::Currency; s.cells[{r, 2}].format.decimals = 0;
            s.cells[{r, 3}].format.numFormat = NumberFormat::Currency; s.cells[{r, 3}].format.decimals = 0;
        }
        s.cells[{4, 2}].raw = tr("Tạm tính"); s.cells[{4, 3}].raw = "=SUM(D2:D4)";
        s.cells[{5, 2}].raw = tr("VAT (10%)"); s.cells[{5, 3}].raw = "=D5*0.1";
        s.cells[{6, 2}].raw = tr("Tổng thanh toán"); s.cells[{6, 3}].raw = "=D5+D6";
        for (int r = 4; r <= 6; ++r) {
            s.cells[{r, 2}].format.bold = true; s.cells[{r, 3}].format.bold = true;
            s.cells[{r, 3}].format.numFormat = NumberFormat::Currency; s.cells[{r, 3}].format.decimals = 0;
        }
        s.colWidths[0] = 220; s.colWidths[1] = 100; s.colWidths[2] = 140; s.colWidths[3] = 150;
    } else if (kind == "grades") {
        s.name = QStringLiteral("BangDiem");
        const QStringList hdr = {tr("Họ tên"), tr("Toán"), tr("Văn"), tr("Anh"), tr("Điểm TB"), tr("Xếp loại")};
        for (int c = 0; c < hdr.size(); ++c) s.cells[{0, c}].raw = hdr[c];
        styleHeader(s, 0, 6);
        const QList<std::tuple<QString, QString, QString, QString>> rows = {
            {tr("Nguyễn Văn A"), "8.5", "7.5", "9.0"},
            {tr("Trần Thị B"), "9.0", "8.5", "8.0"},
            {tr("Lê Văn C"), "6.0", "6.5", "5.5"},
        };
        for (int i = 0; i < rows.size(); ++i) {
            const int r = i + 1;
            s.cells[{r, 0}].raw = std::get<0>(rows[i]);
            s.cells[{r, 1}].raw = std::get<1>(rows[i]);
            s.cells[{r, 2}].raw = std::get<2>(rows[i]);
            s.cells[{r, 3}].raw = std::get<3>(rows[i]);
            s.cells[{r, 4}].raw = QStringLiteral("=ROUND(AVERAGE(B%1:D%1),2)").arg(r + 1);
            s.cells[{r, 5}].raw = QStringLiteral("=IF(E%1>=8,\"Giỏi\",IF(E%1>=6.5,\"Khá\",\"TB\"))").arg(r + 1);
        }
        s.colWidths[0] = 180;
    } else {
        s.name = QStringLiteral("CongViec");
        const QStringList hdr = {tr("Công việc"), tr("Ưu tiên"), tr("Hạn chót"), tr("Trạng thái")};
        for (int c = 0; c < hdr.size(); ++c) s.cells[{0, c}].raw = hdr[c];
        styleHeader(s, 0, 4);
        s.cells[{1, 0}].raw = tr("Hoàn thiện giao diện Excel"); s.cells[{1, 1}].raw = tr("Cao"); s.cells[{1, 2}].raw = QDate::currentDate().toString("dd/MM/yyyy"); s.cells[{1, 3}].raw = tr("Đang làm");
        s.cells[{2, 0}].raw = tr("Kiểm thử công thức"); s.cells[{2, 1}].raw = tr("Trung bình"); s.cells[{2, 2}].raw = QDate::currentDate().addDays(2).toString("dd/MM/yyyy"); s.cells[{2, 3}].raw = tr("Chưa bắt đầu");
        s.colWidths[0] = 240; s.colWidths[1] = 110; s.colWidths[2] = 120; s.colWidths[3] = 130;
    }
    sheets_ = {s};
    activeSheet_ = 0;
    undoStack_->clear();
    recalculateWorkbook(sheets_);
    rebuildSheetTabs();
    switchSheet(0);
    resetToUntitled();
}

void SheetWindow::showGridContextMenu(const QPoint &pos) {
    QMenu menu(this);
    connect(menu.addAction(excelIcon("wordCut"), tr("Cắt")), &QAction::triggered, this, [this] { cutSelection(); });
    connect(menu.addAction(excelIcon("wordCopy"), tr("Sao chép")), &QAction::triggered, this, [this] { copySelection(); });
    connect(menu.addAction(excelIcon("wordPaste"), tr("Dán")), &QAction::triggered, this, [this] { pasteSelection(); });
    connect(menu.addAction(excelIcon("wordFormatPainter"), tr("Cọ định dạng")), &QAction::triggered, this, [this] {
        if (painterAction_) painterAction_->setChecked(true);
    });
    menu.addSeparator();

    connect(menu.addAction(excelIcon("xlInsertRow"), tr("Chèn hàng")), &QAction::triggered, this, [this] { insertRowAtSelection(); });
    connect(menu.addAction(excelIcon("xlInsertCol"), tr("Chèn cột")), &QAction::triggered, this, [this] { insertColAtSelection(); });
    connect(menu.addAction(excelIcon("xlDeleteRow"), tr("Xóa hàng")), &QAction::triggered, this, [this] { deleteRowAtSelection(); });
    connect(menu.addAction(excelIcon("xlDeleteCol"), tr("Xóa cột")), &QAction::triggered, this, [this] { deleteColAtSelection(); });
    menu.addSeparator();

    auto *clearMenu = menu.addMenu(excelIcon("xlClear"), tr("Xóa"));
    connect(clearMenu->addAction(tr("Xóa nội dung")), &QAction::triggered, this, [this] { clearSelection("contents"); });
    connect(clearMenu->addAction(tr("Xóa định dạng")), &QAction::triggered, this, [this] { clearSelection("formats"); });
    connect(clearMenu->addAction(tr("Xóa ghi chú")), &QAction::triggered, this, [this] { clearSelection("comments"); });
    connect(clearMenu->addAction(tr("Xóa tất cả")), &QAction::triggered, this, [this] { clearSelection("all"); });

    connect(menu.addAction(excelIcon("xlMerge"), tr("Gộp && căn giữa")), &QAction::triggered, this, [this] { toggleMergeSelection(); });
    connect(menu.addAction(excelIcon("xlFormatCells"), tr("Định dạng ô…")), &QAction::triggered, this, [this] { showFormatCellsDialog(); });
    connect(menu.addAction(excelIcon("xlComment"), tr("Thêm / Sửa ghi chú…")), &QAction::triggered, this, [this] { showCommentDialog(); });
    connect(menu.addAction(excelIcon("xlFx"), tr("Chèn hàm (fx)…")), &QAction::triggered, this, [this] { showInsertFunctionDialog(); });
    menu.addSeparator();

    auto *sortMenu = menu.addMenu(excelIcon("xlSortAZ"), tr("Sắp xếp && Lọc"));
    connect(sortMenu->addAction(excelIcon("xlSortAZ"), tr("Sắp xếp A → Z")), &QAction::triggered, this, [this] { sortSelection(true); });
    connect(sortMenu->addAction(excelIcon("xlSortZA"), tr("Sắp xếp Z → A")), &QAction::triggered, this, [this] { sortSelection(false); });
    connect(sortMenu->addAction(excelIcon("xlFilter"), tr("Lọc hàng…")), &QAction::triggered, this, [this] { showFilterDialog(); });

    menu.exec(view_->viewport()->mapToGlobal(pos));
}

void SheetWindow::showHeaderContextMenu(Qt::Orientation orientation, int section, const QPoint &pos) {
    if (section < 0) return;
    Sheet *s = currentSheet();
    if (!s) return;
    QMenu menu(this);
    if (orientation == Qt::Horizontal) {
        view_->selectColumn(section);
        connect(menu.addAction(excelIcon("xlInsertCol"), tr("Chèn cột bên trái")), &QAction::triggered, this, [this] { insertColAtSelection(); });
        connect(menu.addAction(excelIcon("xlDeleteCol"), tr("Xóa cột %1").arg(colToName(section))), &QAction::triggered, this, [this] { deleteColAtSelection(); });
        menu.addSeparator();
        connect(menu.addAction(tr("Độ rộng cột…")), &QAction::triggered, this, [this, section, s] {
            bool ok = false;
            const int w = QInputDialog::getInt(this, tr("Độ rộng cột %1").arg(colToName(section)),
                tr("Độ rộng (px):"), view_->columnWidth(section), 24, 800, 10, &ok);
            if (ok) { s->colWidths[section] = w; view_->setColumnWidth(section, w); markChanged(); }
        });
        connect(menu.addAction(tr("Sắp xếp cột A → Z")), &QAction::triggered, this, [this] { sortSelection(true); });
        connect(menu.addAction(tr("Sắp xếp cột Z → A")), &QAction::triggered, this, [this] { sortSelection(false); });
        menu.exec(view_->horizontalHeader()->mapToGlobal(pos));
    } else {
        view_->selectRow(section);
        connect(menu.addAction(excelIcon("xlInsertRow"), tr("Chèn hàng bên trên")), &QAction::triggered, this, [this] { insertRowAtSelection(); });
        connect(menu.addAction(excelIcon("xlDeleteRow"), tr("Xóa hàng %1").arg(section + 1)), &QAction::triggered, this, [this] { deleteRowAtSelection(); });
        menu.addSeparator();
        connect(menu.addAction(tr("Chiều cao hàng…")), &QAction::triggered, this, [this, section, s] {
            bool ok = false;
            const int h = QInputDialog::getInt(this, tr("Chiều cao hàng %1").arg(section + 1),
                tr("Chiều cao (px):"), view_->rowHeight(section), 16, 400, 4, &ok);
            if (ok) { s->rowHeights[section] = h; view_->setRowHeight(section, h); markChanged(); }
        });
        menu.exec(view_->verticalHeader()->mapToGlobal(pos));
    }
}
