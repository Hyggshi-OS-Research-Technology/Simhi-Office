#include "Core/FileIO.h"
#include <QFile>
#include <QSaveFile>

namespace Simhi {
bool readFile(const QString &path, QByteArray &data, QString &error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { error = file.errorString(); return false; }
    data = file.readAll();
    if (file.error() != QFileDevice::NoError) { error = file.errorString(); return false; }
    return true;
}
bool writeFile(const QString &path, const QByteArray &data, QString &error) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) { error = file.errorString(); return false; }
    if (file.write(data) != data.size()) { error = file.errorString(); file.cancelWriting(); return false; }
    if (!file.commit()) { error = file.errorString(); return false; }
    return true;
}
}
