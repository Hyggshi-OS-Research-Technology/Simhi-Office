#pragma once
#include <QWidget>

class WordRuler : public QWidget {
public:
    explicit WordRuler(Qt::Orientation orientation, QWidget *parent = nullptr);

    void setMarginsPx(int startMarginPx, int endMarginPx);
    void setZoomPercent(int zoomPercent);
    void setDarkMode(bool dark);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    Qt::Orientation orientation_;
    int startMarginPx_ = 48;
    int endMarginPx_ = 48;
    int zoomPercent_ = 100;
    bool darkMode_ = false;
};
