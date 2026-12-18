#pragma once
#include "SimhiWord/WordTools.h"
#include <QByteArray>
#include <QString>

class QTextDocument;

namespace Simhi::Word {

bool exportDocx(const QTextDocument &document, const DocumentSettings &settings, QByteArray &out, QString &error);
bool importDocx(const QByteArray &data, QTextDocument &document, DocumentSettings &settings, QString &error);

} // namespace Simhi::Word
