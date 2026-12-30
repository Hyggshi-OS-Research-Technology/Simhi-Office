#include "SimhiWord/WordRibbon.h"
#include "SimhiWord/WordIcons.h"
#include <QAbstractButton>
#include <QAction>
#include <QActionEvent>
#include <QApplication>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QWidgetAction>

namespace Simhi::Word {

// ---------------------------------------------------------------- RibbonButton
static QString wrapCaption(const QString &text) {
    QString t = text; t.remove(QChar(0x2026)); t = t.trimmed();
    if (t.contains(QLatin1Char('\n')) || t.size() <= 8 || !t.contains(QLatin1Char(' '))) return t;
    const int mid = t.size() / 2; int best = -1;
    for (int i = 0; i < t.size(); ++i) if (t[i] == QLatin1Char(' ') && (best < 0 || qAbs(i - mid) < qAbs(best - mid))) best = i;
    return t.left(best) + QLatin1Char('\n') + t.mid(best + 1);
}

RibbonButton::RibbonButton(Kind kind, QWidget *parent) : QToolButton(parent), kind_(kind) {
    setAutoRaise(true); setFocusPolicy(Qt::NoFocus);
    if (kind == Kind::Large) {
        setToolButtonStyle(Qt::ToolButtonTextUnderIcon); setIconSize(QSize(32, 32)); setMinimumWidth(50); setFixedHeight(76);
        setObjectName(QStringLiteral("ribbonLarge"));
    } else {
        setToolButtonStyle(Qt::ToolButtonIconOnly); setIconSize(QSize(16, 16)); setFixedHeight(24);
        setObjectName(QStringLiteral("ribbonSmall"));
    }
}
void RibbonButton::applyCaption(const QString &text) {
    if (kind_ == Kind::Small) { QToolButton::setText(text); return; }
    QString t = wrapCaption(text);
    if (dropDown_) t += t.contains(QLatin1Char('\n')) ? QStringLiteral(" \u25BE") : QStringLiteral("\n\u25BE");
    else if (!t.contains(QLatin1Char('\n'))) t += QStringLiteral("\n "); // keep every large button the same height
    QToolButton::setText(t);
}
void RibbonButton::bindAction(QAction *action) {
    setDefaultAction(action);
    QString tip = action->toolTip().isEmpty() ? action->text() : action->toolTip();
    if (!action->shortcut().isEmpty()) tip += QStringLiteral(" (%1)").arg(action->shortcut().toString(QKeySequence::NativeText));
    setToolTip(tip);
    applyCaption(action->text());
}
void RibbonButton::setCaption(const QString &text, const QIcon &icon, bool dropDown) {
    dropDown_ = dropDown; setIcon(icon); setToolTip(text); applyCaption(text);
    if (kind_ == Kind::Small) setToolButtonStyle(text.isEmpty() ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
}
void RibbonButton::actionEvent(QActionEvent *event) {
    QToolButton::actionEvent(event);
    if (event->type() == QEvent::ActionChanged && defaultAction() && kind_ == Kind::Large) applyCaption(defaultAction()->text());
}

// ---------------------------------------------------------------- RibbonGroup
RibbonGroup::RibbonGroup(const QString &title, QWidget *parent) : QFrame(parent) {
    setObjectName(QStringLiteral("ribbonGroup"));
    auto outer = new QVBoxLayout(this); outer->setContentsMargins(6, 4, 6, 2); outer->setSpacing(0);
    body_ = new QHBoxLayout; body_->setContentsMargins(0, 0, 0, 0); body_->setSpacing(2);
    outer->addLayout(body_, 1);
    footer_ = new QHBoxLayout; footer_->setContentsMargins(0, 0, 0, 0); footer_->setSpacing(0);
    auto caption = new QLabel(title, this); caption->setObjectName(QStringLiteral("ribbonGroupTitle")); caption->setAlignment(Qt::AlignCenter);
    footer_->addWidget(caption, 1); outer->addLayout(footer_);
}
RibbonButton *RibbonGroup::addLarge(QAction *action) {
    auto b = new RibbonButton(RibbonButton::Kind::Large, this); b->bindAction(action); body_->addWidget(b, 0, Qt::AlignTop); return b;
}
RibbonButton *RibbonGroup::addLargeMenu(const QString &text, const QIcon &icon, QMenu *menu) {
    auto b = new RibbonButton(RibbonButton::Kind::Large, this); b->setCaption(text, icon, true);
    menu->setParent(b, menu->windowFlags()); b->setMenu(menu); b->setPopupMode(QToolButton::InstantPopup); body_->addWidget(b, 0, Qt::AlignTop); return b;
}
QVBoxLayout *RibbonGroup::addBlock() {
    auto block = new QVBoxLayout; block->setContentsMargins(0, 0, 0, 0); block->setSpacing(2); block->setAlignment(Qt::AlignTop);
    body_->addLayout(block); return block;
}
QHBoxLayout *RibbonGroup::addRow(QVBoxLayout *block) {
    auto row = new QHBoxLayout; row->setContentsMargins(0, 0, 0, 0); row->setSpacing(1); row->setAlignment(Qt::AlignLeft);
    block->addLayout(row); return row;
}
RibbonButton *RibbonGroup::addSmall(QBoxLayout *into, QAction *action, bool withText, QMenu *splitMenu) {
    auto b = new RibbonButton(RibbonButton::Kind::Small, this); b->bindAction(action);
    b->setToolButtonStyle(withText ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
    if (!withText) b->setFixedWidth(splitMenu ? 36 : 26);
    if (splitMenu) { splitMenu->setParent(b, splitMenu->windowFlags()); b->setMenu(splitMenu); b->setPopupMode(QToolButton::MenuButtonPopup); }
    into->addWidget(b); return b;
}
RibbonButton *RibbonGroup::addSmallMenu(QBoxLayout *into, const QString &text, const QIcon &icon, QMenu *menu, bool withText) {
    auto b = new RibbonButton(RibbonButton::Kind::Small, this); b->setCaption(withText ? text : QString(), icon, true); b->setToolTip(text);
    menu->setParent(b, menu->windowFlags()); b->setMenu(menu); b->setPopupMode(QToolButton::InstantPopup);
    if (!withText) b->setFixedWidth(36);
    into->addWidget(b); return b;
}
void RibbonGroup::addWidget(QWidget *widget) { widget->setParent(this); body_->addWidget(widget, 0, Qt::AlignTop); }
void RibbonGroup::setLauncher(const std::function<void()> &fn, const QString &tip) {
    auto b = new QToolButton(this); b->setObjectName(QStringLiteral("ribbonLauncher")); b->setText(QStringLiteral("\u2198")); b->setToolTip(tip); b->setAutoRaise(true); b->setFixedSize(16, 14); b->setFocusPolicy(Qt::NoFocus);
    QObject::connect(b, &QToolButton::clicked, b, [fn] { fn(); }); footer_->addWidget(b, 0, Qt::AlignRight);
}

// ---------------------------------------------------------------- RibbonPage
RibbonPage::RibbonPage(QWidget *parent) : QScrollArea(parent) {
    setObjectName(QStringLiteral("ribbonPage")); setFrameShape(QFrame::NoFrame); setWidgetResizable(true);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto content = new QWidget; content->setObjectName(QStringLiteral("ribbonPageContent"));
    layout_ = new QHBoxLayout(content); layout_->setContentsMargins(4, 2, 4, 0); layout_->setSpacing(0); layout_->addStretch(1);
    setWidget(content); setFixedHeight(104);
}
RibbonGroup *RibbonPage::addGroup(const QString &title) {
    auto g = new RibbonGroup(title, widget()); layout_->insertWidget(layout_->count() - 1, g); return g;
}
void RibbonPage::wheelEvent(QWheelEvent *event) {
    const int delta = event->angleDelta().y() ? event->angleDelta().y() : event->angleDelta().x();
    horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta / 2); event->accept();
}

// ---------------------------------------------------------------- table grid picker
namespace {
class TableGrid : public QWidget {
public:
    TableGrid(QMenu *menu, std::function<void(int, int)> pick) : menu_(menu), pick_(std::move(pick)) { setMouseTracking(true); setFixedSize(kPad * 2 + kCols * kCell, kPad * 2 + kHead + kRows * kCell); }
protected:
    void mouseMoveEvent(QMouseEvent *e) override { cellAt(e->position().toPoint()); update(); }
    void leaveEvent(QEvent *) override { r_ = c_ = 0; update(); }
    void mouseReleaseEvent(QMouseEvent *e) override { cellAt(e->position().toPoint()); if (r_ > 0 && c_ > 0) { const int r = r_, c = c_; menu_->close(); pick_(r, c); } }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing, false);
        p.setPen(iconDarkTheme() ? QColor(0xe6, 0xe6, 0xe6) : QColor(0x26, 0x26, 0x26)); p.drawText(QRect(kPad, 2, width() - 2 * kPad, kHead - 2), Qt::AlignVCenter | Qt::AlignLeft, r_ > 0 ? QStringLiteral("%1 \u00D7 %2").arg(c_).arg(r_) : tr("Chèn bảng"));
        for (int r = 0; r < kRows; ++r) for (int c = 0; c < kCols; ++c) {
            const QRect cell(kPad + c * kCell, kPad + kHead + r * kCell, kCell - 2, kCell - 2); const bool on = r < r_ && c < c_;
            const bool dk = iconDarkTheme(); p.setPen(on ? (dk ? QColor(0x7f, 0xb2, 0xff) : QColor(0x2b, 0x57, 0x9a)) : (dk ? QColor(0x5a, 0x60, 0x6b) : QColor(0xb0, 0xae, 0xac))); p.setBrush(on ? (dk ? QColor(0x35, 0x50, 0x7a) : QColor(0xcf, 0xe4, 0xfa)) : (dk ? QColor(0x1f, 0x23, 0x28) : QColor(0xff, 0xff, 0xff))); p.drawRect(cell);
        }
    }
private:
    void cellAt(const QPoint &pt) {
        const int c = (pt.x() - kPad) / kCell + 1, r = (pt.y() - kPad - kHead) / kCell + 1;
        r_ = pt.y() >= kPad + kHead ? qBound(0, r, kRows) : 0; c_ = pt.x() >= kPad ? qBound(0, c, kCols) : 0;
        if (r_ == 0 || c_ == 0) r_ = c_ = 0;
    }
    static constexpr int kCols = 10, kRows = 8, kCell = 20, kPad = 8, kHead = 20;
    QMenu *menu_; std::function<void(int, int)> pick_; int r_ = 0, c_ = 0;
};

class ColorGrid : public QWidget {
public:
    ColorGrid(QMenu *menu, std::function<void(const QColor &)> pick) : menu_(menu), pick_(std::move(pick)) {
        setMouseTracking(true);
        const QList<QColor> base{QColor("#c00000"), QColor("#ff0000"), QColor("#ffc000"), QColor("#ffff00"), QColor("#92d050"), QColor("#00b050"), QColor("#00b0f0"), QColor("#0070c0"), QColor("#002060"), QColor("#7030a0")};
        colors_ = {QColor("#000000"), QColor("#7f7f7f"), QColor("#ffffff"), QColor("#44546a"), QColor("#e7e6e6"), QColor("#4472c4"), QColor("#ed7d31"), QColor("#a5a5a5"), QColor("#ffc000"), QColor("#70ad47")};
        for (const auto &b : base) colors_.append(b);
        for (int shade : {180, 150}) for (const auto &b : base) colors_.append(b.lighter(shade));
        for (int shade : {130, 160}) for (const auto &b : base) colors_.append(b.darker(shade));
        setFixedSize(kPad * 2 + kCols * kCell, kPad * 2 + (colors_.size() / kCols) * kCell);
    }
protected:
    void mouseMoveEvent(QMouseEvent *e) override { hover_ = indexAt(e->position().toPoint()); update(); }
    void leaveEvent(QEvent *) override { hover_ = -1; update(); }
    void mouseReleaseEvent(QMouseEvent *e) override { const int i = indexAt(e->position().toPoint()); if (i >= 0) { const QColor c = colors_[i]; menu_->close(); pick_(c); } }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        for (int i = 0; i < colors_.size(); ++i) {
            const QRect r(kPad + (i % kCols) * kCell, kPad + (i / kCols) * kCell, kCell - 3, kCell - 3);
            p.setPen(i == hover_ ? QColor(0xe8, 0x8b, 0x00) : QColor(0xc8, 0xc6, 0xc4)); p.setBrush(colors_[i]); p.drawRect(r);
        }
    }
private:
    int indexAt(const QPoint &pt) const {
        const int c = (pt.x() - kPad) / kCell, r = (pt.y() - kPad) / kCell;
        if (pt.x() < kPad || pt.y() < kPad || c >= kCols) return -1; const int i = r * kCols + c; return i < colors_.size() ? i : -1;
    }
    static constexpr int kCols = 10, kCell = 20, kPad = 8;
    QMenu *menu_; std::function<void(const QColor &)> pick_; QList<QColor> colors_; int hover_ = -1;
};

