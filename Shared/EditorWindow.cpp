#include "Shared/EditorWindow.h"
#include <QAction>
#include <QCloseEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeySequence>
#include <QMenuBar>
#include <QMenu>
#include <QMessageBox>
#include <QRegularExpression>
#include <QStatusBar>

EditorWindow::EditorWindow(const QString &name, const QString &filter, const QString &defaultSuffix, RecentCallback recent)
    : name_(name), filter_(filter), suffix_(defaultSuffix), recent_(std::move(recent)) {
    resize(1100, 720);
    auto file = menuBar()->addMenu(tr("Tệp"));
    auto open = file->addAction(tr("Mở…")); open->setShortcut(QKeySequence::Open);
    connect(open, &QAction::triggered, this, [this] {
        if (!confirmDiscard()) return;
        const QString path = QFileDialog::getOpenFileName(this, tr("Mở tài liệu"), {}, filter_);
        if (!path.isEmpty()) openPath(path);
    });
    auto saveAction = file->addAction(tr("Lưu")); saveAction->setShortcut(QKeySequence::Save);
    connect(saveAction, &QAction::triggered, this, [this] { save(); });
    auto saveAsAction = file->addAction(tr("Lưu thành…")); saveAsAction->setShortcut(QKeySequence::SaveAs);
    connect(saveAsAction, &QAction::triggered, this, [this] { saveAs(); });
    file->addSeparator();
    auto close = file->addAction(tr("Đóng")); close->setShortcut(QKeySequence::Close);
    connect(close, &QAction::triggered, this, &QWidget::close);
    statusBar()->showMessage(tr("Làm việc ngoại tuyến"));
    refreshTitle();
}
void EditorWindow::resetToUntitled() { path_.clear(); dirty_ = false; refreshTitle(); }
void EditorWindow::markChanged() { dirty_ = true; refreshTitle(); }
void EditorWindow::refreshTitle() {
    setWindowTitle(QStringLiteral("%1%2 — %3").arg(path_.isEmpty() ? tr("Chưa đặt tên") : QFileInfo(path_).fileName(), dirty_ ? QStringLiteral(" *") : QString(), name_));
}
bool EditorWindow::confirmDiscard() {
    if (!dirty_) return true;
    const auto answer = QMessageBox::warning(this, tr("Thay đổi chưa lưu"), tr("Bạn có muốn lưu thay đổi trước khi tiếp tục?"), QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (answer == QMessageBox::Cancel) return false;
    return answer == QMessageBox::Discard || save();
}
void EditorWindow::closeEvent(QCloseEvent *event) { if (confirmDiscard()) event->accept(); else event->ignore(); }
bool EditorWindow::openPath(const QString &path) {
    if (!supportsPath(path)) { QMessageBox::warning(this, tr("Định dạng không hỗ trợ"), tr("Không thể mở định dạng này.")); return false; }
    QString error;
    if (!loadDocument(path, error)) { QMessageBox::critical(this, tr("Không thể mở tệp"), error); return false; }
    path_ = path; dirty_ = false; refreshTitle(); recent_(path); statusBar()->showMessage(tr("Đã mở tài liệu"), 3000); return true;
}
bool EditorWindow::save() { return path_.isEmpty() ? saveAs() : saveTo(path_); }
bool EditorWindow::saveAs() {
    QFileDialog dialog(this, tr("Lưu tài liệu"));
    dialog.setAcceptMode(QFileDialog::AcceptSave); dialog.setNameFilters(filter_.split(QStringLiteral(";;"))); dialog.setDefaultSuffix(suffix_);
    connect(&dialog, &QFileDialog::filterSelected, &dialog, [&dialog](const QString &filter) {
        const auto match = QRegularExpression(QStringLiteral(R"(\*\.([A-Za-z0-9]+))")).match(filter);
        if (match.hasMatch()) dialog.setDefaultSuffix(match.captured(1));
    });
    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty()) return false;
    return saveTo(dialog.selectedFiles().first());
}
bool EditorWindow::saveTo(const QString &path) {
    if (!supportsPath(path)) { QMessageBox::warning(this, tr("Định dạng không hỗ trợ"), tr("Hãy chọn phần mở rộng được hỗ trợ.")); return false; }
    QString error;
    if (!saveDocument(path, error)) { if (!error.isEmpty()) QMessageBox::critical(this, tr("Không thể lưu tệp"), error); return false; }
    path_ = path; dirty_ = false; refreshTitle(); recent_(path); onDocumentSaved(); statusBar()->showMessage(tr("Đã lưu tài liệu"), 3000); return true;
}
