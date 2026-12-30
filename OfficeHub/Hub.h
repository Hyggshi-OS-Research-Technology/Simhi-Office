#pragma once
#include <QMainWindow>
class QLineEdit;
class QListWidget;
class QPushButton;
class QStackedWidget;
class SettingsWidget;

class Hub : public QMainWindow {
public:
    Hub();
private:
    void launch(const QString &kind, const QString &path = {});
    void remember(const QString &path);
    void refreshRecent(const QString &filter = {});
    void applyTheme(bool dark);
    void setPage(int index);

    QStackedWidget *pages_ = nullptr;
    QPushButton *homeNav_ = nullptr;
    QPushButton *settingsNav_ = nullptr;
    QListWidget *recent_ = nullptr;
    QLineEdit *search_ = nullptr;
    SettingsWidget *settings_ = nullptr;
    bool darkMode_ = false;
};
