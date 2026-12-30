#include "OfficeHub/SettingsWidget.h"
#include "Core/I18n.h"
#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPalette>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {

QComboBox *makeCombo(const QStringList &items, const QString &key, const QString &defaultVal, QWidget *parent) {
    auto *cb = new QComboBox(parent);
    cb->addItems(items);
    const QString saved = QSettings().value(key, defaultVal).toString();
    const int idx = items.indexOf(saved);
    cb->setCurrentIndex(idx >= 0 ? idx : 0);
    QObject::connect(cb, &QComboBox::currentTextChanged, cb, [key](const QString &t) {
        QSettings().setValue(key, t);
    });
    return cb;
}

QCheckBox *makeCheck(const QString &text, const QString &key, bool defaultVal, QWidget *parent) {
    auto *chk = new QCheckBox(text, parent);
    chk->setChecked(QSettings().value(key, defaultVal).toBool());
    QObject::connect(chk, &QCheckBox::toggled, chk, [key](bool on) {
        QSettings().setValue(key, on);
    });
    return chk;
}

QLineEdit *makeEdit(const QString &key, const QString &defaultVal, const QString &placeholder, QWidget *parent) {
    auto *le = new QLineEdit(QSettings().value(key, defaultVal).toString(), parent);
    le->setPlaceholderText(placeholder);
    QObject::connect(le, &QLineEdit::editingFinished, le, [le, key] {
        QSettings().setValue(key, le->text());
    });
    return le;
}

QSpinBox *makeSpin(const QString &key, int minV, int maxV, int defaultVal, const QString &suffix, QWidget *parent) {
    auto *sp = new QSpinBox(parent);
    sp->setRange(minV, maxV);
    sp->setValue(QSettings().value(key, defaultVal).toInt());
    if (!suffix.isEmpty()) sp->setSuffix(suffix);
    QObject::connect(sp, QOverload<int>::of(&QSpinBox::valueChanged), sp, [key](int v) {
        QSettings().setValue(key, v);
    });
    return sp;
}

QLabel *pageHeader(const QString &title, const QString &subtitle, QVBoxLayout *lay, QWidget *parent) {
    auto *t = new QLabel(title, parent);
    t->setObjectName("setPageTitle");
    lay->addWidget(t);
    if (!subtitle.isEmpty()) {
        auto *s = new QLabel(subtitle, parent);
        s->setObjectName("setPageSub");
        s->setWordWrap(true);
        lay->addWidget(s);
    }
    return t;
}

} // namespace

SettingsWidget::SettingsWidget(QWidget *parent) : QWidget(parent) {
    setObjectName("settingsRoot");
    darkMode_ = QSettings().value("hub/darkMode", false).toBool();

    auto *outer = new QHBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // ── Settings Sub-sidebar ──────────────────────────────────────────────
    auto *side = new QFrame(this);
    side->setObjectName("setSidebar");
    side->setFixedWidth(230);
    auto *sLay = new QVBoxLayout(side);
    sLay->setContentsMargins(14, 22, 14, 16);
    sLay->setSpacing(10);

    auto *title = new QLabel(tr("Cài đặt"), side);
    title->setObjectName("setSideTitle");
    sLay->addWidget(title);

    search_ = new QLineEdit(side);
    search_->setObjectName("setSearch");
    search_->setPlaceholderText(tr("Tìm cài đặt…"));
    search_->setClearButtonEnabled(true);
    connect(search_, &QLineEdit::textChanged, this, &SettingsWidget::filterCategories);
    sLay->addWidget(search_);

    nav_ = new QListWidget(side);
    nav_->setObjectName("setNav");
    nav_->setFrameShape(QFrame::NoFrame);
    sLay->addWidget(nav_, 1);

    outer->addWidget(side);

    // ── Stacked Content ───────────────────────────────────────────────────
    stack_ = new QStackedWidget(this);
    stack_->setObjectName("setContent");
    outer->addWidget(stack_, 1);

    const QList<QPair<QString, QWidget *>> pages = {
        {tr("Chung (General)"), buildGeneralPage()},
        {tr("Lưu (Save)"), buildSavePage()},
        {tr("Ngôn ngữ (Language)"), buildLanguagePage()},
        {tr("Kiểm tra (Proofing)"), buildProofingPage()},
        {tr("Trợ năng (Accessibility)"), buildAccessibilityPage()},
        {tr("Nâng cao (Advanced)"), buildAdvancedPage()},
        {tr("Tùy chỉnh Ribbon"), buildRibbonPage()},
        {tr("Bảo mật (Trust Center)"), buildTrustCenterPage()},
        {tr("Phím tắt (Shortcuts)"), buildShortcutsPage()},
        {tr("Tiện ích mở rộng"), buildExtensionsPage()},
        {tr("Cài đặt từng ứng dụng"), buildAppSettingsPage()},
        {tr("Về Simhi Office"), buildAboutPage()},
    };

    for (const auto &p : pages) {
        nav_->addItem(p.first);
        stack_->addWidget(wrapScroll(p.second));
    }

    connect(nav_, &QListWidget::currentRowChanged, stack_, &QStackedWidget::setCurrentIndex);
    nav_->setCurrentRow(0);
    applyTheme(darkMode_);
}

void SettingsWidget::filterCategories(const QString &text) {
    for (int i = 0; i < nav_->count(); ++i) {
        auto *item = nav_->item(i);
        item->setHidden(!text.isEmpty() && !item->text().contains(text, Qt::CaseInsensitive));
    }
}

QWidget *SettingsWidget::wrapScroll(QWidget *inner) {
    inner->setObjectName("setPageBody");
    inner->setAttribute(Qt::WA_StyledBackground, true);
    auto *sa = new QScrollArea(this);
    sa->setObjectName("setScroll");
    sa->setWidgetResizable(true);
    sa->setFrameShape(QFrame::NoFrame);
    sa->viewport()->setObjectName("setViewport");
    sa->viewport()->setAttribute(Qt::WA_StyledBackground, true);
    sa->setWidget(inner);
    return sa;
}

