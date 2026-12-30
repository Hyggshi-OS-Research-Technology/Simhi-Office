#pragma once
#include "Shared/EditorWindow.h"
#include "SimhiWord/WordTools.h"
#include "SimhiWord/WordAutoSave.h"
#include "SimhiWord/WordSpellCheck.h"
#include <QColor>
#include <QTextCharFormat>
#include <memory>
#include <optional>
#include <functional>
#include <QImage>
class QAction;
class QComboBox;
class QDockWidget;
class QFontComboBox;
class QFrame;
class QKeySequence;
class QLabel;
class QScrollArea;
class QSlider;
class QTabWidget;
class QTextEdit;
class QTimer;
class QToolButton;
class QTreeWidget;
class QTextTable;
class WordRuler;
class WordPageEdit;
namespace Simhi::Word { class RibbonPage; }

class WordWindow : public EditorWindow {
public:
    explicit WordWindow(RecentCallback recent);
    void setDarkMode(bool on);
protected:
    bool loadDocument(const QString &path, QString &error) override;
    bool saveDocument(const QString &path, QString &error) override;
    bool supportsPath(const QString &path) const override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void onDocumentSaved() override;
    void resizeEvent(QResizeEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void changeEvent(QEvent *event) override;
private:
    static constexpr int kEdge = 5; // width of the invisible resize border of the frameless window
    Qt::Edges edgesAt(const QPoint &position) const;
    using Page = Simhi::Word::RibbonPage;
    // WordWindow.cpp
    void showFindReplace();
    QAction *addTool(const QString &text, const QString &id, const QKeySequence &shortcut = {});
    void buildChrome(QWidget *container);
    void buildTitleBar();
    void buildStatusBar();
    void buildRibbonTabs();
    // WordFeatures.cpp: the ribbon pages, dialogs and view modes.
    void buildHomeTools(Page *home);
    void buildInsertTools(Page *insert);
    void buildLayoutTools(Page *layout);
    void buildReferenceTools(Page *references);
    void buildMailTools(Page *mailings);
    void buildReviewTools(Page *review);
    void buildViewTools(Page *view);
    void buildTableTools(Page *table);
    void buildPictureTools(Page *picture);
    // Picture tools (the picture is the single image character that is selected).
    bool transformPicture(const std::function<QImage(const QImage &)> &transform);
    bool resizePicture(double width, double height); // format units (pixels at 100%); <=0 keeps that side proportional
    QImage pictureSource(const QString &resourceName) const;
    void updatePictureTab();
    void buildFileMenu();
    void showEditorContextMenu(const QPoint &pos);
    void buildNavigation();
    void buildTellMe();
    void applyStyleIndex(int index);
    void modifySelectionFormat(const std::function<void(QTextCharFormat &)> &fn);
    void forEachSelectedBlock(const std::function<void(QTextCursor &)> &fn);
    void insertTable(int rows, int columns);
    void insertPageBreak();
    void showSymbols();
    void showStats();
    void showPageSetup();
    void setSettings(const Simhi::Word::DocumentSettings &settings);
    QTextTable *currentTable();
    void startMailMerge();
    void applyTemplate(const Simhi::Word::Template &t);
    void exportAs(const QString &kind);
    void printDocumentDialog();
    void refreshNavigation();
    void updateStatus(bool recount = true);
    void updatePageIndicator();
    void setFocusMode(bool on);
    void setFormatMarks(bool on);
    void applyPainter(bool force = false);
    void triggerAutoSave();
    void showRecoveryDialog();
    void applyOfficeTheme();
    void updatePageCanvas();
    void updateEditorHeight();
    void positionRuler();
    void ensureCaretVisible();
    void updateTableTab();
    void setZoomPercent(int percent);
    void applyFontSize(double points);
    void setTextColorValue(const QColor &color);
    void setHighlightColorValue(const QColor &color);

    QTextEdit *editor_;
    WordPageEdit *pageEdit_ = nullptr;
    double baseDpi_ = 96.0;
    QWidget *canvas_ = nullptr;
    QFrame *pageSheet_ = nullptr;
    QScrollArea *scroll_ = nullptr;
    QWidget *rulerBar_ = nullptr;
    QWidget *titleBar_ = nullptr;
    QLabel *titleLabel_ = nullptr;
    WordRuler *ruler_ = nullptr;
    QTabWidget *ribbon_ = nullptr;
    QComboBox *styles_ = nullptr;
    QFontComboBox *fontBox_ = nullptr;
    QComboBox *fontSize_ = nullptr;
    QLabel *count_ = nullptr;
    QLabel *pageLabel_ = nullptr;
    QLabel *zoomLabel_ = nullptr;
    QSlider *zoomSlider_ = nullptr;
    int zoomPercent_ = 100;
    int pageTotal_ = 1;
    int tablePageIndex_ = -1, picturePageIndex_ = -1;
    double textWidthPx_ = 600; // width of the text area at 100%
    int lastRibbonTab_ = 1;
    bool darkMode_ = false;
    bool syncingFormat_ = false;
    QColor textColor_{QStringLiteral("#c00000")};
    QColor highlightColor_{QStringLiteral("#ffff00")};
    QAction *colorAction_ = nullptr;
    QAction *highlightAction_ = nullptr;
    QDockWidget *navDock_ = nullptr;
    QTreeWidget *nav_ = nullptr;
    QTimer *navTimer_ = nullptr;
    QTimer *pageTimer_ = nullptr;
    QTimer *autoSaveTimer_ = nullptr;
    QAction *leaveFocus_ = nullptr;
    QAction *focusAction_ = nullptr;
    QAction *painterAction_ = nullptr;
    QAction *undoAction_ = nullptr;
    QAction *redoAction_ = nullptr;
    Simhi::Word::DocumentSettings settings_;
    std::optional<QTextCharFormat> painterFormat_;
    Simhi::Word::Stats stats_;
    Simhi::CsvRows mailRows_;
    QString sessionId_;
    std::unique_ptr<Simhi::Word::AutoSaveManager> autoSave_;
    Simhi::Word::SpellChecker spellChecker_;
    Simhi::Word::SpellHighlighter *spellHighlighter_ = nullptr;
    friend class WordTests;
};
