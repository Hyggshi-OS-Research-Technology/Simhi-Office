#include "OfficeHub/Hub.h"
#include "OfficeHub/SettingsWidget.h"
#include "Shared/EditorWindow.h"
#include "SimhiExcel/SheetWindow.h"
#include "SimhiPowerPoint/SlideWindow.h"
#include "SimhiWord/WordWindow.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStyle>
#include <QVBoxLayout>

namespace {

QPixmap makeAppBadge(const QString &letter, const QColor &bg, int size = 40) {
    QPixmap pm(size * 2, size * 2);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setBrush(bg);
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(QRectF(0, 0, size, size), size * 0.22, size * 0.22);
    QFont f(QStringLiteral("Sans Serif"));
    f.setPixelSize(int(size * 0.54));
    f.setBold(true);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(QRectF(0, 0, size, size), Qt::AlignCenter, letter);
    return pm;
}

class AppCard : public QFrame {
public:
    AppCard(const QString &letter, const QColor &accent, const QString &title, const QString &desc,
            std::function<void()> onClick, QWidget *parent = nullptr)
        : QFrame(parent), accent_(accent), onClick_(std::move(onClick)) {
        setObjectName("hubCard");
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_StyledBackground, true);
        setMinimumHeight(112);

        auto *lay = new QHBoxLayout(this);
        lay->setContentsMargins(20, 18, 20, 18);
        lay->setSpacing(14);

        auto *icon = new QLabel(this);
        icon->setFixedSize(44, 44);
        icon->setPixmap(makeAppBadge(letter, accent, 44));
        icon->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
        lay->addWidget(icon, 0, Qt::AlignVCenter);

        auto *textCol = new QVBoxLayout;
        textCol->setSpacing(4);
        auto *t = new QLabel(title, this);
        t->setObjectName("hubCardTitle");
        t->setTextFormat(Qt::PlainText);
        auto *d = new QLabel(desc, this);
        d->setObjectName("hubCardDesc");
        d->setTextFormat(Qt::PlainText);
        d->setWordWrap(true);
        textCol->addStretch();
        textCol->addWidget(t);
        textCol->addWidget(d);
        textCol->addStretch();
        lay->addLayout(textCol, 1);
        setDark(false);
    }
    void setDark(bool dark) {
        setStyleSheet(QStringLiteral(
            "QFrame#hubCard { background: %1; border: 1px solid %2; border-radius: 12px; border-top: 3px solid %3; }"
            "QFrame#hubCard:hover { background: %4; border-color: %3; }")
                          .arg(dark ? "#1e293b" : "#ffffff",
                               dark ? "#334155" : "#e2e8f0",
                               accent_.name(),
                               dark ? "#263348" : "#f8fafc"));
    }
protected:
    void mousePressEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton && onClick_) {
            onClick_();
            event->accept();
            return;
        }
        QFrame::mousePressEvent(event);
    }
private:
    QColor accent_;
    std::function<void()> onClick_;
};

QIcon iconForExtension(const QString &ext) {
    if (ext == "docx" || ext == "simhiword" || ext == "txt" || ext == "md" || ext == "markdown" || ext == "html" || ext == "htm")
        return QIcon(makeAppBadge(QStringLiteral("W"), QColor("#2b579a"), 28));
    if (ext == "csv" || ext == "tsv" || ext == "xlsx" || ext == "ods" || ext == "xls" || ext == "simhiexcel")
        return QIcon(makeAppBadge(QStringLiteral("X"), QColor("#217346"), 28));
    if (ext == "simhislides")
        return QIcon(makeAppBadge(QStringLiteral("P"), QColor("#c43e1c"), 28));
    return QIcon(makeAppBadge(QStringLiteral("S"), QColor("#475569"), 28));
}

} // namespace