QWidget *SettingsWidget::makeSectionCard(const QString &title, const QString &desc) {
    auto *card = new QFrame(this);
    card->setObjectName("setCard");
    auto *lay = new QVBoxLayout(card);
    lay->setContentsMargins(20, 16, 20, 18);
    lay->setSpacing(10);
    auto *t = new QLabel(title, card);
    t->setObjectName("setCardTitle");
    lay->addWidget(t);
    if (!desc.isEmpty()) {
        auto *d = new QLabel(desc, card);
        d->setObjectName("setCardDesc");
        d->setWordWrap(true);
        lay->addWidget(d);
    }
    return card;
}

// 1. General
QWidget *SettingsWidget::buildGeneralPage() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(28, 24, 28, 24);
    lay->setSpacing(14);
    pageHeader(tr("Chung (General)"), tr("Cài đặt toàn cục (Global Settings) áp dụng cho toàn bộ Simhi Office."), lay, w);

    auto *appCard = makeSectionCard(tr("Giao diện & Chủ đề"));
    auto *f1 = new QFormLayout;
    f1->setSpacing(10);
    auto *themeBox = new QComboBox(appCard);
    themeBox->addItems({tr("Sáng (Mặc định)"), tr("Tối"), tr("Theo hệ thống")});
    const int savedMode = QSettings().value("hub/themeMode", darkMode_ ? 1 : 0).toInt();
    themeBox->setCurrentIndex(savedMode);
    connect(themeBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        QSettings().setValue("hub/themeMode", idx);
        const bool isDark = (idx == 1);
        QSettings().setValue("hub/darkMode", isDark);
        darkMode_ = isDark;
        applyTheme(isDark);
        emit themeChanged(isDark);
    });
    f1->addRow(tr("Giao diện ứng dụng:"), themeBox);
    f1->addRow(tr("Màu nhấn (Theme):"), makeCombo({tr("Xanh Office (Mặc định)"), tr("Xanh dương Word"), tr("Xanh lá Excel"), tr("Cam PowerPoint"), tr("Tím than")}, "global/accent", tr("Xanh Office (Mặc định)"), appCard));
    f1->addRow(tr("ScreenTips:"), makeCombo({tr("Hiển thị mô tả đầy đủ"), tr("Không hiển thị mô tả chi tiết"), tr("Tắt ScreenTips")}, "global/screenTips", tr("Hiển thị mô tả đầy đủ"), appCard));
    static_cast<QVBoxLayout *>(appCard->layout())->addLayout(f1);
    lay->addWidget(appCard);

    auto *startCard = makeSectionCard(tr("Tùy chỉnh khởi động"));
    auto *f2 = new QFormLayout;
    f2->setSpacing(10);
    f2->addRow(tr("Khi mở Simhi Office:"), makeCombo({tr("Mở trang chủ Hub"), tr("Mở lại tài liệu gần nhất"), tr("Tạo tài liệu trống mới")}, "global/startupAction", tr("Mở trang chủ Hub"), startCard));
    f2->addRow(tr("Lịch sử mở tệp:"), makeCheck(tr("Ghi nhớ danh sách tài liệu gần đây"), "hub/rememberRecent", true, startCard));
    f2->addRow(tr("Số tệp gần đây tối đa:"), makeSpin("hub/maxRecent", 3, 50, 10, {}, startCard));
    auto *clearBtn = new QPushButton(tr("Xóa toàn bộ tài liệu gần đây"), startCard);
    clearBtn->setObjectName("setBtn");
    connect(clearBtn, &QPushButton::clicked, this, [this] {
        QSettings().remove("recent");
        emit recentCleared();
        QMessageBox::information(this, tr("Cài đặt"), tr("Đã xóa danh sách tài liệu gần đây."));
    });
    f2->addRow(tr("Dữ liệu lịch sử:"), clearBtn);
    static_cast<QVBoxLayout *>(startCard->layout())->addLayout(f2);
    lay->addWidget(startCard);

    auto *perCard = makeSectionCard(tr("Cá nhân hóa (Personalization)"));
    auto *f3 = new QFormLayout;
    f3->setSpacing(10);
    f3->addRow(tr("Tên người dùng:"), makeEdit("global/userName", tr("Người dùng Simhi"), tr("Dùng cho tác giả tài liệu & ghi chú"), perCard));
    f3->addRow(tr("Chữ viết tắt:"), makeEdit("global/userInitials", QStringLiteral("SO"), tr("Vd: SO"), perCard));
    static_cast<QVBoxLayout *>(perCard->layout())->addLayout(f3);
    lay->addWidget(perCard);

    lay->addStretch(1);
    return w;
}

