#pragma once
#include <QAbstractButton>
#include <QWidget>

class QHBoxLayout;

// The window's own title bar (the OS frame is switched off): drag to move, double-click to
// maximise, and minimise / maximise / close buttons drawn by us so they match the theme.
class WordTitleBar : public QWidget {
public:
    explicit WordTitleBar(QWidget *parent);
    // Appends the three caption buttons to `row` (call after the other widgets).
    void addCaptionButtons(QHBoxLayout *row);
    QAbstractButton *minimizeButton() const { return minimize_; }
    QAbstractButton *maximizeButton() const { return maximize_; }
    QAbstractButton *closeButton() const { return close_; }
    void refreshMaximizeState();
protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
private:
    QAbstractButton *minimize_ = nullptr, *maximize_ = nullptr, *close_ = nullptr;
};
