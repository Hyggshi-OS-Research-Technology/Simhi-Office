#pragma once
#include "SimhiWord/WordTools.h"
#include <QByteArray>
#include <QString>
class QTextDocument;

namespace Simhi::Word {
// The v2 format embeds all referenced images; v1 documents remain readable.
// Page setup lives in an optional "page" key: files written with it still open
// in older v2 readers, which ignore the key.
bool encode(const QTextDocument &document, QByteArray &data, QString &error);
bool encode(const QTextDocument &document, const DocumentSettings &settings, QByteArray &data, QString &error);
bool decode(const QByteArray &data, QTextDocument &document, QString &error);
bool decode(const QByteArray &data, QTextDocument &document, DocumentSettings &settings, QString &error);
}