class StyleTile : public QAbstractButton {
public:
    StyleTile(const QString &name, const QFont &font, const QColor &color, QWidget *parent) : QAbstractButton(parent), name_(name), font_(font), color_(color) { setCheckable(true); setFixedSize(66, 58); setFocusPolicy(Qt::NoFocus); setToolTip(name); }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.setRenderHint(QPainter::TextAntialiasing);
        const bool dark = iconDarkTheme(); // follows the Word dark mode, never the system palette
        p.setPen(isChecked() ? QColor(0x2b, 0x57, 0x9a) : (underMouse() ? QColor(0xc8, 0xc6, 0xc4) : Qt::transparent));
        p.setBrush(isChecked() ? QColor(dark ? 0x2d4a6e : 0xcfe4fa) : (underMouse() ? QColor(dark ? 0x3a3a3a : 0xedebe9) : Qt::transparent)); p.drawRect(rect().adjusted(1, 1, -2, -2));
        p.setFont(font_); p.setPen(color_.lightness() < 100 && dark ? QColor(0xe6e6e6) : color_); p.drawText(QRect(2, 6, width() - 4, 28), Qt::AlignCenter, QStringLiteral("AaBbCc"));
        QFont small = font(); small.setPointSizeF(8); p.setFont(small); p.setPen(dark ? QColor(0xc8c6c4) : QColor(0x605e5c)); p.drawText(QRect(2, 36, width() - 4, 18), Qt::AlignCenter, fontMetrics().elidedText(name_, Qt::ElideRight, width() - 6));
    }
    void enterEvent(QEnterEvent *) override { update(); }
    void leaveEvent(QEvent *) override { update(); }
