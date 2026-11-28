#include "SimhiPowerPoint/SlideWindow.h"
#include "Core/FileIO.h"
#include <QAction>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QListWidget>
#include <QSplitter>
#include <QStatusBar>
#include <QTextEdit>
#include <QToolBar>

SlideWindow::SlideWindow(RecentCallback recent)
    : EditorWindow(tr("Simhi PowerPoint"), tr("Bản trình chiếu Simhi (*.simhislides)"), QStringLiteral("simhislides"), std::move(recent)), slides_(new QListWidget(this)), editor_(new QTextEdit(this)) {
    auto splitter = new QSplitter(this); splitter->addWidget(slides_); splitter->addWidget(editor_); splitter->setStretchFactor(1, 1); splitter->setSizes({220, 800}); setCentralWidget(splitter);
    editor_->setAcceptRichText(false); editor_->setPlaceholderText(tr("Nội dung trang chiếu…"));
    auto bar = addToolBar(tr("Trang chiếu")); bar->setMovable(false);
    auto add = bar->addAction(tr("+ Trang chiếu")); auto remove = bar->addAction(tr("Xóa trang chiếu"));
    connect(add, &QAction::triggered, this, [this] { addSlide(QString()); slides_->setCurrentRow(slides_->count() - 1); markChanged(); });
    connect(remove, &QAction::triggered, this, [this] { if (slides_->count() <= 1) return; delete slides_->takeItem(slides_->currentRow()); if (slides_->currentRow() < 0) slides_->setCurrentRow(0); markChanged(); });
    connect(slides_, &QListWidget::currentRowChanged, this, [this](int row) {
        updating_ = true; editor_->setPlainText(row >= 0 ? slides_->item(row)->data(Qt::UserRole).toString() : QString()); updating_ = false;
    });
    connect(editor_, &QTextEdit::textChanged, this, [this] {
        if (updating_ || !slides_->currentItem()) return;
        auto item = slides_->currentItem(); const auto text = editor_->toPlainText(); item->setData(Qt::UserRole, text);
        const auto title = text.section(u'\n', 0, 0).trimmed(); item->setText(title.isEmpty() ? tr("Trang chiếu trống") : title.left(60)); markChanged();
    });
    addSlide(QString()); slides_->setCurrentRow(0);
    statusBar()->showMessage(tr("Bản trình chiếu văn bản • Chưa hỗ trợ PPTX"));
}
void SlideWindow::addSlide(const QString &text) {
    const auto title = text.section(u'\n', 0, 0).trimmed();
    auto item = new QListWidgetItem(title.isEmpty() ? tr("Trang chiếu trống") : title.left(60), slides_); item->setData(Qt::UserRole, text);
}
bool SlideWindow::supportsPath(const QString &path) const { return QFileInfo(path).suffix().compare(QStringLiteral("simhislides"), Qt::CaseInsensitive) == 0; }
bool SlideWindow::loadDocument(const QString &path, QString &error) {
    QByteArray data; if (!Simhi::readFile(path, data, error)) return false;
    QJsonParseError parse; const auto doc = QJsonDocument::fromJson(data, &parse); const auto obj = doc.object(); const auto value = obj.value("slides");
    if (parse.error != QJsonParseError::NoError || !doc.isObject() || obj.value("format").toString() != QStringLiteral("simhi-slides") || obj.value("version").toInt() != 1 || !value.isArray() || value.toArray().isEmpty()) { error = tr("Tệp trình chiếu không hợp lệ hoặc phiên bản không được hỗ trợ."); return false; }
    const auto array = value.toArray();
    for (const auto &slide : array) if (!slide.isString()) { error = tr("Nội dung trang chiếu không hợp lệ."); return false; }
    updating_ = true; slides_->clear(); for (const auto &slide : array) addSlide(slide.toString()); slides_->setCurrentRow(0); editor_->setPlainText(array.first().toString()); updating_ = false;
    return true;
}
bool SlideWindow::saveDocument(const QString &path, QString &error) {
    QJsonArray slides; for (int i = 0; i < slides_->count(); ++i) slides.append(slides_->item(i)->data(Qt::UserRole).toString());
    QJsonObject obj{{"format", "simhi-slides"}, {"version", 1}, {"slides", slides}};
    return Simhi::writeFile(path, QJsonDocument(obj).toJson(), error);
}