Hub::Hub() {
    QSettings settings;
    darkMode_ = settings.value("hub/darkMode", false).toBool();

    setWindowTitle(tr("Simhi Office"));
    resize(1040, 680);
    setMinimumSize(780, 520);

    auto *root = new QWidget(this);
    root->setObjectName("hubRoot");
    auto *outer = new QHBoxLayout(root);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // ── Left Sidebar ──────────────────────────────────────────────────────
    auto *sidebar = new QFrame(root);
    sidebar->setObjectName("hubSidebar");
    sidebar->setFixedWidth(220);
    auto *sLay = new QVBoxLayout(sidebar);
    sLay->setContentsMargins(18, 24, 18, 20);
    sLay->setSpacing(8);

    auto *brandRow = new QHBoxLayout;
    brandRow->setSpacing(10);
    auto *logo = new QLabel(sidebar);
    logo->setFixedSize(34, 34);
    logo->setPixmap(makeAppBadge(QStringLiteral("S"), QColor("#2563eb"), 34));
    auto *brandName = new QLabel(QStringLiteral("Simhi Office"), sidebar);
    brandName->setObjectName("hubBrand");
    brandRow->addWidget(logo);
    brandRow->addWidget(brandName);
    brandRow->addStretch();
    sLay->addLayout(brandRow);
    sLay->addSpacing(22);

    homeNav_ = new QPushButton(tr("  Trang chủ"), sidebar);
    homeNav_->setObjectName("hubNavActive");
    homeNav_->setCursor(Qt::PointingHandCursor);
    connect(homeNav_, &QPushButton::clicked, this, [this] { setPage(0); });
    sLay->addWidget(homeNav_);

    auto addNav = [&](const QString &letter, const QColor &col, const QString &label, const QString &kind) {
        auto *b = new QPushButton(QStringLiteral("  ") + label, sidebar);
        b->setObjectName("hubNav");
        b->setIcon(QIcon(makeAppBadge(letter, col, 20)));
        b->setIconSize(QSize(20, 20));
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QPushButton::clicked, this, [this, kind] { launch(kind); });
        sLay->addWidget(b);
    };
    addNav(QStringLiteral("W"), QColor("#2b579a"), tr("Simhi Word"), QStringLiteral("word"));
    addNav(QStringLiteral("X"), QColor("#217346"), tr("Simhi Excel"), QStringLiteral("sheet"));
    addNav(QStringLiteral("P"), QColor("#c43e1c"), tr("Simhi PowerPoint"), QStringLiteral("slides"));

    sLay->addSpacing(12);
    auto *openBtn = new QPushButton(tr("  Mở tệp từ máy…"), sidebar);
    openBtn->setObjectName("hubOpenSidebar");
    openBtn->setCursor(Qt::PointingHandCursor);
    sLay->addWidget(openBtn);

    sLay->addStretch(1);

    settingsNav_ = new QPushButton(tr("  ⚙  Cài đặt"), sidebar);
    settingsNav_->setObjectName("hubNav");
    settingsNav_->setCursor(Qt::PointingHandCursor);
    connect(settingsNav_, &QPushButton::clicked, this, [this] { setPage(1); });
    sLay->addWidget(settingsNav_);

    sLay->addSpacing(6);
    auto *offlineBadge = new QLabel(tr("● Ngoại tuyến · Không cần tài khoản"), sidebar);
    offlineBadge->setObjectName("hubSidebarFoot");
    offlineBadge->setWordWrap(true);
    sLay->addWidget(offlineBadge);
    auto *verLabel = new QLabel(tr("Phiên bản 0.1"), sidebar);
    verLabel->setObjectName("hubSidebarVer");
    sLay->addWidget(verLabel);
    outer->addWidget(sidebar);

    // ── Stacked Pages ─────────────────────────────────────────────────────
    pages_ = new QStackedWidget(root);
    pages_->setObjectName("hubMain");

    // Page 0: Home
    auto *homePage = new QWidget(pages_);
    homePage->setObjectName("hubMain");
    auto *mLay = new QVBoxLayout(homePage);
    mLay->setContentsMargins(36, 32, 36, 26);
    mLay->setSpacing(16);

    auto *hero = new QLabel(tr("Ý tưởng của bạn, bắt đầu tại đây."), homePage);
    hero->setObjectName("hubHero");
    auto *subtitle = new QLabel(tr("Bộ ứng dụng văn phòng nhanh, riêng tư và hoạt động hoàn toàn ngoại tuyến."), homePage);
    subtitle->setObjectName("hubSubtitle");
    mLay->addWidget(hero);
    mLay->addWidget(subtitle);
    mLay->addSpacing(6);

    auto *createLabel = new QLabel(tr("Tạo mới"), homePage);
    createLabel->setObjectName("hubSection");
    mLay->addWidget(createLabel);

    auto *cards = new QHBoxLayout;
    cards->setSpacing(16);
    cards->addWidget(new AppCard(QStringLiteral("W"), QColor("#2b579a"), tr("Word"), tr("Soạn thảo tài liệu, DOCX & PDF"), [this] { launch(QStringLiteral("word")); }, homePage), 1);
    cards->addWidget(new AppCard(QStringLiteral("X"), QColor("#217346"), tr("Excel"), tr("Bảng tính, công thức & CSV"), [this] { launch(QStringLiteral("sheet")); }, homePage), 1);
    cards->addWidget(new AppCard(QStringLiteral("P"), QColor("#c43e1c"), tr("PowerPoint"), tr("Phác thảo trang trình chiếu"), [this] { launch(QStringLiteral("slides")); }, homePage), 1);
    mLay->addLayout(cards);
    mLay->addSpacing(10);

    auto *rHeader = new QHBoxLayout;
    auto *rLabel = new QLabel(tr("Tài liệu gần đây"), homePage);
    rLabel->setObjectName("hubSection");
    rHeader->addWidget(rLabel);
    rHeader->addStretch();

    search_ = new QLineEdit(homePage);
    search_->setObjectName("hubSearch");
    search_->setPlaceholderText(tr("Lọc tài liệu gần đây…"));
    search_->setClearButtonEnabled(true);
    search_->setFixedWidth(220);
    rHeader->addWidget(search_);

    auto *clearBtn = new QPushButton(tr("Xóa lịch sử"), homePage);
    clearBtn->setObjectName("hubGhostBtn");
    clearBtn->setCursor(Qt::PointingHandCursor);
    rHeader->addWidget(clearBtn);
    mLay->addLayout(rHeader);

    recent_ = new QListWidget(homePage);
    recent_->setObjectName("hubRecentList");
    recent_->setIconSize(QSize(28, 28));
    recent_->setToolTip(tr("Nhấp đúp để mở tài liệu"));
    mLay->addWidget(recent_, 1);
    pages_->addWidget(homePage);

    // Page 1: Full Settings Center (Global + Application Settings)
    settings_ = new SettingsWidget(pages_);
    connect(settings_, &SettingsWidget::themeChanged, this, [this](bool dark) {
        darkMode_ = dark;
        applyTheme(dark);
    });
    connect(settings_, &SettingsWidget::recentCleared, this, [this] {
        refreshRecent(search_ ? search_->text() : QString());
    });
    pages_->addWidget(settings_);
    outer->addWidget(pages_, 1);
    setCentralWidget(root);

    // Connections
    connect(openBtn, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(
            this, tr("Mở tài liệu"), {},
            tr("Tệp được hỗ trợ (*.simhiword *.docx *.txt *.md *.html *.htm *.xlsx *.ods *.xls *.tsv *.simhiexcel *.csv *.simhislides)"));
        if (!path.isEmpty()) launch({}, path);
    });
    connect(search_, &QLineEdit::textChanged, this, [this](const QString &t) { refreshRecent(t); });
    connect(clearBtn, &QPushButton::clicked, this, [this] {
        QSettings().remove("recent");
        refreshRecent(search_->text());
    });
    connect(recent_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        const QString p = item->data(Qt::UserRole).toString();
        if (!p.isEmpty()) launch({}, p);
    });

    applyTheme(darkMode_);
    refreshRecent();
}

