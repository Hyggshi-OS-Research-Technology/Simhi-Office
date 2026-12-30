#pragma once
#include <QString>

namespace Simhi::I18n {

// Returns the currently selected display language code: "vi" or "en".
QString currentLanguage();

// Applies the language to QCoreApplication by installing/removing the built-in translator.
// Call at startup (before creating widgets) or before reopening windows.
void applyLanguage(const QString &displaySetting);

} // namespace Simhi::I18n
