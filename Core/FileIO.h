#pragma once
#include <QByteArray>
#include <QString>

namespace Simhi {
bool readFile(const QString &path, QByteArray &data, QString &error);
bool writeFile(const QString &path, const QByteArray &data, QString &error);
}
