#pragma once
#include "Shared/EditorWindow.h"
#include <QList>
class QTableWidget;
class SheetWindow : public EditorWindow {
public:
    explicit SheetWindow(RecentCallback recent);
protected:
    bool loadDocument(const QString &path, QString &error) override;
    bool saveDocument(const QString &path, QString &error) override;
    bool supportsPath(const QString &path) const override;
private:
    QTableWidget *table_;
    QList<int> rowWidths_;
};