// 2. Save
QWidget *SettingsWidget::buildSavePage() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(28, 24, 28, 24);
    lay->setSpacing(14);
    pageHeader(tr("Lưu (Save)"), tr("Cấu hình đường dẫn lưu mặc định, định dạng tệp và cơ chế tự động khôi phục."), lay, w);

    auto *card = makeSectionCard(tr("Tự động lưu & Khôi phục"));
    auto *f = new QFormLayout;
    f->setSpacing(10);
    f->addRow(tr("AutoSave:"), makeCheck(tr("Tự động lưu thay đổi định kỳ khi đang mở tệp"), "save/autoSave", true, card));
    f->addRow(tr("AutoRecover:"), makeCheck(tr("Lưu bản khôi phục phòng sự cố mất điện / treo máy"), "save/autoRecover", true, card));
    f->addRow(tr("Thời gian lưu khôi phục:"), makeSpin("save/recoverMinutes", 1, 60, 5, tr(" phút"), card));
    static_cast<QVBoxLayout *>(card->layout())->addLayout(f);
    lay->addWidget(card);

    auto *locCard = makeSectionCard(tr("Vị trí & Định dạng mặc định"));
    auto *f2 = new QFormLayout;
    f2->setSpacing(10);

    const QString docsDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    auto *locRow = new QHBoxLayout;
    auto *locEdit = makeEdit("save/defaultDir", docsDir, docsDir, locCard);
    auto *browse = new QPushButton(tr("Chọn…"), locCard);
    browse->setObjectName("setBtn");
    connect(browse, &QPushButton::clicked, locCard, [this, locEdit] {
        const QString d = QFileDialog::getExistingDirectory(this, tr("Chọn thư mục lưu mặc định"), locEdit->text());
        if (!d.isEmpty()) { locEdit->setText(d); QSettings().setValue("save/defaultDir", d); }
    });
    locRow->addWidget(locEdit, 1);
    locRow->addWidget(browse);
    f2->addRow(tr("Thư mục lưu mặc định:"), locRow);

    f2->addRow(tr("Định dạng mặc định Word:"), makeCombo({".docx", ".simhiword", ".pdf", ".html", ".md", ".txt"}, "save/wordFormat", ".docx", locCard));
    f2->addRow(tr("Định dạng mặc định Excel:"), makeCombo({".xlsx", ".simhiexcel", ".csv", ".ods", ".xls", ".tsv"}, "save/excelFormat", ".xlsx", locCard));
    f2->addRow(tr("Định dạng mặc định PowerPoint:"), makeCombo({".simhislides", ".pptx", ".odp", ".pdf"}, "save/pptFormat", ".simhislides", locCard));
    static_cast<QVBoxLayout *>(locCard->layout())->addLayout(f2);
    lay->addWidget(locCard);

    lay->addStretch(1);
    return w;
}

// 3. Language
QWidget *SettingsWidget::buildLanguagePage() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(28, 24, 28, 24);
    lay->setSpacing(14);
    pageHeader(tr("Ngôn ngữ (Language)"), tr("Cấu hình ngôn ngữ hiển thị, soạn thảo và kiểm tra chính tả."), lay, w);

    auto *card = makeSectionCard(tr("Tùy chọn ngôn ngữ"));
    auto *f = new QFormLayout;
    f->setSpacing(10);
    auto *displayLang = makeCombo({tr("Tiếng Việt (vi-VN)"), "English (en-US)"}, "lang/display", tr("Tiếng Việt (vi-VN)"), card);
    connect(displayLang, &QComboBox::currentTextChanged, this, [this](const QString &t) {
        Simhi::I18n::applyLanguage(t);
        QMessageBox::information(this, tr("Đổi ngôn ngữ"),
            tr("Vui lòng khởi động lại Simhi Office để áp dụng ngôn ngữ mới cho toàn bộ giao diện."));
    });
    f->addRow(tr("Ngôn ngữ hiển thị:"), displayLang);
    f->addRow(tr("Ngôn ngữ soạn thảo:"), makeCombo({tr("Tiếng Việt"), "English", tr("Song ngữ Việt / Anh")}, "lang/authoring", tr("Tiếng Việt"), card));
    f->addRow(tr("Ngôn ngữ kiểm lỗi:"), makeCombo({tr("Tự động nhận diện"), tr("Tiếng Việt"), "English (US)"}, "lang/proofing", tr("Tự động nhận diện"), card));
    f->addRow(tr("Kiểm tra chính tả:"), makeCheck(tr("Bật kiểm tra chính tả theo thời gian thực"), "lang/spellCheck", true, card));
    static_cast<QVBoxLayout *>(card->layout())->addLayout(f);
    lay->addWidget(card);

    lay->addStretch(1);
    return w;
}

// 4. Proofing
QWidget *SettingsWidget::buildProofingPage() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(28, 24, 28, 24);
    lay->setSpacing(14);
    pageHeader(tr("Kiểm tra (Proofing)"), tr("Thiết lập chính tả, ngữ pháp, tự động sửa lỗi và từ điển tùy chỉnh."), lay, w);

    auto *c1 = makeSectionCard(tr("Chính tả & Ngữ pháp"));
    auto *v1 = static_cast<QVBoxLayout *>(c1->layout());
    v1->addWidget(makeCheck(tr("Kiểm tra lỗi chính tả khi gõ"), "proofing/spelling", true, c1));
    v1->addWidget(makeCheck(tr("Đánh dấu lỗi ngữ pháp cơ bản"), "proofing/grammar", true, c1));
    v1->addWidget(makeCheck(tr("Bỏ qua từ viết HOA hoàn toàn"), "proofing/ignoreCaps", true, c1));
    v1->addWidget(makeCheck(tr("Bỏ qua từ chứa chữ số"), "proofing/ignoreDigits", true, c1));
    v1->addWidget(makeCheck(tr("Bỏ qua địa chỉ Internet && đường dẫn tệp"), "proofing/ignoreUrls", true, c1));
    lay->addWidget(c1);

    auto *c2 = makeSectionCard(tr("AutoCorrect (Tự động sửa lỗi)"));
    auto *v2 = static_cast<QVBoxLayout *>(c2->layout());
    v2->addWidget(makeCheck(tr("Tự động viết hoa chữ cái đầu câu"), "proofing/capSentence", true, c2));
    v2->addWidget(makeCheck(tr("Tự động sửa hai chữ cái đầu viết HOA"), "proofing/fixTwoCaps", false, c2));
    v2->addWidget(makeCheck(tr("Chuyển dấu ngoặc thẳng sang ngoặc cong thông minh"), "proofing/smartQuotes", false, c2));
    lay->addWidget(c2);

    auto *c3 = makeSectionCard(tr("Từ điển tùy chỉnh (Custom Dictionaries)"));
    auto *list = new QListWidget(c3);
    list->setMaximumHeight(120);
    list->addItems(QSettings().value("proofing/customWords").toStringList());
    auto *btnRow = new QHBoxLayout;
    auto *addBtn = new QPushButton(tr("Thêm từ…"), c3); addBtn->setObjectName("setBtn");
    auto *delBtn = new QPushButton(tr("Xóa từ đã chọn"), c3); delBtn->setObjectName("setBtn");
    connect(addBtn, &QPushButton::clicked, c3, [this, list] {
        bool ok = false;
        const QString word = QInputDialog::getText(this, tr("Thêm vào từ điển"), tr("Từ mới:"), QLineEdit::Normal, {}, &ok).trimmed();
        if (!ok || word.isEmpty()) return;
        list->addItem(word);
        QStringList all; for (int i = 0; i < list->count(); ++i) all << list->item(i)->text();
        QSettings().setValue("proofing/customWords", all);
    });
    connect(delBtn, &QPushButton::clicked, c3, [list] {
        delete list->currentItem();
        QStringList all; for (int i = 0; i < list->count(); ++i) all << list->item(i)->text();
        QSettings().setValue("proofing/customWords", all);
    });
    btnRow->addWidget(addBtn); btnRow->addWidget(delBtn); btnRow->addStretch();
    static_cast<QVBoxLayout *>(c3->layout())->addWidget(list);
    static_cast<QVBoxLayout *>(c3->layout())->addLayout(btnRow);
    lay->addWidget(c3);

    lay->addStretch(1);
    return w;
}

