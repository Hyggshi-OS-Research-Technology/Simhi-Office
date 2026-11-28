#pragma once
#include "Shared/EditorWindow.h"
class QTextEdit;
class WordWindow : public EditorWindow {
public:
    explicit WordWindow(RecentCallback recent);
protected:
    bool loadDocument(const QString &path, QString &error) override;
    bool saveDocument(const QString &path, QString &error) override;
    bool supportsPath(const QString &path) const override;
private:
    void showFindReplace();
    QTextEdit *editor_;
};