void Hub::setPage(int index) {
    if (!pages_) return;
    pages_->setCurrentIndex(index);
    if (homeNav_) homeNav_->setObjectName(index == 0 ? "hubNavActive" : "hubNav");
    if (settingsNav_) settingsNav_->setObjectName(index == 1 ? "hubNavActive" : "hubNav");
    if (homeNav_) { homeNav_->style()->unpolish(homeNav_); homeNav_->style()->polish(homeNav_); }
    if (settingsNav_) { settingsNav_->style()->unpolish(settingsNav_); settingsNav_->style()->polish(settingsNav_); }
}

void Hub::applyTheme(bool dark) {
    const QString bg = dark ? "#0f172a" : "#f8fafc";
    const QString fg = dark ? "#f1f5f9" : "#0f172a";
    const QString sub = dark ? "#94a3b8" : "#64748b";
    const QString panelBg = dark ? "#1e293b" : "#ffffff";
    const QString line = dark ? "#334155" : "#e2e8f0";
    const QString itemHover = dark ? "#293548" : "#f1f5f9";
    const QString itemSel = dark ? "#1e3a8a" : "#eff6ff";
    const QString itemSelFg = dark ? "#ffffff" : "#1e3a8a";

    {
        QPalette pal;
        pal.setColor(QPalette::Window, QColor(bg));
        pal.setColor(QPalette::WindowText, QColor(fg));
        pal.setColor(QPalette::Base, QColor(panelBg));
        pal.setColor(QPalette::AlternateBase, QColor(bg));
        pal.setColor(QPalette::Text, QColor(fg));
        pal.setColor(QPalette::Button, QColor(panelBg));
        pal.setColor(QPalette::ButtonText, QColor(fg));
        pal.setColor(QPalette::Highlight, QColor(itemSel));
        pal.setColor(QPalette::HighlightedText, QColor(itemSelFg));
        pal.setColor(QPalette::ToolTipBase, QColor(panelBg));
        pal.setColor(QPalette::ToolTipText, QColor(fg));
        qApp->setPalette(pal);
    }

    qApp->setStyleSheet(QStringLiteral(R"(
        QWidget#hubRoot, QWidget#hubMain { background: @bg@; color: @fg@; }
        QFrame#hubSidebar { background: #1e293b; border: none; }
        QLabel#hubBrand { color: #ffffff; font-size: 15px; font-weight: 700; background: transparent; }
        QLabel#hubSidebarFoot { color: #4ade80; font-size: 11px; background: transparent; }
        QLabel#hubSidebarVer { color: #94a3b8; font-size: 11px; background: transparent; }
        QPushButton#hubNavActive, QPushButton#hubNav, QPushButton#hubOpenSidebar {
            text-align: left; padding: 9px 12px; border-radius: 7px; border: none; font-size: 13px;
        }
        QPushButton#hubNavActive { background: #334155; color: #ffffff; font-weight: 600; }
        QPushButton#hubNav { background: transparent; color: #cbd5e1; }
        QPushButton#hubNav:hover { background: #293548; color: #ffffff; }
        QPushButton#hubOpenSidebar { background: #2563eb; color: #ffffff; font-weight: 600; text-align: center; }
        QPushButton#hubOpenSidebar:hover { background: #1d4ed8; }
        QLabel#hubHero { color: @fg@; font-size: 26px; font-weight: 700; background: transparent; }
        QLabel#hubSubtitle { color: @sub@; font-size: 13px; background: transparent; }
        QLabel#hubSection { color: @fg@; font-size: 14px; font-weight: 700; background: transparent; }
        QLabel#hubCardTitle { color: @fg@; font-size: 16px; font-weight: 700; background: transparent; border: none; }
        QLabel#hubCardDesc { color: @sub@; font-size: 12px; background: transparent; border: none; }
        QFrame#hubSettingsPanel { background: @panelBg@; border: 1px solid @line@; border-radius: 12px; }
        QFrame#hubSettingsPanel QLabel, QFrame#hubSettingsPanel QCheckBox { color: @fg@; background: transparent; font-size: 13px; }
        QFrame#hubSettingsPanel QComboBox, QFrame#hubSettingsPanel QSpinBox { background: @panelBg@; color: @fg@; border: 1px solid @line@; border-radius: 6px; padding: 5px 10px; min-height: 22px; }
        QFrame#hubSettingsPanel QComboBox:hover, QFrame#hubSettingsPanel QSpinBox:hover { border-color: #2563eb; }
        QFrame#hubSettingsPanel QComboBox::drop-down { border: none; width: 24px; }
        QFrame#hubSettingsPanel QComboBox QFrame { background: @panelBg@; border: 1px solid @line@; margin: 0; padding: 0; }
        QFrame#hubSettingsPanel QComboBox QAbstractItemView {
            background: @panelBg@;
            color: @fg@;
            border: 1px solid @line@;
            selection-background-color: @itemSel@;
            selection-color: @itemSelFg@;
            outline: none;
            padding: 0;
            margin: 0;
        }
        QFrame#hubSettingsPanel QComboBox QAbstractItemView::item {
            padding: 6px 10px;
            min-height: 22px;
            background: @panelBg@;
            color: @fg@;
        }
        QFrame#hubSettingsPanel QComboBox QAbstractItemView::item:hover,
        QFrame#hubSettingsPanel QComboBox QAbstractItemView::item:selected {
            background: @itemSel@;
            color: @itemSelFg@;
        }
        QLineEdit#hubSearch { background: @panelBg@; color: @fg@; border: 1px solid @line@; border-radius: 6px; padding: 5px 10px; font-size: 12px; }
        QLineEdit#hubSearch:focus { border-color: #2563eb; }
        QPushButton#hubGhostBtn { background: transparent; color: @sub@; border: 1px solid @line@; border-radius: 6px; padding: 5px 12px; font-size: 12px; }
        QPushButton#hubGhostBtn:hover { background: @itemHover@; color: @fg@; }
        QListWidget#hubRecentList { background: @panelBg@; border: 1px solid @line@; border-radius: 10px; padding: 6px; outline: none; }
        QListWidget#hubRecentList::item { padding: 10px 12px; border-radius: 7px; color: @fg@; }
        QListWidget#hubRecentList::item:hover { background: @itemHover@; }
        QListWidget#hubRecentList::item:selected { background: @itemSel@; color: @itemSelFg@; }
    )")
        .replace("@bg@", bg)
        .replace("@fg@", fg)
        .replace("@sub@", sub)
        .replace("@panelBg@", panelBg)
        .replace("@line@", line)
        .replace("@itemHover@", itemHover)
        .replace("@itemSel@", itemSel)
        .replace("@itemSelFg@", itemSelFg));

    for (auto *f : findChildren<QFrame *>(QStringLiteral("hubCard")))
        static_cast<AppCard *>(f)->setDark(dark);
    if (settings_) settings_->applyTheme(dark);

    // Propagate theme live to any open Word, Excel, or PowerPoint windows
    for (QWidget *w : qApp->topLevelWidgets()) {
        if (auto *ww = dynamic_cast<WordWindow *>(w)) ww->setDarkMode(dark);
        else if (auto *sw = dynamic_cast<SheetWindow *>(w)) sw->setDarkMode(dark);
        else if (auto *pw = dynamic_cast<SlideWindow *>(w)) pw->setDarkMode(dark);
    }
}