// 5. Accessibility
QWidget *SettingsWidget::buildAccessibilityPage() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(28, 24, 28, 24);
    lay->setSpacing(14);
    pageHeader(tr("Trợ năng (Accessibility)"), tr("Các hỗ trợ đọc màn hình, điều hướng bàn phím và hiển thị dễ nhìn."), lay, w);

    auto *c = makeSectionCard(tr("Hỗ trợ người dùng"));
    auto *v = static_cast<QVBoxLayout *>(c->layout());
    v->addWidget(makeCheck(tr("Tương thích trình đọc màn hình (Screen Reader)"), "a11y/screenReader", false, c));
    v->addWidget(makeCheck(tr("Bật điều hướng bàn phím đầy đủ (Focus ring rõ hơn)"), "a11y/keyboardNav", true, c));
    v->addWidget(makeCheck(tr("Giữ trình kiểm tra trợ năng (Accessibility Checker) chạy nền"), "a11y/checker", false, c));
    v->addWidget(makeCheck(tr("Bật phụ đề && gợi ý trực quan khi trình chiếu"), "a11y/subtitles", false, c));
    v->addWidget(makeCheck(tr("Chế độ tương phản cao"), "a11y/highContrast", false, c));
    v->addWidget(makeCheck(tr("Giảm hiệu ứng chuyển động"), "a11y/reducedMotion", false, c));
    auto *f = new QFormLayout;
    f->addRow(tr("Cỡ chữ giao diện:"), makeCombo({tr("Chuẩn (100%)"), tr("Lớn (115%)"), tr("Rất lớn (130%)")}, "a11y/uiScale", tr("Chuẩn (100%)"), c));
    v->addLayout(f);
    lay->addWidget(c);

    lay->addStretch(1);
    return w;
}

// 6. Advanced
QWidget *SettingsWidget::buildAdvancedPage() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(28, 24, 28, 24);
    lay->setSpacing(14);
    pageHeader(tr("Nâng cao (Advanced)"), tr("Tùy chỉnh chuyên sâu về chỉnh sửa, hiển thị, in ấn và hiệu năng."), lay, w);

    auto *c1 = makeSectionCard(tr("Chỉnh sửa & Sao chép (Editing / Cut, Copy & Paste)"));
    auto *v1 = static_cast<QVBoxLayout *>(c1->layout());
    v1->addWidget(makeCheck(tr("Nhấn Enter để di chuyển xuống ô bên dưới (Excel)"), "adv/enterMovesDown", true, c1));
    v1->addWidget(makeCheck(tr("Cho phép gõ đè vùng văn bản đang chọn"), "adv/typingReplaces", true, c1));
    v1->addWidget(makeCheck(tr("Hiển thị nút tùy chọn Dán (Paste Options)"), "adv/pasteOptions", true, c1));
    auto *f1 = new QFormLayout;
    f1->addRow(tr("Dán mặc định từ ứng dụng khác:"), makeCombo({tr("Giữ nguyên định dạng nguồn"), tr("Khớp với định dạng đích"), tr("Chỉ dán văn bản thuần")}, "adv/defaultPaste", tr("Giữ nguyên định dạng nguồn"), c1));
    v1->addLayout(f1);
    lay->addWidget(c1);

    auto *c2 = makeSectionCard(tr("Hiển thị, Hình ảnh & In ấn"));
    auto *f2 = new QFormLayout;
    f2->setSpacing(10);
    f2->addRow(tr("Đơn vị thước đo:"), makeCombo({tr("Centimet (cm)"), tr("Milimet (mm)"), tr("Inch (in)")}, "adv/unit", tr("Centimet (cm)"), c2));
    f2->addRow(tr("Chất lượng ảnh mặc định:"), makeCombo({tr("Gốc (Không nén)"), tr("Cao (330 ppi)"), tr("Chuẩn (220 ppi)"), tr("Web (150 ppi)")}, "adv/imageQuality", tr("Gốc (Không nén)"), c2));
    f2->addRow(tr("In nền & màu sắc:"), makeCheck(tr("In cả màu nền ô/bảng và hình vẽ"), "adv/printBackground", true, c2));
    f2->addRow(tr("Tăng tốc phần cứng:"), makeCheck(tr("Sử dụng tăng tốc đồ họa GPU (tùy phiên bản Qt/driver)"), "adv/hwAccel", true, c2));
    static_cast<QVBoxLayout *>(c2->layout())->addLayout(f2);
    lay->addWidget(c2);

    lay->addStretch(1);
    return w;
}

