#pragma once
#include <QMainWindow>
#include <functional>

class EditorWindow : public QMainWindow {
public:
    using RecentCallback = std::function<void(const QString &)>;
    EditorWindow(const QString &name, const QString &filter, const QString &defaultSuffix, RecentCallback recent);
    bool openPath(const QString &path);
protected:
    void markChanged();
    void closeEvent(QCloseEvent *event) override;
    virtual bool loadDocument(const QString &path, QString &error) = 0;
    virtual bool saveDocument(const QString &path, QString &error) = 0;
    virtual bool supportsPath(const QString &path) const = 0;
    bool save();
    bool confirmDiscard();
    // Detach from the current file (e.g. after applying a template): next save asks for a name.
    void resetToUntitled();
    bool isDirty() const { return dirty_; }
    const QString &currentPath() const { return path_; }
    virtual void onDocumentSaved() {}
private:
    bool saveAs();
    bool saveTo(const QString &path);
    void refreshTitle();
    QString name_, filter_, suffix_, path_;
    bool dirty_ = false;
    RecentCallback recent_;
};
