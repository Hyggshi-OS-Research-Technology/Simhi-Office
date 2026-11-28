#pragma once
#include <QByteArray>
#include <QString>
class QTextDocument;

namespace Simhi::Word {
// The v2 format embeds all referenced images; v1 documents remain readable.
bool encode(const QTextDocument &document, QByteArray &data, QString &error);
bool decode(const QByteArray &data, QTextDocument &document, QString &error);
}