// 7. Customize Ribbon
QWidget *SettingsWidget::buildRibbonPage() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(28, 24, 28, 24);
    lay->setSpacing(14);
    pageHeader(tr("Tùy chỉnh Ribbon"), tr("Bật/tắt các tab, thanh công cụ nhanh (Quick Access) và nhập/xuất cấu hình."), lay, w);

    auto *c1 = makeSectionCard(tr("Hiển thị Ribbon & Quick Access Toolbar"));
    auto *v1 = static_cast<QVBoxLayout *>(c1->layout());
    v1->addWidget(makeCheck(tr("Hiển thị thanh Ribbon đầy đủ"), "ribbon/visible", true, c1));
    v1->addWidget(makeCheck(tr("Hiển thị ô \"Cho tôi biết bạn muốn làm gì…\" (Alt+Q)"), "ribbon/tellMe", true, c1));
    v1->addWidget(makeCheck(tr("QAT: Hiển thị nút Lưu"), "ribbon/qatSave", true, c1));
    v1->addWidget(makeCheck(tr("QAT: Hiển thị nút Hoàn tác / Làm lại"), "ribbon/qatUndoRedo", true, c1));
    v1->addWidget(makeCheck(tr("QAT: Hiển thị nút In nhanh"), "ribbon/qatPrint", false, c1));
    lay->addWidget(c1);

    auto *c2 = makeSectionCard(tr("Các tab trên Ribbon"));
    auto *v2 = static_cast<QVBoxLayout *>(c2->layout());
    const QList<QPair<QString, QString>> tabs = {
        {tr("Trang đầu"), "ribbon/tabHome"},
        {tr("Chèn"), "ribbon/tabInsert"},
        {tr("Bố cục / Bố cục trang"), "ribbon/tabLayout"},
        {tr("Công thức (Excel) / Tham chiếu (Word)"), "ribbon/tabRef"},
        {tr("Dữ liệu (Excel) / Thư tín (Word)"), "ribbon/tabData"},
        {tr("Xem lại"), "ribbon/tabReview"},
        {tr("Xem"), "ribbon/tabView"},
    };
    for (const auto &t : tabs) v2->addWidget(makeCheck(t.first, t.second, true, c2));
    lay->addWidget(c2);

    auto *c3 = makeSectionCard(tr("Nhập / Xuất tùy chỉnh (Import / Export Customization)"));
    auto *row = new QHBoxLayout;
    auto *expBtn = new QPushButton(tr("Xuất cấu hình (.json)…"), c3); expBtn->setObjectName("setBtn");
    auto *impBtn = new QPushButton(tr("Nhập cấu hình (.json)…"), c3); impBtn->setObjectName("setBtn");
    connect(expBtn, &QPushButton::clicked, this, &SettingsWidget::exportCustomization);
    connect(impBtn, &QPushButton::clicked, this, &SettingsWidget::importCustomization);
    row->addWidget(expBtn); row->addWidget(impBtn); row->addStretch();
    static_cast<QVBoxLayout *>(c3->layout())->addLayout(row);
    lay->addWidget(c3);

    lay->addStretch(1);
    return w;
}

void SettingsWidget::exportCustomization() {
    const QString path = QFileDialog::getSaveFileName(this, tr("Xuất tùy chỉnh Simhi Office"), QStringLiteral("simhi-settings.json"), tr("JSON (*.json)"));
    if (path.isEmpty()) return;
    QSettings s;
    QJsonObject obj;
    for (const QString &k : s.allKeys()) {
        if (k == "recent") continue;
        obj[k] = QJsonValue::fromVariant(s.value(k));
    }
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) { QMessageBox::warning(this, tr("Lỗi"), tr("Không thể ghi tệp.")); return; }
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
    QMessageBox::information(this, tr("Thành công"), tr("Đã xuất cấu hình tới:\n%1").arg(path));
}

void SettingsWidget::importCustomization() {
    const QString path = QFileDialog::getOpenFileName(this, tr("Nhập tùy chỉnh Simhi Office"), {}, tr("JSON (*.json)"));
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) { QMessageBox::warning(this, tr("Lỗi"), tr("Không thể mở tệp.")); return; }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) { QMessageBox::warning(this, tr("Lỗi"), tr("Tệp JSON không hợp lệ.")); return; }
    QSettings s;
    const QJsonObject obj = doc.object();
    for (auto it = obj.constBegin(); it != obj.constEnd(); ++it)
        s.setValue(it.key(), it.value().toVariant());
    QMessageBox::information(this, tr("Thành công"), tr("Đã nhập cấu hình. Khởi động lại Hub để áp dụng toàn bộ thay đổi."));
}

