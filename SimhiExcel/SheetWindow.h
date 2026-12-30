#pragma once
#include "Shared/EditorWindow.h"
#include "SimhiExcel/ExcelTypes.h"
#include <QColor>
#include <QList>
#include <optional>
#include <functional>

class QAction;
class QComboBox;
class QFontComboBox;
class QFrame;
class QKeySequence;
class QLabel;
class QLineEdit;
class QMenu;
class QSlider;
class QTabBar;
class QTabWidget;
class QTableView;
class QToolButton;
class QUndoStack;
class ExcelTableModel;
class WordTitleBar;
namespace Simhi::Word { class RibbonPage; }

class SheetWindow : public EditorWindow {
    Q_OBJECT
public:
    explicit SheetWindow(RecentCallback recent);

    // Public helpers for testing and programmatic access
    int sheetCount() const { return int(sheets_.size()); }
    int activeSheetIndex() const { return activeSheet_; }
    QString cellDisplay(int row, int col) const;
    QString cellRaw(int row, int col) const;
    void setCellRaw(int row, int col, const QString &raw);
    void setDarkMode(bool on);

protected:
    bool loadDocument(const QString &path, QString &error) override;
    bool saveDocument(const QString &path, QString &error) override;
    bool supportsPath(const QString &path) const override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    using Page = Simhi::Word::RibbonPage;
    static constexpr int kEdge = 5;
    Qt::Edges edgesAt(const QPoint &position) const;

    // SheetWindow.cpp: chrome, window events, load/save
    QAction *addTool(const QString &text, const QString &id, const QKeySequence &shortcut = {});
    void buildTitleBar();
    void buildRibbonTabs();
    void buildFormulaBar(QWidget *parent);
    void buildSheetBar(QWidget *parent);
    void buildStatusBar();
    void buildFileMenu();
    void buildTellMe();
    void applyExcelTheme();

    // SheetFeatures.cpp: ribbon pages & actions
    void buildHomeTools(Page *home);
    void buildInsertTools(Page *insert);
    void buildLayoutTools(Page *layout);
    void buildFormulasTools(Page *formulas);
    void buildDataTools(Page *data);
    void buildReviewTools(Page *review);
    void buildViewTools(Page *view);

    // Editing & selection helpers
    Simhi::Excel::Sheet *currentSheet();
    const Simhi::Excel::Sheet *currentSheet() const;
    Simhi::Excel::CellRange selectedRange() const;
    void forEachSelectedCell(const std::function<void(int r, int c, Simhi::Excel::Cell &cell)> &fn);
    void modifySelectedFormat(const std::function<void(Simhi::Excel::CellFormat &f)> &fn);
    void syncFormulaBar();
    void syncFormatControls();
    void updateStatusStats();
    void commitFormulaBar();
    void cancelFormulaBar();
    void applyMergesToView();
    void applyColRowSizesToView();
    void recalculateAndRefresh();

    // Features
    void setTextColorValue(const QColor &color);
    void setFillColorValue(const QColor &color);
    void applyBorderPreset(const QString &preset);
    void toggleMergeSelection();
    void applyNumberFormat(Simhi::Excel::NumberFormat nf);
    void adjustDecimals(int delta);
    void insertAutoSum(const QString &funcName);
    void showInsertFunctionDialog();
    void clearSelection(const QString &mode);
    void sortSelection(bool ascending);
    void showAdvancedSortDialog();
    void showFilterDialog();
    void removeDuplicates();
    void showFindReplaceDialog();
    void showChartDialog();
    void showCommentDialog();
    void showConditionalFormatDialog();
    void showFormatCellsDialog();
    void showPageSetupDialog();
    void insertRowAtSelection();
    void deleteRowAtSelection();
    void insertColAtSelection();
    void deleteColAtSelection();
    void toggleFreezePanes();
    void setZoomPercent(int percent);
    void copySelection();
    void cutSelection();
    void pasteSelection();
    void applyFormatPainter();
    void printSheet();
    void exportPdf();
    void importCsvDialog();
    void exportCsvDialog();
    void exportAsFormat(const QString &ext);
    void newWorkbook();
    void applyExcelTemplate(const QString &kind);
    void showGridContextMenu(const QPoint &pos);
    void showHeaderContextMenu(Qt::Orientation orientation, int section, const QPoint &pos);

    // Sheet tab operations
    void rebuildSheetTabs();
    void switchSheet(int index);
    void addSheet(const QString &name = {});
    void renameSheet(int index);
    void duplicateSheet(int index);
    void deleteSheet(int index);
    void showSheetTabMenu(const QPoint &pos);

    QList<Simhi::Excel::Sheet> sheets_;
    int activeSheet_ = 0;

    ExcelTableModel *model_ = nullptr;
    QTableView *view_ = nullptr;
    QUndoStack *undoStack_ = nullptr;

    QWidget *titleBar_ = nullptr;
    QLabel *titleLabel_ = nullptr;
    QTabWidget *ribbon_ = nullptr;
    QMenu *fileMenu_ = nullptr;
    QWidget *formulaBar_ = nullptr;
    QLineEdit *nameBox_ = nullptr;
    QLineEdit *formulaEdit_ = nullptr;
    QTabBar *sheetTabs_ = nullptr;

    QFontComboBox *fontBox_ = nullptr;
    QComboBox *fontSize_ = nullptr;
    QComboBox *numFormatBox_ = nullptr;
    QAction *boldAction_ = nullptr;
    QAction *italicAction_ = nullptr;
    QAction *underlineAction_ = nullptr;
    QAction *strikeAction_ = nullptr;
    QAction *wrapAction_ = nullptr;
    QAction *mergeAction_ = nullptr;
    QAction *textColorAction_ = nullptr;
    QAction *fillColorAction_ = nullptr;
    QAction *undoAction_ = nullptr;
    QAction *redoAction_ = nullptr;
    QAction *painterAction_ = nullptr;
    QAction *gridAction_ = nullptr;
    QAction *headAction_ = nullptr;
    QAction *showFormulasAction_ = nullptr;
    QAction *formulaBarToggleAction_ = nullptr;

    QLabel *statusMode_ = nullptr;
    QLabel *statusStats_ = nullptr;
    QLabel *zoomLabel_ = nullptr;
    QSlider *zoomSlider_ = nullptr;

    int lastRibbonTab_ = 1;
    int zoomPercent_ = 100;
    bool darkMode_ = false;
    bool syncingUi_ = false;
    QColor textColor_{QStringLiteral("#c00000")};
    QColor fillColor_{QStringLiteral("#ffff00")};
    std::optional<Simhi::Excel::CellFormat> painterFormat_;

    friend class ExcelTests;
};
