#pragma once
#include <QList>
#include <QPageLayout>
#include <QPageSize>
#include <QString>
#include <QStringList>

namespace Simhi::Word {

struct PageSetup {
    QPageSize::PageSizeId pageSize = QPageSize::A4;
    QPageLayout::Orientation orientation = QPageLayout::Portrait;
    double marginTopMm = 25.4;
    double marginBottomMm = 25.4;
    double marginLeftMm = 25.4;
    double marginRightMm = 25.4;

    bool operator==(const PageSetup &) const = default;
};

struct WordComment {
    QString id;
    QString author;
    QString createdAt;
    QString text;
    QString quote;
    int anchorPos = 0;
    bool resolved = false;

    bool operator==(const WordComment &) const = default;
};

struct MailMergeData {
    QStringList headers;
    QList<QStringList> rows;
    int currentRow = 0;
    bool previewActive = false;
};

enum class ViewMode {
    PrintLayout,
    WebLayout,
    ReadMode,
    FocusMode
};

} // namespace Simhi::Word
