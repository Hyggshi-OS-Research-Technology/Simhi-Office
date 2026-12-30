#include "SimhiPowerPoint/SlideShowDialog.h"
#include "SimhiPowerPoint/PptDocument.h"
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QTimer>
#include <algorithm>

using namespace Simhi::Ppt;

SlideShowDialog::SlideShowDialog(const Presentation &pres, int startIndex, QWidget *parent)
    : QDialog(parent), pres_(pres), current_(std::clamp(startIndex, 0, std::max(0, int(pres.slides.size()) - 1))) {
    setWindowFlag(Qt::FramelessWindowHint, true);
    setWindowState(Qt::WindowFullScreen);
    setMouseTracking(true);
    setCursor(Qt::ArrowCursor);

    animTimer_ = new QTimer(this);
    animTimer_->setInterval(16);
    connect(animTimer_, &QTimer::timeout, this, [this] {
        if (elapsed_.elapsed() >= maxDurationMs_ + 60) {
            animTimer_->stop();
        }
        update();
    });
    startSlidePlayback();
}

void SlideShowDialog::startSlidePlayback() {
    if (pres_.slides.isEmpty()) return;
    const Slide &s = pres_.slides[current_];
    int total = s.transition != TransitionType::None ? std::max(250, s.transitionDurationMs) : 0;
    for (const auto &el : s.elements) {
        if (el.animation != AnimationType::None) {
            total = std::max(total, el.animDelayMs + std::max(150, el.animDurationMs));
        }
    }
    maxDurationMs_ = total;
    elapsed_.restart();
    if (total > 0) animTimer_->start();
    else animTimer_->stop();
    update();
}

void SlideShowDialog::step(int delta) {
    const int next = current_ + delta;
    if (next < 0) return;
    if (next >= pres_.slides.size()) {
        accept();
        return;
    }
    current_ = next;
    startSlidePlayback();
}

void SlideShowDialog::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), Qt::black);
    if (pres_.slides.isEmpty()) return;

    const Slide &slide = pres_.slides[current_];
    const double aspect = pres_.widescreen ? (16.0 / 9.0) : (4.0 / 3.0);
    double w = width();
    double h = w / aspect;
    if (h > height()) {
        h = height();
        w = h * aspect;
    }
    QRectF target((width() - w) / 2.0, (height() - h) / 2.0, w, h);

    const int ms = int(elapsed_.elapsed());

    // Apply slide transition transform
    p.save();
    if (slide.transition != TransitionType::None) {
        const double dur = std::max(200.0, double(slide.transitionDurationMs));
        const double t = std::clamp(ms / dur, 0.0, 1.0);
        const double eased = 1.0 - (1.0 - t) * (1.0 - t);
        if (slide.transition == TransitionType::Fade) {
            p.setOpacity(eased);
        } else if (slide.transition == TransitionType::SlideLeft) {
            target.translate((1.0 - eased) * width() * 0.65, 0);
            p.setOpacity(std::min(1.0, eased * 1.25));
        } else if (slide.transition == TransitionType::Zoom) {
            const QPointF c = target.center();
            const double sc = 0.72 + 0.28 * eased;
            p.setOpacity(eased);
            p.translate(c);
            p.scale(sc, sc);
            p.translate(-c);
        }
    }

    renderSlide(p, target, slide, findTheme(pres_.themeId), -1, false, ms);
    p.restore();

    // Optional Presenter Notes overlay (press N)
    if (showNotes_ && !slide.notes.trimmed().isEmpty()) {
        const QRectF box(24, height() - 120, width() - 48, 86);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 195));
        p.drawRoundedRect(box, 8, 8);
        p.setPen(Qt::white);
        QFont nf(QStringLiteral("Sans Serif"));
        nf.setPixelSize(14);
        p.setFont(nf);
        p.drawText(box.adjusted(14, 10, -14, -10), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, slide.notes);
    }

    // Laser Pointer (press L)
    if (laserOn_) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 40, 40, 90));
        p.drawEllipse(mousePos_, 14, 14);
        p.setBrush(QColor(255, 20, 20, 240));
        p.drawEllipse(mousePos_, 5, 5);
    }

    // Subtle HUD
    p.setPen(QColor(255, 255, 255, 160));
    QFont f(QStringLiteral("Sans Serif"));
    f.setPixelSize(12);
    p.setFont(f);
    p.drawText(rect().adjusted(0, 0, -18, -12), Qt::AlignRight | Qt::AlignBottom,
               QStringLiteral("%1 / %2  •  L: Laser  N: Notes  Esc: Exit")
                   .arg(current_ + 1).arg(pres_.slides.size()));
}

void SlideShowDialog::mouseMoveEvent(QMouseEvent *event) {
    mousePos_ = event->position();
    if (laserOn_) update();
}

void SlideShowDialog::keyPressEvent(QKeyEvent *event) {
    switch (event->key()) {
    case Qt::Key_Escape:
        reject();
        break;
    case Qt::Key_L:
        laserOn_ = !laserOn_;
        setCursor(laserOn_ ? Qt::BlankCursor : Qt::ArrowCursor);
        update();
        break;
    case Qt::Key_N:
        showNotes_ = !showNotes_;
        update();
        break;
    case Qt::Key_R:
        startSlidePlayback();
        break;
    case Qt::Key_Right:
    case Qt::Key_Down:
    case Qt::Key_Space:
    case Qt::Key_PageDown:
    case Qt::Key_Return:
    case Qt::Key_Enter:
        step(1);
        break;
    case Qt::Key_Left:
    case Qt::Key_Up:
    case Qt::Key_PageUp:
    case Qt::Key_Backspace:
        step(-1);
        break;
    case Qt::Key_Home:
        current_ = 0;
        startSlidePlayback();
        break;
    case Qt::Key_End:
        current_ = std::max(0, int(pres_.slides.size()) - 1);
        startSlidePlayback();
        break;
    default:
        QDialog::keyPressEvent(event);
    }
}

void SlideShowDialog::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) step(1);
    else if (event->button() == Qt::RightButton) step(-1);
}