void Hub::launch(const QString &kind, const QString &path) {
    QString type = kind;
    if (!path.isEmpty()) {
        const auto ext = QFileInfo(path).suffix().toLower();
        if (ext == "txt" || ext == "simhiword" || ext == "docx" || ext == "md" || ext == "markdown" || ext == "html" || ext == "htm")
            type = QStringLiteral("word");
        else if (ext == "csv" || ext == "tsv" || ext == "xlsx" || ext == "simhiexcel")
            type = QStringLiteral("sheet");
        else if (ext == "simhislides")
            type = QStringLiteral("slides");
        else {
            QMessageBox::warning(this, tr("Không hỗ trợ"), tr("Định dạng này chưa được hỗ trợ."));
            return;
        }
    }
    auto callback = [this](const QString &p) { remember(p); };
    EditorWindow *window = nullptr;
    if (type == "word") window = new WordWindow(callback);
    else if (type == "sheet") window = new SheetWindow(callback);
    else if (type == "slides") window = new SlideWindow(callback);
    if (!window) return;
    window->setAttribute(Qt::WA_DeleteOnClose);
    if (!path.isEmpty() && !window->openPath(path)) {
        delete window;
        return;
    }
    window->show();
}

void Hub::remember(const QString &path) {
    QSettings settings;
    if (!settings.value("hub/rememberRecent", true).toBool()) return;
    const int maxRecent = settings.value("hub/maxRecent", 10).toInt();
    auto paths = settings.value("recent").toStringList();
    const auto absolute = QFileInfo(path).absoluteFilePath();
    paths.removeAll(absolute);
    paths.prepend(absolute);
    while (paths.size() > maxRecent) paths.removeLast();
    settings.setValue("recent", paths);
    refreshRecent(search_ ? search_->text() : QString());
}

void Hub::refreshRecent(const QString &filter) {
    recent_->clear();
    const auto paths = QSettings().value("recent").toStringList();
    int shown = 0;
    for (const auto &path : paths) {
        const QFileInfo fi(path);
        if (!filter.isEmpty() && !fi.fileName().contains(filter, Qt::CaseInsensitive) && !path.contains(filter, Qt::CaseInsensitive))
            continue;
        auto *item = new QListWidgetItem(
            iconForExtension(fi.suffix().toLower()),
            fi.fileName() + QStringLiteral("\n") + fi.absolutePath(),
            recent_);
        item->setData(Qt::UserRole, path);
        item->setToolTip(path);
        ++shown;
    }
    if (shown == 0) {
        auto *item = new QListWidgetItem(
            paths.isEmpty() ? tr("Chưa có tài liệu gần đây. Hãy chọn một ứng dụng ở trên để bắt đầu.")
                            : tr("Không tìm thấy tài liệu nào khớp với bộ lọc."),
            recent_);
        item->setFlags(Qt::NoItemFlags);
    }
}
