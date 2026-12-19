#pragma once
#include <QFrame>
#include <QScrollArea>
#include <QToolButton>
#include <functional>

class QAction;
class QBoxLayout;
class QColor;
class QComboBox;
class QHBoxLayout;
class QLabel;
class QMenu;
class QVBoxLayout;

// Microsoft Word-style ribbon building blocks: pages hold groups, groups hold large buttons and
// stacks of small buttons, and every group has a caption (and optionally a dialog launcher).
namespace Simhi::Word {

// A ribbon button driven by a QAction. Large buttons put the (wrapped) caption under the icon.
class RibbonButton : public QToolButton {
public:
    enum class Kind { Large, Small };
    explicit RibbonButton(Kind kind, QWidget *parent = nullptr);
    void bindAction(QAction *action);                                  // follows the action's text, icon, state
    void setCaption(const QString &text, const QIcon &icon, bool dropDown); // menu-only button
protected:
    void actionEvent(QActionEvent *event) override;
private:
    void applyCaption(const QString &text);
    Kind kind_;
    bool dropDown_ = false;
};

class RibbonGroup : public QFrame {
public:
    explicit RibbonGroup(const QString &title, QWidget *parent = nullptr);
    RibbonButton *addLarge(QAction *action);
    RibbonButton *addLargeMenu(const QString &text, const QIcon &icon, QMenu *menu);
    QVBoxLayout *addBlock();                 // a column of up to three rows
    QHBoxLayout *addRow(QVBoxLayout *block); // a row inside a block
    RibbonButton *addSmall(QBoxLayout *into, QAction *action, bool withText, QMenu *splitMenu = nullptr);
    RibbonButton *addSmallMenu(QBoxLayout *into, const QString &text, const QIcon &icon, QMenu *menu, bool withText);
    void addWidget(QWidget *widget);         // a free-standing widget (e.g. the style gallery)
    void setLauncher(const std::function<void()> &fn, const QString &tip);
private:
    QHBoxLayout *body_;
    QHBoxLayout *footer_;
};

class RibbonPage : public QScrollArea {
public:
    explicit RibbonPage(QWidget *parent = nullptr);
    RibbonGroup *addGroup(const QString &title);
protected:
    void wheelEvent(QWheelEvent *event) override;
private:
    QHBoxLayout *layout_;
};

// Menu content widgets.
QMenu *makeTableGridMenu(QWidget *parent, const std::function<void(int rows, int cols)> &pick, const std::function<void()> &custom);
QMenu *makeColorMenu(QWidget *parent, const std::function<void(const QColor &)> &pick, const QString &noneText, const std::function<void()> &none);
// Gallery of paragraph style previews bound to the (hidden) style combo box.
QWidget *makeStyleGallery(QComboBox *styles, QWidget *parent);

} // namespace Simhi::Word
