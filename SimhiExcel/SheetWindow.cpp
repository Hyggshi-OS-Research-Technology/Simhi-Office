#include "SimhiExcel/SheetWindow.h"
#include "Core/Csv.h"
#include "Core/FileIO.h"
#include <QFileInfo>
#include <QHeaderView>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QStatusBar>
#include <QStringDecoder>
#include <algorithm>

namespace { constexpr int maxRows = 1000; constexpr int maxColumns = 256; }
SheetWindow::SheetWindow(RecentCallback recent)
    : EditorWindow(tr("Simhi Excel"), tr("CSV (*.csv)"), QStringLiteral("csv"), std::move(recent)), table_(new QTableWidget(100, 26, this)) {
    setCentralWidget(table_);
    table_->horizontalHeader()->setDefaultSectionSize(110);
    table_->verticalHeader()->setDefaultSectionSize(28);
    connect(table_, &QTableWidget::cellChanged, this, [this] { markChanged(); });
    statusBar()->showMessage(tr("CSV • Dữ liệu thuần, chưa hỗ trợ công thức"));
}
bool SheetWindow::supportsPath(const QString &path) const { return QFileInfo(path).suffix().compare(QStringLiteral("csv"), Qt::CaseInsensitive) == 0; }
bool SheetWindow::loadDocument(const QString &path, QString &error) {
    QByteArray data; if (!Simhi::readFile(path, data, error)) return false;
    QStringDecoder decoder(QStringDecoder::Utf8); const QString text = decoder.decode(data);
    if (decoder.hasError() || text.toUtf8() != (data.startsWith("\xef\xbb\xbf") ? data.mid(3) : data)) { error = tr("CSV phải sử dụng mã hóa UTF-8."); return false; }
    Simhi::CsvRows rows; if (!Simhi::parseCsv(text, rows, error)) return false;
    int cols = 0; for (const auto &row : rows) cols = std::max(cols, int(row.size()));
    if (rows.size() > maxRows || cols > maxColumns) { error = tr("CSV vượt giới hạn 1.000 hàng hoặc 256 cột."); return false; }
    QSignalBlocker block(table_); table_->clearContents();
    rowWidths_.clear(); for (const auto &row : rows) rowWidths_.append(int(row.size()));
    table_->setRowCount(std::max(100, int(rows.size()))); table_->setColumnCount(std::max(26, cols));
    for (int r = 0; r < rows.size(); ++r) for (int c = 0; c < rows[r].size(); ++c)
        if (!rows[r][c].isEmpty()) table_->setItem(r, c, new QTableWidgetItem(rows[r][c]));
    return true;
}
bool SheetWindow::saveDocument(const QString &path, QString &error) {
    int lastRow = int(rowWidths_.size());
    for (int r = 0; r < table_->rowCount(); ++r) for (int c = 0; c < table_->columnCount(); ++c)
        if (auto item = table_->item(r, c); item && !item->text().isEmpty()) lastRow = std::max(lastRow, r + 1);
    Simhi::CsvRows rows;
    for (int r = 0; r < lastRow; ++r) {
        int width = r < rowWidths_.size() ? rowWidths_[r] : 1;
        for (int c = 0; c < table_->columnCount(); ++c)
            if (auto item = table_->item(r, c); item && !item->text().isEmpty()) width = std::max(width, c + 1);
        QStringList row; for (int c = 0; c < width; ++c) { auto item = table_->item(r, c); row << (item ? item->text() : QString()); }
        rows.append(row);
    }
    return Simhi::writeFile(path, Simhi::writeCsv(rows).toUtf8(), error);
}