private:
    QString name_; QFont font_; QColor color_;
};
} // namespace

QMenu *makeTableGridMenu(QWidget *parent, const std::function<void(int, int)> &pick, const std::function<void()> &custom) {
    auto menu = new QMenu(parent);
    auto grid = new QWidgetAction(menu); grid->setDefaultWidget(new TableGrid(menu, pick)); menu->addAction(grid);
    menu->addSeparator();
    auto dialog = menu->addAction(QObject::tr("Chèn bảng…")); dialog->setObjectName(QStringLiteral("wordInsertTableDialog")); QObject::connect(dialog, &QAction::triggered, menu, [custom] { custom(); });
    return menu;
}
QMenu *makeColorMenu(QWidget *parent, const std::function<void(const QColor &)> &pick, const QString &noneText, const std::function<void()> &none) {
    auto menu = new QMenu(parent);
    auto noneAction = menu->addAction(noneText); QObject::connect(noneAction, &QAction::triggered, menu, [none] { none(); });
    auto grid = new QWidgetAction(menu); grid->setDefaultWidget(new ColorGrid(menu, pick)); menu->addAction(grid);
    menu->addSeparator();
    auto more = menu->addAction(QObject::tr("Màu khác…")); QObject::connect(more, &QAction::triggered, menu, [pick, menu] { const QColor c = QColorDialog::getColor(Qt::black, menu->parentWidget() ? menu->parentWidget()->window() : nullptr, QObject::tr("Chọn màu")); if (c.isValid()) pick(c); });
    return menu;
}

