#pragma once
#include "SimhiWord/WordTypes.h"

class QTextDocument;
class QTextEdit;
class QWidget;

namespace Simhi::Word {

void showFindReplaceDialog(QWidget *parent, QTextEdit *editor);
bool showPageSetupDialog(QWidget *parent, PageSetup &setup);
void showDocumentStatsDialog(QWidget *parent, const QTextDocument *doc);
void showSpecialCharDialog(QWidget *parent, QTextEdit *editor);

} // namespace Simhi::Word