// 8. Trust Center
QWidget *SettingsWidget::buildTrustCenterPage() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(28, 24, 28, 24);
    lay->setSpacing(14);
    pageHeader(tr("Bảo mật (Trust Center)"), tr("Kiểm soát macro, chế độ xem được bảo vệ, vị trí tin cậy và quyền riêng tư."), lay, w);

    auto *c1 = makeSectionCard(tr("Macro & Bảo vệ tệp"));
    auto *f = new QFormLayout;
    f->setSpacing(10);
    f->addRow(tr("Thiết lập Macro:"), makeCombo({tr("Tắt tất cả macro (An toàn nhất)"), tr("Tắt macro và thông báo"), tr("Bật chỉ macro đã ký")}, "trust/macro", tr("Tắt tất cả macro (An toàn nhất)"), c1));
    f->addRow(tr("Protected View:"), makeCheck(tr("Mở tệp tải từ Internet ở chế độ chỉ đọc được bảo vệ"), "trust/protectedView", true, c1));
    f->addRow(tr("File Block Settings:"), makeCheck(tr("Chặn mở các định dạng tệp nhị phân cũ không an toàn"), "trust/fileBlock", true, c1));
    f->addRow(tr("Quyền riêng tư (Privacy):"), makeCheck(tr("Hoạt động hoàn toàn ngoại tuyến — không gửi dữ liệu đo lường"), "trust/offlineOnly", true, c1));
    static_cast<QVBoxLayout *>(c1->layout())->addLayout(f);
    lay->addWidget(c1);

    auto *c2 = makeSectionCard(tr("Vị trí tin cậy (Trusted Locations)"));
    auto *list = new QListWidget(c2);
    list->setMaximumHeight(120);
    list->addItems(QSettings().value("trust/locations").toStringList());
    auto *row = new QHBoxLayout;
    auto *addBtn = new QPushButton(tr("Thêm thư mục…"), c2); addBtn->setObjectName("setBtn");
    auto *delBtn = new QPushButton(tr("Xóa thư mục"), c2); delBtn->setObjectName("setBtn");
    connect(addBtn, &QPushButton::clicked, c2, [this, list] {
        const QString d = QFileDialog::getExistingDirectory(this, tr("Chọn thư mục tin cậy"));
        if (d.isEmpty()) return;
        list->addItem(d);
        QStringList all; for (int i = 0; i < list->count(); ++i) all << list->item(i)->text();
        QSettings().setValue("trust/locations", all);
    });
    connect(delBtn, &QPushButton::clicked, c2, [list] {
        delete list->currentItem();
        QStringList all; for (int i = 0; i < list->count(); ++i) all << list->item(i)->text();
        QSettings().setValue("trust/locations", all);
    });
    row->addWidget(addBtn); row->addWidget(delBtn); row->addStretch();
    static_cast<QVBoxLayout *>(c2->layout())->addWidget(list);
    static_cast<QVBoxLayout *>(c2->layout())->addLayout(row);
    lay->addWidget(c2);

    lay->addStretch(1);
    return w;
}

// 9. Keyboard & Shortcuts
QWidget *SettingsWidget::buildShortcutsPage() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(28, 24, 28, 24);
    lay->setSpacing(14);
    pageHeader(tr("Phím tắt (Keyboard & Shortcuts)"), tr("Danh sách các phím tắt nhanh trong Word, Excel và PowerPoint."), lay, w);

    auto *tbl = new QTableWidget(w);
    tbl->setObjectName("setTable");
    tbl->setColumnCount(3);
    tbl->setHorizontalHeaderLabels({tr("Ứng dụng"), tr("Thao tác"), tr("Phím tắt")});
    tbl->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);

    const QList<QStringList> rows = {
        {tr("Chung"), tr("Tạo mới / Mở / Lưu"), "Ctrl+N / Ctrl+O / Ctrl+S"},
        {tr("Chung"), tr("Lưu thành…"), "Ctrl+Shift+S"},
        {tr("Chung"), tr("Hoàn tác / Làm lại"), "Ctrl+Z / Ctrl+Y"},
        {tr("Chung"), tr("Tìm lệnh (Tell Me)"), "Alt+Q"},
        {tr("Chung"), tr("In tài liệu"), "Ctrl+P"},
        {tr("Chung"), tr("Đóng cửa sổ"), "Ctrl+W"},
        {tr("Word"), tr("Đậm / Nghiêng / Gạch chân"), "Ctrl+B / Ctrl+I / Ctrl+U"},
        {tr("Word"), tr("Tìm & Thay thế"), "Ctrl+F / Ctrl+H"},
        {tr("Word"), tr("Chế độ tập trung"), "F11 / Esc"},
        {tr("Excel"), tr("Tính lại toàn bộ công thức"), "F9"},
        {tr("Excel"), tr("Chuyển sheet trước / sau"), "Ctrl+PageUp / Ctrl+PageDown"},
        {tr("Excel"), tr("Xóa nội dung ô"), "Delete / Backspace"},
    };
    tbl->setRowCount(int(rows.size()));
    for (int r = 0; r < rows.size(); ++r)
        for (int c = 0; c < 3; ++c)
            tbl->setItem(r, c, new QTableWidgetItem(rows[r][c]));
    lay->addWidget(tbl, 1);
    return w;
}

// 10. Extensions & Add-ins
QWidget *SettingsWidget::buildExtensionsPage() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(28, 24, 28, 24);
    lay->setSpacing(14);
    pageHeader(tr("Tiện ích mở rộng (Extensions & Add-ins)"), tr("Quản lý các tiện ích mở rộng cục bộ (offline-first)."), lay, w);

    auto *c = makeSectionCard(tr("Tiện ích đã cài đặt"), tr("Hiện chưa có tiện ích bên thứ ba nào được cài đặt. Simhi Office hoạt động độc lập và bảo mật không cần tải mã từ Internet."));
    auto *v = static_cast<QVBoxLayout *>(c->layout());
    v->addWidget(makeCheck(tr("Cho phép tải tiện ích mở rộng cục bộ trong tương lai"), "ext/allowLocal", false, c));
    lay->addWidget(c);

    lay->addStretch(1);
    return w;
}