QWidget *makeStyleGallery(QComboBox *styles, QWidget *parent) {
    auto host = new QFrame(parent); host->setObjectName(QStringLiteral("styleGallery"));
    auto row = new QHBoxLayout(host); row->setContentsMargins(0, 0, 0, 0); row->setSpacing(2);
    struct Look { double pt; bool bold, italic; QColor color; };
    const QList<Look> looks{{11, false, false, QColor("#222222")}, {15, false, false, QColor("#2f5496")}, {13, false, false, QColor("#2f5496")}, {12, false, false, QColor("#1f3763")}, {19, false, false, QColor("#222222")}, {11, false, false, QColor("#5a5a5a")}, {11, false, true, QColor("#404040")}};
    auto fontFor = [&](int i) { QFont f(QStringLiteral("Sans Serif")); f.setPointSizeF(looks[i].pt * 0.75 + 1.5); f.setBold(looks[i].bold || i == 1 || i == 3); f.setItalic(looks[i].italic); return f; };
    QList<StyleTile *> tiles; const int visible = qMin(4, styles->count());
    auto select = [styles](int i) { styles->setCurrentIndex(i); emit styles->activated(i); };
    for (int i = 0; i < visible; ++i) {
        auto t = new StyleTile(i == 0 ? QObject::tr("Thường") : styles->itemText(i), fontFor(i), looks[i].color, host); tiles.append(t); row->addWidget(t);
        QObject::connect(t, &QAbstractButton::clicked, host, [select, i] { select(i); });
    }
    auto more = new QToolButton(host); more->setObjectName(QStringLiteral("styleGalleryMore")); more->setText(QStringLiteral("\u25BE")); more->setToolTip(QObject::tr("Tất cả kiểu")); more->setAutoRaise(true); more->setFixedSize(16, 58); more->setFocusPolicy(Qt::NoFocus);
    auto menu = new QMenu(more); more->setMenu(menu); more->setPopupMode(QToolButton::InstantPopup);
    for (int i = 0; i < styles->count(); ++i) {
        auto a = menu->addAction(styles->itemText(i)); QFont f = fontFor(i); f.setPointSizeF(qMax(9.0, f.pointSizeF())); a->setFont(f);
        QObject::connect(a, &QAction::triggered, menu, [select, i] { select(i); });
    }
    row->addWidget(more);
    auto sync = [styles, tiles](int index) { for (int i = 0; i < tiles.size(); ++i) tiles[i]->setChecked(i == index); };
    QObject::connect(styles, &QComboBox::currentIndexChanged, host, sync); sync(styles->currentIndex());
    return host;
}

} // namespace Simhi::Word
