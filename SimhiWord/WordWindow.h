#pragma once
#include "Shared/EditorWindow.h"
#include "SimhiWord/WordTools.h"
#include "SimhiWord/WordAutoSave.h"
#include "SimhiWord/WordSpellCheck.h"
#include <QTextCharFormat>
#include <memory>
#include <optional>
class QAction;
class QComboBox;
class QDockWidget;
class QFrame;
class QKeySequence;
class QLabel;
class QSlider;
class QTabWidget;
class QTextEdit;
class QTimer;
class QToolBar;
class QTreeWidget;
class QTextTable;
class WordRuler;

class WordWindow : public EditorWindow {
public:
    explicit WordWindow(RecentCallback recent);
protected:
    bool loadDocument(const QString &path, QString &error) override;
    bool saveDocument(const QString &path, QString &error) override;
    bool supportsPath(const QString &path) const override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void onDocumentSaved() override;
private:
    // WordWindow.cpp
    void showFindReplace();
    QAction *addTool(QToolBar *bar, const QString &text, const QString &id, const QKeySequence &shortcut = {});
    // WordFeatures.cpp: the extra ribbon groups, dialogs and view modes.
    void buildHomeTools(QToolBar *home);
    void buildInsertTools(QToolBar *insert);
    void buildLayoutTools(QToolBar *layout);
    void buildReferenceTools(QToolBar *references);
    void buildMailTools(QToolBar *mailings);
    void buildReviewTools(QToolBar *review);
    void buildViewTools(QToolBar *view);
    void buildFileMenu();
    void buildNavigation();
    void applyStyleIndex(int index);
    void modifySelectionFormat(const std::function<void(QTextCharFormat &)> &fn);
    void forEachSelectedBlock(const std::function<void(QTextCursor &)> &fn);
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
    void setFocusMode(bool on);
    void setDarkMode(bool on);
    void setFormatMarks(bool on);
    void applyPainter(bool force = false);
    void triggerAutoSave();
    void showRecoveryDialog();
    void applyOfficeTheme();
    void updatePageCanvas();
    void setZoomPercent(int percent);

    QTextEdit *editor_;
    QWidget *canvas_ = nullptr;
    QFrame *pageSheet_ = nullptr;
    WordRuler *ruler_ = nullptr;
    QTabWidget *ribbon_ = nullptr;
    QComboBox *styles_ = nullptr;
    QLabel *count_ = nullptr;
    QLabel *zoomLabel_ = nullptr;
    QSlider *zoomSlider_ = nullptr;
    int zoomPercent_ = 100;
    bool darkMode_ = false;
    QDockWidget *navDock_ = nullptr;
    QTreeWidget *nav_ = nullptr;
    QTimer *navTimer_ = nullptr;
    QTimer *autoSaveTimer_ = nullptr;
    QAction *leaveFocus_ = nullptr;
    QAction *focusAction_ = nullptr;
    QAction *painterAction_ = nullptr;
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
