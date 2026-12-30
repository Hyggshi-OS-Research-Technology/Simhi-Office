#pragma once
#include <QWidget>

class QListWidget;
class QStackedWidget;
class QLineEdit;

class SettingsWidget : public QWidget {
    Q_OBJECT
public:
    explicit SettingsWidget(QWidget *parent = nullptr);
    void applyTheme(bool dark);

signals:
    void themeChanged(bool dark);
    void recentCleared();

private:
    QWidget *wrapScroll(QWidget *inner);
    QWidget *makeSectionCard(const QString &title, const QString &desc = {});
    QWidget *buildGeneralPage();
    QWidget *buildSavePage();
    QWidget *buildLanguagePage();
    QWidget *buildProofingPage();
    QWidget *buildAccessibilityPage();
    QWidget *buildAdvancedPage();
    QWidget *buildRibbonPage();
    QWidget *buildTrustCenterPage();
    QWidget *buildShortcutsPage();
    QWidget *buildExtensionsPage();
    QWidget *buildAppSettingsPage();
    QWidget *buildAboutPage();

    void exportCustomization();
    void importCustomization();
    void filterCategories(const QString &text);

    QListWidget *nav_ = nullptr;
    QStackedWidget *stack_ = nullptr;
    QLineEdit *search_ = nullptr;
    bool darkMode_ = false;
};
