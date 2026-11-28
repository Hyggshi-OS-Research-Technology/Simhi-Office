#pragma once
#include <QMainWindow>
class QListWidget;
class Hub : public QMainWindow {
public:
    Hub();
private:
    void launch(const QString &kind, const QString &path = {});
    void remember(const QString &path);
    void refreshRecent();
    QListWidget *recent_;
};