// 11. Application Settings (Word / Excel / PowerPoint)
QWidget *SettingsWidget::buildAppSettingsPage() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(28, 24, 28, 24);
    lay->setSpacing(14);
    pageHeader(tr("Cài đặt từng ứng dụng (Application Settings)"), tr("Cấu hình riêng cho Simhi Word, Simhi Excel và Simhi PowerPoint."), lay, w);

    auto *tabs = new QTabWidget(w);
    tabs->setObjectName("setAppTabs");

    // Word tab
    auto *wordTab = new QWidget;
    auto *wf = new QFormLayout(wordTab);
    wf->setContentsMargins(20, 18, 20, 18);
    wf->setSpacing(12);
    wf->addRow(tr("Khổ giấy mặc định:"), makeCombo({"A4", "A3", "A5", "Letter", "Legal"}, "word/paperSize", "A4", wordTab));
    wf->addRow(tr("Phông chữ mặc định:"), makeCombo({"Noto Sans", "Sans Serif", "Liberation Serif", "DejaVu Sans", "Times New Roman"}, "word/fontFamily", "Noto Sans", wordTab));
    wf->addRow(tr("Cỡ chữ mặc định:"), makeSpin("word/fontSize", 8, 36, 12, QStringLiteral(" pt"), wordTab));
    wf->addRow(tr("Mục tiêu số từ mặc định:"), makeSpin("word/wordGoal", 0, 50000, 0, tr(" từ"), wordTab));
    wf->addRow(tr("Hiển thị:"), makeCheck(tr("Hiện thước kẻ phía trên trang"), "word/showRuler", true, wordTab));
    wf->addRow(tr("Chính tả:"), makeCheck(tr("Bật gạch chân lỗi chính tả"), "word/spellCheck", true, wordTab));
    tabs->addTab(wordTab, tr("Simhi Word"));

    // Excel tab
    auto *xlTab = new QWidget;
    auto *xf = new QFormLayout(xlTab);
    xf->setContentsMargins(20, 18, 20, 18);
    xf->setSpacing(12);
    xf->addRow(tr("Tiền tệ mặc định:"), makeCombo({QStringLiteral("₫"), QStringLiteral("$"), QStringLiteral("€")}, "excel/currency", QStringLiteral("₫"), xlTab));
    xf->addRow(tr("Số chữ số thập phân mặc định:"), makeSpin("excel/decimals", 0, 10, 2, {}, xlTab));
    xf->addRow(tr("Số hàng khởi tạo:"), makeSpin("excel/defaultRows", 20, 1000, 100, {}, xlTab));
    xf->addRow(tr("Số cột khởi tạo:"), makeSpin("excel/defaultCols", 10, 256, 26, {}, xlTab));
    xf->addRow(tr("Hiển thị:"), makeCheck(tr("Hiển thị đường lưới (Gridlines) mặc định"), "excel/gridlines", true, xlTab));
    xf->addRow(tr("Tính toán:"), makeCheck(tr("Tự động tính lại công thức khi sửa ô"), "excel/autoCalc", true, xlTab));
    tabs->addTab(xlTab, tr("Simhi Excel"));

    // PowerPoint tab
    auto *pptTab = new QWidget;
    auto *pf = new QFormLayout(pptTab);
    pf->setContentsMargins(20, 18, 20, 18);
    pf->setSpacing(12);
    pf->addRow(tr("Tỉ lệ khung hình mặc định:"), makeCombo({"16:9 (Widescreen)", "4:3 (Standard)"}, "ppt/aspect", "16:9 (Widescreen)", pptTab));
    pf->addRow(tr("Chủ đề mặc định:"), makeCombo({tr("Sáng tối giản"), tr("Tối hiện đại"), tr("Xanh công sở")}, "ppt/theme", tr("Sáng tối giản"), pptTab));
    pf->addRow(tr("Lưu trữ:"), makeCheck(tr("Tự động lưu bản nháp slide"), "ppt/autoSave", true, pptTab));
    tabs->addTab(pptTab, tr("Simhi PowerPoint"));

    lay->addWidget(tabs);
    lay->addStretch(1);
    return w;
}

// 12. About
QWidget *SettingsWidget::buildAboutPage() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(28, 24, 28, 24);
    lay->setSpacing(14);
    pageHeader(tr("Về Simhi Office"), tr("Thông tin phiên bản, giấy phép và triết lý thiết kế."), lay, w);

    auto *c = makeSectionCard(tr("Simhi Office 0.1"),
        tr("Bộ ứng dụng văn phòng desktop offline-first viết bằng C++23 và Qt 6.\n"
           "• Không yêu cầu tài khoản, không cần Internet.\n"
           "• Giấy phép: MIT License.\n"
           "• Các ứng dụng: Simhi Word, Simhi Excel, Simhi PowerPoint.\n"
           "• Định dạng hỗ trợ: .docx, .simhiword, .xlsx, .ods, .xls, .csv, .tsv, .simhiexcel, .pdf, .simhislides, .pptx, .odp."));
    lay->addWidget(c);
    lay->addStretch(1);
    return w;
}

