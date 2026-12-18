#pragma once
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>

namespace Simhi {

struct ZipEntry {
    QString name;
    QByteArray data;
};

class ZipArchive {
public:
    static bool write(const QList<ZipEntry> &entries, QByteArray &out, QString &error);
    static bool read(const QByteArray &data, QHash<QString, QByteArray> &entries, QString &error);
};

} // namespace Simhi
