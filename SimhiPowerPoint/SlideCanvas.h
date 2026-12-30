#pragma once
#include "SimhiPowerPoint/PptTypes.h"
#include <QWidget>

class QTextEdit;

class SlideCanvas : public QWidget {
    Q_OBJECT
public:
    explicit SlideCanvas(QWidget *parent = nullptr);

    void setSlide(Simhi::Ppt::Slide *slide, const Simhi::Ppt::SlideTheme &theme, bool widescreen);
    void setSelectedIndex(int idx);
    int selectedIndex() const { return selectedIndex_; }
    void setZoomPercent(int percent);
    void setShowGuides(bool on);
    void setDarkDesk(bool on);
    void commitInlineEdit();
    QRectF slideRect() const;

signals:
    void selectionChanged(int index);
    void slideModified();
    void contextMenuRequestedAt(const QPoint &globalPos, int hitElementIndex);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    enum class DragMode { None, Move, Resize };
    int hitTest(const QPointF &pos) const;
    bool hitResizeHandle(const QPointF &pos, int index) const;
    void startInlineEdit(int index);

    Simhi::Ppt::Slide *slide_ = nullptr;
    Simhi::Ppt::SlideTheme theme_;
    bool widescreen_ = true;
    int selectedIndex_ = -1;
    int zoomPercent_ = 100;
    bool showGuides_ = false;
    bool darkDesk_ = false;

    DragMode dragMode_ = DragMode::None;
    QPointF dragStartPos_;
    QRectF dragStartRect_;

    QTextEdit *inlineEdit_ = nullptr;
    int editingIndex_ = -1;
};
