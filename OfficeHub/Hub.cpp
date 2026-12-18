#include "OfficeHub/Hub.h"
#include "Shared/EditorWindow.h"
#include "SimhiWord/WordWindow.h"
#include "SimhiExcel/SheetWindow.h"
#include "SimhiPowerPoint/SlideWindow.h"
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

Hub::Hub() : recent_(new QListWidget(this)) {
    setWindowTitle(tr("Simhi Office")); resize(960, 690); setMinimumSize(680, 500);
    auto root = new QWidget(this); auto layout = new QVBoxLayout(root); layout->setContentsMargins(48, 40, 48, 40); layout->setSpacing(16);
    auto eyebrow = new QLabel(tr("SIMHI OFFICE  /  KHÔNG GIAN LÀM VIỆC")); eyebrow->setObjectName("eyebrow"); layout->addWidget(eyebrow);
    auto title = new QLabel(tr("Ý tưởng của bạn,\nđược tạo nên tại đây.")); title->setObjectName("hero"); layout->addWidget(title);
    auto subtitle = new QLabel(tr("Một bộ công cụ đơn giản, riêng tư và hoạt động ngoại tuyến.")); subtitle->setObjectName("subtitle"); layout->addWidget(subtitle);
    layout->addSpacing(12);
    auto cards = new QHBoxLayout; cards->setSpacing(12);
    auto card = [this, cards](const QString &title, const QString &description, const QString &kind) {
        auto button = new QPushButton(title + QStringLiteral("\n\n") + description); button->setObjectName("card"); button->setMinimumHeight(112); cards->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, kind] { launch(kind); });
    };
    card(tr("W  ·  Word"), tr("Viết tài liệu"), QStringLiteral("word"));
    card(tr("X  ·  Excel"), tr("Làm việc với CSV"), QStringLiteral("sheet"));
    card(tr("P  ·  PowerPoint"), tr("Phác thảo slide"), QStringLiteral("slides"));
    layout->addLayout(cards); layout->addSpacing(12);
    auto header = new QHBoxLayout; auto label = new QLabel(tr("Tài liệu gần đây")); label->setObjectName("section"); header->addWidget(label); header->addStretch();
    auto open = new QPushButton(tr("Mở tệp…")); open->setObjectName("open"); header->addWidget(open); layout->addLayout(header);
    recent_->setToolTip(tr("Nhấn đúp để mở tài liệu")); layout->addWidget(recent_, 1);
    auto foot = new QLabel(tr("Ngoại tuyến  ·  Không cần tài khoản  ·  Phiên bản nền tảng 0.1")); foot->setObjectName("foot"); layout->addWidget(foot);
    setCentralWidget(root);
    connect(open, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Mở tài liệu"), {}, tr("Tệp được hỗ trợ (*.simhiword *.txt *.md *.html *.htm *.csv *.simhislides)"));
        if (!path.isEmpty()) launch({}, path);
    });
    connect(recent_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) { launch({}, item->data(Qt::UserRole).toString()); });
    refreshRecent();
}
void Hub::launch(const QString &kind, const QString &path) {
    QString type = kind;
    if (!path.isEmpty()) {
        const auto ext = QFileInfo(path).suffix().toLower();
        if (ext == QStringLiteral("txt") || ext == QStringLiteral("simhiword") || ext == QStringLiteral("md") || ext == QStringLiteral("markdown") || ext == QStringLiteral("html") || ext == QStringLiteral("htm")) type = QStringLiteral("word");
        else if (ext == QStringLiteral("csv")) type = QStringLiteral("sheet");
        else if (ext == QStringLiteral("simhislides")) type = QStringLiteral("slides");
        else { QMessageBox::warning(this, tr("Không hỗ trợ"), tr("Định dạng này chưa được hỗ trợ.")); return; }
    }
    auto callback = [this](const QString &p) { remember(p); };
    EditorWindow *window = nullptr;
    if (type == QStringLiteral("word")) window = new WordWindow(callback);
    else if (type == QStringLiteral("sheet")) window = new SheetWindow(callback);
    else if (type == QStringLiteral("slides")) window = new SlideWindow(callback);
    if (!window) return;
    window->setAttribute(Qt::WA_DeleteOnClose);
    if (!path.isEmpty() && !window->openPath(path)) { delete window; return; }
    window->show();
}
void Hub::remember(const QString &path) {
    QSettings settings; auto paths = settings.value("recent").toStringList(); const auto absolute = QFileInfo(path).absoluteFilePath(); paths.removeAll(absolute); paths.prepend(absolute);
    while (paths.size() > 10) paths.removeLast(); settings.setValue("recent", paths); refreshRecent();
}
void Hub::refreshRecent() {
    recent_->clear(); const auto paths = QSettings().value("recent").toStringList();
    for (const auto &path : paths) { auto item = new QListWidgetItem(QFileInfo(path).fileName() + QStringLiteral("    ·    ") + path, recent_); item->setData(Qt::UserRole, path); item->setToolTip(path); }
    if (paths.isEmpty()) { auto item = new QListWidgetItem(tr("Chưa có tài liệu gần đây. Hãy bắt đầu một tài liệu mới."), recent_); item->setFlags(Qt::NoItemFlags); }
}