void SettingsWidget::applyTheme(bool dark) {
    darkMode_ = dark;
    const QString bg = dark ? "#0f172a" : "#f8fafc";
    const QString sideBg = dark ? "#162032" : "#f1f5f9";
    const QString cardBg = dark ? "#1e293b" : "#ffffff";
    const QString fg = dark ? "#f1f5f9" : "#0f172a";
    const QString sub = dark ? "#94a3b8" : "#64748b";
    const QString line = dark ? "#334155" : "#e2e8f0";
    const QString hover = dark ? "#293548" : "#e2e8f0";
    const QString sel = dark ? "#1e3a8a" : "#dbeafe";
    const QString selFg = dark ? "#ffffff" : "#1e3a8a";

    setStyleSheet(QStringLiteral(R"(
        QWidget#settingsRoot, QScrollArea#setScroll, QWidget#setContent, QWidget#setViewport, QWidget#setPageBody, QWidget#setScroll > QWidget > QWidget { background: @bg@; color: @fg@; }
        QFrame#setSidebar { background: @sideBg@; border-right: 1px solid @line@; }
        QLabel#setSideTitle { color: @fg@; font-size: 16px; font-weight: 700; background: transparent; }
        QLineEdit#setSearch { background: @cardBg@; color: @fg@; border: 1px solid @line@; border-radius: 6px; padding: 5px 8px; font-size: 12px; }
        QLineEdit#setSearch:focus { border-color: #2563eb; }
        QListWidget#setNav { background: transparent; outline: none; }
        QListWidget#setNav::item { color: @fg@; padding: 8px 10px; border-radius: 6px; font-size: 12.5px; }
        QListWidget#setNav::item:hover { background: @hover@; }
        QListWidget#setNav::item:selected { background: @sel@; color: @selFg@; font-weight: 600; }
        QLabel#setPageTitle { color: @fg@; font-size: 22px; font-weight: 700; background: transparent; }
        QLabel#setPageSub { color: @sub@; font-size: 13px; background: transparent; }
        QFrame#setCard { background: @cardBg@; border: 1px solid @line@; border-radius: 10px; }
        QLabel#setCardTitle { color: @fg@; font-size: 14px; font-weight: 700; background: transparent; }
        QLabel#setCardDesc { color: @sub@; font-size: 12px; background: transparent; }
        QWidget#settingsRoot QLabel, QWidget#settingsRoot QCheckBox { color: @fg@; background: transparent; font-size: 12.5px; }
        QWidget#settingsRoot QLineEdit, QWidget#settingsRoot QSpinBox, QWidget#settingsRoot QComboBox {
            background: @cardBg@; color: @fg@; border: 1px solid @line@; border-radius: 6px; padding: 5px 9px; min-height: 22px;
        }
        QWidget#settingsRoot QComboBox::drop-down { border: none; width: 22px; }
        QWidget#settingsRoot QComboBox QFrame {
            background: @cardBg@;
            border: 1px solid @line@;
            margin: 0;
            padding: 0;
        }
        QWidget#settingsRoot QComboBox QAbstractItemView {
            background: @cardBg@; color: @fg@; border: 1px solid @line@;
            selection-background-color: @sel@; selection-color: @selFg@; outline: none; padding: 0; margin: 0;
        }
        QWidget#settingsRoot QComboBox QAbstractItemView::item {
            background: @cardBg@; color: @fg@; padding: 6px 10px; min-height: 22px; border: none;
        }
        QWidget#settingsRoot QComboBox QAbstractItemView::item:hover,
        QWidget#settingsRoot QComboBox QAbstractItemView::item:selected {
            background: @sel@; color: @selFg@;
        }
        QScrollArea#setScroll QScrollBar:vertical { background: @bg@; width: 10px; margin: 0; border: none; }
        QScrollArea#setScroll QScrollBar::handle:vertical { background: @line@; min-height: 36px; border-radius: 5px; margin: 2px; }
        QScrollArea#setScroll QScrollBar::handle:vertical:hover { background: @sub@; }
        QScrollArea#setScroll QScrollBar::add-line:vertical, QScrollArea#setScroll QScrollBar::sub-line:vertical { height: 0; width: 0; }
        QScrollArea#setScroll QScrollBar::add-page:vertical, QScrollArea#setScroll QScrollBar::sub-page:vertical { background: transparent; }
        QPushButton#setBtn {
            background: @sideBg@; color: @fg@; border: 1px solid @line@; border-radius: 6px; padding: 5px 12px; font-size: 12px;
        }
        QPushButton#setBtn:hover { background: @hover@; }
        QListWidget, QTableWidget#setTable {
            background: @cardBg@; color: @fg@; border: 1px solid @line@; border-radius: 6px;
        }
        QTableWidget#setTable QHeaderView::section {
            background: @sideBg@; color: @fg@; border: 1px solid @line@; padding: 5px; font-weight: 600;
        }
        QTabWidget#setAppTabs::pane { background: @cardBg@; border: 1px solid @line@; border-radius: 8px; }
        QTabWidget#setAppTabs QTabBar::tab { background: @sideBg@; color: @sub@; padding: 7px 18px; border: 1px solid @line@; border-bottom: none; border-top-left-radius: 6px; border-top-right-radius: 6px; margin-right: 3px; }
        QTabWidget#setAppTabs QTabBar::tab:selected { background: @cardBg@; color: @fg@; font-weight: 600; }
    )")
        .replace("@bg@", bg)
        .replace("@sideBg@", sideBg)
        .replace("@cardBg@", cardBg)
        .replace("@fg@", fg)
        .replace("@sub@", sub)
        .replace("@line@", line)
        .replace("@hover@", hover)
        .replace("@sel@", sel)
        .replace("@selFg@", selFg));

    for (auto *f : findChildren<QComboBox *>()) {
        auto *view = f->view();
        if (!view) continue;
        view->setAutoFillBackground(true);
        view->setFocusPolicy(Qt::NoFocus);
        QPalette pal = view->palette();
        pal.setColor(QPalette::Window, QColor(cardBg));
        pal.setColor(QPalette::Base, QColor(cardBg));
        pal.setColor(QPalette::AlternateBase, QColor(cardBg));
        pal.setColor(QPalette::Text, QColor(fg));
        pal.setColor(QPalette::WindowText, QColor(fg));
        pal.setColor(QPalette::Highlight, QColor(sel));
        pal.setColor(QPalette::HighlightedText, QColor(selFg));
        view->setPalette(pal);
        if (auto *container = view->parentWidget()) {
            container->setAutoFillBackground(true);
            container->setPalette(pal);
            container->setStyleSheet(QStringLiteral(
                "QFrame { background: %1; border: 1px solid %2; margin: 0; padding: 0; }"
                "QAbstractItemView { background: %1; color: %3; border: none; outline: none; padding: 0; margin: 0; }"
                "QAbstractItemView::item { background: %1; color: %3; padding: 6px 10px; min-height: 22px; border: none; }"
                "QAbstractItemView::item:hover, QAbstractItemView::item:selected { background: %4; color: %5; }")
                .arg(cardBg, line, fg, sel, selFg));
        }
    }
}
