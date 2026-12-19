#pragma once
#include <QByteArray>
#include <QList>
#include <QString>
#include <QtGlobal>

namespace Simhi::Word {

struct AutoSaveDraft {
    QString id;
    QString filePath;
    QString title;
    QByteArray payload;
    qint64 updatedAt = 0;
};

class AutoSaveManager {
public:
    explicit AutoSaveManager(const QString &dbPath = {});
    ~AutoSaveManager();

    bool isReady() const { return ready_; }
    QString lastError() const { return lastError_; }

    bool saveDraft(const QString &id, const QString &filePath, const QString &title,
                   const QByteArray &payload, QString &error);
    bool removeDraft(const QString &id);
    QList<AutoSaveDraft> listDrafts() const;
    bool clearAll();

    static QString defaultDbPath();

private:
    bool initDb();
    QString dbPath_;
    QString connectionName_;
    QString lastError_;
    bool ready_ = false;
};

} // namespace Simhi::Word
