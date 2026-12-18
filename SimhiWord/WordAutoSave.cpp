#include "SimhiWord/WordAutoSave.h"
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>

namespace Simhi::Word {

QString AutoSaveManager::defaultDbPath() {
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty()) dir = QDir::homePath() + QStringLiteral("/.local/share/SimhiOffice");
    return dir + QStringLiteral("/autosave.db");
}

AutoSaveManager::AutoSaveManager(const QString &dbPath)
    : dbPath_(dbPath.isEmpty() ? defaultDbPath() : dbPath),
      connectionName_(QStringLiteral("simhi_autosave_") + QUuid::createUuid().toString(QUuid::WithoutBraces)) {
    ready_ = initDb();
}

AutoSaveManager::~AutoSaveManager() {
    if (QSqlDatabase::contains(connectionName_)) {
        {
            QSqlDatabase db = QSqlDatabase::database(connectionName_, false);
            if (db.isOpen()) db.close();
        }
        QSqlDatabase::removeDatabase(connectionName_);
    }
}

bool AutoSaveManager::initDb() {
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        lastError_ = QStringLiteral("Trình điều khiển QSQLITE không khả dụng.");
        return false;
    }
    const QFileInfo info(dbPath_);
    QDir().mkpath(info.absolutePath());

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName_);
    db.setDatabaseName(dbPath_);
    if (!db.open()) {
        lastError_ = db.lastError().text();
        return false;
    }
    QSqlQuery q(db);
    if (!q.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS autosave_drafts ("
            "id TEXT PRIMARY KEY, "
            "file_path TEXT NOT NULL DEFAULT '', "
            "title TEXT NOT NULL DEFAULT '', "
            "payload BLOB NOT NULL, "
            "updated_at INTEGER NOT NULL)"))) {
        lastError_ = q.lastError().text();
        return false;
    }
    return true;
}

bool AutoSaveManager::saveDraft(const QString &id, const QString &filePath, const QString &title,
                                const QByteArray &payload, QString &error) {
    error.clear();
    if (!ready_) {
        error = lastError_;
        return false;
    }
    QSqlDatabase db = QSqlDatabase::database(connectionName_);
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO autosave_drafts (id, file_path, title, payload, updated_at) "
        "VALUES (:id, :path, :title, :payload, :ts) "
        "ON CONFLICT(id) DO UPDATE SET "
        "file_path = excluded.file_path, "
        "title = excluded.title, "
        "payload = excluded.payload, "
        "updated_at = excluded.updated_at"));
    q.bindValue(QStringLiteral(":id"), id);
    q.bindValue(QStringLiteral(":path"), filePath);
    q.bindValue(QStringLiteral(":title"), title);
    q.bindValue(QStringLiteral(":payload"), payload);
    q.bindValue(QStringLiteral(":ts"), QDateTime::currentSecsSinceEpoch());
    if (!q.exec()) {
        error = q.lastError().text();
        return false;
    }
    return true;
}

bool AutoSaveManager::removeDraft(const QString &id) {
    if (!ready_) return false;
    QSqlDatabase db = QSqlDatabase::database(connectionName_);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("DELETE FROM autosave_drafts WHERE id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    return q.exec();
}

QList<AutoSaveDraft> AutoSaveManager::listDrafts() const {
    QList<AutoSaveDraft> result;
    if (!ready_) return result;
    QSqlDatabase db = QSqlDatabase::database(connectionName_);
    QSqlQuery q(db);
    if (!q.exec(QStringLiteral(
            "SELECT id, file_path, title, payload, updated_at FROM autosave_drafts ORDER BY updated_at DESC"))) {
        return result;
    }
    while (q.next()) {
        AutoSaveDraft d;
        d.id = q.value(0).toString();
        d.filePath = q.value(1).toString();
        d.title = q.value(2).toString();
        d.payload = q.value(3).toByteArray();
        d.updatedAt = q.value(4).toLongLong();
        result.append(d);
    }
    return result;
}

bool AutoSaveManager::clearAll() {
    if (!ready_) return false;
    QSqlDatabase db = QSqlDatabase::database(connectionName_);
    QSqlQuery q(db);
    return q.exec(QStringLiteral("DELETE FROM autosave_drafts"));
}

} // namespace Simhi::Word
