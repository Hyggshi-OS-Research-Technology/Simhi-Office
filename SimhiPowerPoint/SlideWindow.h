#pragma once
#include "Shared/EditorWindow.h"
#include "SimhiPowerPoint/PptTypes.h"
#include <QColor>
#include <functional>

class QAction;
class QComboBox;
class QFontComboBox;
class QKeySequence;
class QLabel;
class QListWidget;
class QMenu;
class QSlider;
class QTabWidget;
class QTextEdit;
class SlideCanvas;
namespace Simhi::Word { class RibbonPage; }

class SlideWindow : public EditorWindow {
    Q_OBJECT
public:
    explicit SlideWindow(RecentCallback recent);
    void setDarkMode(bool on);

    // Public helpers for testing
    int slideCount() const { return int(pres_.slides.size()); }
    int currentSlideIndex() const { return currentSlide_; }
    void addSlideWithLayout(Simhi::Ppt::SlideLayout layout);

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

    QAction *addTool(const QString &text, const QString &id, const QKeySequence &shortcut = {});
    void buildTitleBar();
    void buildRibbonTabs();
    void buildHomeTools(Page *home);
    void buildInsertTools(Page *insert);
    void buildDesignTools(Page *design);
    void buildTransitionsTools(Page *trans);
    void buildAnimationsTools(Page *anim);
    void buildSlideShowTools(Page *show);
    void buildReviewTools(Page *review);
    void buildViewTools(Page *view);
    void buildHelpTools(Page *help);
    void buildFileMenu();
    void buildTellMe();
    void buildStatusBar();
    void applyPptTheme();

    void pushUndoSnapshot();
    void undo();
    void redo();
    void insertChart(Simhi::Ppt::ChartKind kind);
    void insertTable(int rows, int cols);
    void exportImagesDialog(const QString &format);
    void exportOdpDialog();
    void showCommentsDialog();
    void showAltTextDialog();
    void showShortcutsDialog();
    void showAboutDialog();

    Simhi::Ppt::Slide *currentSlide();
    Simhi::Ppt::SlideElement *selectedElement();
    void refreshThumbnails();
    void updateThumbnailAt(int index);
    void selectSlide(int index);
    void syncFormatControls();
    void updateStatusBar();
    void setZoomPercent(int percent);

    void duplicateCurrentSlide();
    void deleteCurrentSlide();
    void moveSlide(int from, int to);
    void applyLayoutToCurrent(Simhi::Ppt::SlideLayout layout);
    void insertElement(Simhi::Ppt::ElementKind kind);
    void insertPicture();
    void deleteSelectedElement();
    void duplicateSelectedElement();
    void reorderElement(bool bringForward);
    void startSlideShow(int startIndex);
    void exportPdf();
    void exportPptxDialog();
    void newPresentation();
    void showSlideListContextMenu(const QPoint &pos);
    void showCanvasContextMenu(const QPoint &globalPos, int hitIndex);

    Simhi::Ppt::Presentation pres_;
    QList<Simhi::Ppt::Presentation> undoStack_;
    QList<Simhi::Ppt::Presentation> redoStack_;
    int currentSlide_ = 0;

    QWidget *titleBar_ = nullptr;
    QLabel *titleLabel_ = nullptr;
    QTabWidget *ribbon_ = nullptr;
    QMenu *fileMenu_ = nullptr;
    QListWidget *thumbs_ = nullptr;
    SlideCanvas *canvas_ = nullptr;
    QWidget *notesPanel_ = nullptr;
    QTextEdit *notesEdit_ = nullptr;

    QFontComboBox *fontBox_ = nullptr;
    QComboBox *fontSize_ = nullptr;
    QAction *boldAct_ = nullptr;
    QAction *italicAct_ = nullptr;
    QAction *underAct_ = nullptr;
    QAction *textColorAct_ = nullptr;
    QAction *fillColorAct_ = nullptr;
    QAction *notesToggleAct_ = nullptr;
    QAction *darkAct_ = nullptr;
    QAction *guidesAct_ = nullptr;

    QLabel *slideLabel_ = nullptr;
    QLabel *themeLabel_ = nullptr;
    QLabel *zoomLabel_ = nullptr;
    QSlider *zoomSlider_ = nullptr;

    int lastRibbonTab_ = 1;
    int zoomPercent_ = 100;
    bool darkMode_ = false;
    bool syncingUi_ = false;
    QColor lastTextColor_{QStringLiteral("#c43e1c")};
    QColor lastFillColor_{QStringLiteral("#fae2db")};
};
