#pragma once
#include "Shared/EditorWindow.h"
class QListWidget;
class QTextEdit;
class SlideWindow : public EditorWindow {
public:
    explicit SlideWindow(RecentCallback recent);
protected:
    bool loadDocument(const QString &path, QString &error) override;
    bool saveDocument(const QString &path, QString &error) override;
    bool supportsPath(const QString &path) const override;
private:
    void addSlide(const QString &text);
    QListWidget *slides_;
    QTextEdit *editor_;
    bool updating_ = false;
};
