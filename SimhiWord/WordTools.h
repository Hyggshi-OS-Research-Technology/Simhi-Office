#pragma once
#include "Core/Csv.h"
#include <QByteArray>
#include <QImage>
#include <QJsonObject>
#include <QList>
#include <QPageLayout>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTextBlock>
#include <functional>

class QPagedPaintDevice;
class QTextCharFormat;
class QTextCursor;
class QTextDocument;

// Logic for Simhi Word that does not depend on the window, so it can be tested
// headless. Feature scope follows WordCraft's public feature list; no WordCraft
// source code is used.
namespace Simhi::Word {

// Page setup, header/footer and word goal. Stored as the optional "page" key of
// the .simhiword JSON (version 2 readers that predate it simply ignore it).
struct DocumentSettings {
    QString pageSize = QStringLiteral("A4"); // A3, A4, A5, Letter, Legal
    bool landscape = false;
    double marginTop = 25, marginBottom = 25, marginLeft = 25, marginRight = 25; // mm
    QString header, footer;
    bool pageNumbers = true;
    int wordGoal = 0; // 0 = no goal
    QPageLayout pageLayout() const;
    QJsonObject toJson() const;
    static DocumentSettings fromJson(const QJsonObject &object); // clamps invalid values
    static QStringList pageSizes();
};

struct Stats { int words = 0, characters = 0, charactersNoSpaces = 0, paragraphs = 0, sentences = 0; };
Stats countText(const QString &plain);
int readingMinutes(int words); // ~200 words/minute, 0 for an empty document

struct Heading { int level = 0; QString text; int position = 0; };
QList<Heading> headings(const QTextDocument &document);

// Pagination identical to PDF export (same layout engine and page size).
int pageCount(const QTextDocument &document, const DocumentSettings &settings);
QList<int> headingPages(const QTextDocument &document, const DocumentSettings &settings);

// Paragraph styles used by the style gallery. Values double as combo box indices.
enum class Style { Normal = 0, Heading1, Heading2, Heading3, Title, Subtitle, Quote };
QList<QTextBlock> selectedBlocks(const QTextCursor &cursor); // caret => its block
void applyStyle(QTextCursor cursor, Style style);

enum class CaseMode { Upper, Lower, Title, Sentence };
void changeCase(QTextCursor cursor, CaseMode mode); // keeps per-character formatting
// Apply fn to the character format of every fragment of the selection.
void mapCharFormats(QTextCursor cursor, const std::function<void(QTextCharFormat &)> &fn);
void clearFormatting(QTextCursor cursor);

// Table of contents: a snapshot of the headings with estimated page numbers.
QString tocTitle();
bool insertToc(QTextCursor cursor, const DocumentSettings &settings); // false if there are no headings
bool updateToc(QTextDocument &document, const DocumentSettings &settings); // false if none found

// Mail merge. Placeholders look like {{Field}} (case-insensitive, matches the CSV header row).
constexpr int maxMergeRecords = 1000;
bool mergeDocument(const QTextDocument &templ, const CsvRows &rows, QTextDocument &out, QStringList &unknownFields, QString &error);
QStringList placeholders(const QTextDocument &templ);

// Images and exports.
QSet<QString> imageNames(const QTextDocument &document);
QImage resourceImage(const QTextDocument &document, const QString &name);
constexpr qsizetype maxImageBytes = 20 * 1024 * 1024;
bool encodeImagePng(const QImage &image, QByteArray &png); // false if encoding fails or exceeds maxImageBytes
bool exportHtml(const QTextDocument &document, QByteArray &out, QString &error); // images inlined as data URIs
QByteArray exportMarkdown(const QTextDocument &document);
bool exportOdt(const QTextDocument &document, QByteArray &out, QString &error);
bool printDocument(const QTextDocument &document, const DocumentSettings &settings, QPagedPaintDevice &device, QString &error);
bool exportPdf(const QTextDocument &document, const DocumentSettings &settings, QByteArray &out, QString &error);

bool decodeUtf8(const QByteArray &data, QString &text, QString &error);

struct Template { QString id, title, html; };
QList<Template> templates();
}
