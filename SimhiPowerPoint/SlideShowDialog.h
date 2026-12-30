#pragma once
#include "SimhiPowerPoint/PptTypes.h"
#include <QDialog>
#include <QElapsedTimer>
#include <QPointF>

class QTimer;

class SlideShowDialog : public QDialog {
    Q_OBJECT
public:
    SlideShowDialog(const Simhi::Ppt::Presentation &pres, int startIndex, QWidget *parent = nullptr);
protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
private:
    void step(int delta);
    void startSlidePlayback();

    Simhi::Ppt::Presentation pres_;
    int current_ = 0;
    bool laserOn_ = false;
    bool showNotes_ = false;
    QPointF mousePos_;
    QElapsedTimer elapsed_;
    QTimer *animTimer_ = nullptr;
    int maxDurationMs_ = 600;
};
