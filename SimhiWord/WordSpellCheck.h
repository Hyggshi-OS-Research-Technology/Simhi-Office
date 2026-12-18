#pragma once
#include <QSet>
#include <QString>
#include <QStringList>
#include <QSyntaxHighlighter>

class QTextDocument;
class QTextEdit;
class QWidget;

namespace Simhi::Word {

class SpellChecker {
public:
    SpellChecker();

    bool isCorrect(const QString &word) const;
    QStringList suggestions(const QString &word, int maxSuggestions = 5) const;

    void addWord(const QString &word);
    void ignoreWord(const QString &word);
    bool isVietnameseSyllableValid(const QString &word) const;

    static QStringList extractWords(const QString &text, QList<QPair<int, int>> *spans = nullptr);

private:
    QSet<QString> englishWords_;
    QSet<QString> userWords_;
    QSet<QString> ignoredWords_;
};

class SpellHighlighter : public QSyntaxHighlighter {
public:
    SpellHighlighter(QTextDocument *document, const SpellChecker *checker);
    void setEnabled(bool enabled);
    bool isEnabled() const { return enabled_; }

protected:
    void highlightBlock(const QString &text) override;

private:
    const SpellChecker *checker_;
    bool enabled_ = false;
};

void showSpellCheckDialog(QWidget *parent, QTextEdit *editor, SpellChecker &checker);

} // namespace Simhi::Word
