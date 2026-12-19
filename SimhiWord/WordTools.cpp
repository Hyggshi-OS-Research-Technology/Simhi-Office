#include "SimhiWord/WordTools.h"
#include <QAbstractTextDocumentLayout>
#include <QBuffer>
#include <QHash>
#include <QJsonArray>
#include <QPageSize>
#include <QPainter>
#include <QPagedPaintDevice>
#include <QPdfWriter>
#include <QPixmap>
#include <QRegularExpression>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextDocumentWriter>
#include <QTextFragment>
#include <QTextList>
#include <QStringDecoder>
#include <QUrl>
#include <cmath>
#include <memory>

namespace Simhi::Word {
namespace {
struct SizeName { const char *name; QPageSize::PageSizeId id; };
constexpr SizeName sizeNames[] = {{"A3", QPageSize::A3}, {"A4", QPageSize::A4}, {"A5", QPageSize::A5}, {"Letter", QPageSize::Letter}, {"Legal", QPageSize::Legal}};
double clampMargin(const QJsonValue &v, double fallback) {
    const double d = v.toDouble(fallback);
    return std::isfinite(d) ? qBound(0.0, d, 50.0) : fallback;
}
QString limited(const QJsonValue &v) { return v.toString().left(200); }

// A document clone laid out exactly as it will be printed on `device`.
struct Prepared { std::unique_ptr<QTextDocument> doc; QRectF body; };
Prepared prepare(const QTextDocument &source, QPagedPaintDevice &device) {
    Prepared p; p.doc.reset(source.clone()); p.doc->setUseDesignMetrics(true); p.doc->setDocumentMargin(0);
    { auto ff = p.doc->rootFrame()->frameFormat(); ff.setMargin(0); p.doc->rootFrame()->setFrameFormat(ff); } // on-screen page margins must not leak into the export
    p.doc->documentLayout()->setPaintDevice(&device);
    p.body = device.pageLayout().paintRectPixels(device.logicalDpiX());
    p.doc->setPageSize(p.body.size());
    return p;
}
const QRegularExpression &tocEntryPattern() { static const QRegularExpression re(QStringLiteral("^.+ … \\d+$")); return re; }
QString tocLine(const Heading &h, int page) { return h.text + QStringLiteral(" … ") + QString::number(page); }
}

QStringList DocumentSettings::pageSizes() { QStringList names; for (const auto &s : sizeNames) names << QString::fromLatin1(s.name); return names; }
QPageLayout DocumentSettings::pageLayout() const {
    QPageSize::PageSizeId id = QPageSize::A4;
    for (const auto &s : sizeNames) if (pageSize == QLatin1String(s.name)) id = s.id;
    return QPageLayout(QPageSize(id), landscape ? QPageLayout::Landscape : QPageLayout::Portrait, QMarginsF(marginLeft, marginTop, marginRight, marginBottom), QPageLayout::Millimeter);
}
QJsonObject DocumentSettings::toJson() const {
    return {{"size", pageSize}, {"landscape", landscape}, {"margins", QJsonArray{marginTop, marginRight, marginBottom, marginLeft}},
            {"header", header}, {"footer", footer}, {"pageNumbers", pageNumbers}, {"wordGoal", wordGoal}};
}
DocumentSettings DocumentSettings::fromJson(const QJsonObject &o) {
    DocumentSettings s;
    if (pageSizes().contains(o.value("size").toString())) s.pageSize = o.value("size").toString();
    s.landscape = o.value("landscape").toBool(false);
    const auto m = o.value("margins").toArray();
    if (m.size() == 4) { s.marginTop = clampMargin(m[0], 25); s.marginRight = clampMargin(m[1], 25); s.marginBottom = clampMargin(m[2], 25); s.marginLeft = clampMargin(m[3], 25); }
    s.header = limited(o.value("header")); s.footer = limited(o.value("footer"));
    s.pageNumbers = o.value("pageNumbers").toBool(true);
    s.wordGoal = qBound(0, o.value("wordGoal").toInt(0), 1000000);
    return s;
}

Stats countText(const QString &plain) {
    Stats s; s.characters = int(plain.size());
    for (const QChar c : plain) if (!c.isSpace()) ++s.charactersNoSpaces;
    static const QRegularExpression word(QStringLiteral("[\\p{L}\\p{N}]+(?:['’][\\p{L}\\p{N}]+)*"), QRegularExpression::UseUnicodePropertiesOption);
    auto words = word.globalMatch(plain); while (words.hasNext()) { words.next(); ++s.words; }
    for (const auto &line : plain.split(QRegularExpression(QStringLiteral("[\\n\\x{2029}]")))) if (!line.trimmed().isEmpty()) ++s.paragraphs;
    static const QRegularExpression boundary(QStringLiteral("[.!?…]+(?=\\s|$)|[\\n\\x{2029}]+"));
    static const QRegularExpression hasWord(QStringLiteral("[\\p{L}\\p{N}]"), QRegularExpression::UseUnicodePropertiesOption);
    for (const auto &part : plain.split(boundary)) if (hasWord.match(part).hasMatch()) ++s.sentences;
    return s;
}
int readingMinutes(int words) { return words <= 0 ? 0 : (words + 199) / 200; }

QList<Heading> headings(const QTextDocument &document) {
    QList<Heading> list;
    for (QTextBlock b = document.begin(); b.isValid(); b = b.next()) {
        const int level = b.blockFormat().headingLevel(); const QString text = b.text().trimmed();
        if (level >= 1 && level <= 6 && !text.isEmpty()) list.append({level, text, b.position()});
    }
    return list;
}

int pageCount(const QTextDocument &document, const DocumentSettings &settings) {
    QByteArray sink; QBuffer buffer(&sink); QPdfWriter writer(&buffer); writer.setPageLayout(settings.pageLayout());
    return qMax(1, prepare(document, writer).doc->pageCount());
}
QList<int> headingPages(const QTextDocument &document, const DocumentSettings &settings) {
    QByteArray sink; QBuffer buffer(&sink); QPdfWriter writer(&buffer); writer.setPageLayout(settings.pageLayout());
    auto p = prepare(document, writer); p.doc->pageCount(); // force a full layout
    QList<int> pages; const qreal height = qMax<qreal>(1, p.body.height());
    for (QTextBlock b = p.doc->begin(); b.isValid(); b = b.next()) {
        const int level = b.blockFormat().headingLevel();
        if (level >= 1 && level <= 6 && !b.text().trimmed().isEmpty()) pages.append(int(p.doc->documentLayout()->blockBoundingRect(b).top() / height) + 1);
    }
    return pages;
}

QList<QTextBlock> selectedBlocks(const QTextCursor &cursor) {
    QList<QTextBlock> blocks; const QTextDocument *doc = cursor.document(); if (!doc) return blocks;
    const int start = cursor.selectionStart(), end = cursor.selectionEnd();
    for (QTextBlock b = doc->findBlock(start); b.isValid() && (blocks.isEmpty() || b.position() < end); b = b.next()) blocks.append(b);
    return blocks;
}

void applyStyle(QTextCursor cursor, Style style) {
    struct Spec { int heading; double size; bool bold, italic; Qt::Alignment align; double left, top, bottom; };
    Spec spec{0, 12, false, false, Qt::AlignLeft, 0, 0, 0};
    switch (style) {
    case Style::Heading1: spec = {1, 22, true, false, Qt::AlignLeft, 0, 12, 6}; break;
    case Style::Heading2: spec = {2, 18, true, false, Qt::AlignLeft, 0, 10, 4}; break;
    case Style::Heading3: spec = {3, 15, true, false, Qt::AlignLeft, 0, 8, 4}; break;
    case Style::Title: spec = {0, 26, true, false, Qt::AlignHCenter, 0, 0, 8}; break;
    case Style::Subtitle: spec = {0, 16, false, false, Qt::AlignHCenter, 0, 0, 8}; break;
    case Style::Quote: spec = {0, 12, false, true, Qt::AlignLeft, 36, 4, 4}; break;
    case Style::Normal: break;
    }
    const auto blocks = selectedBlocks(cursor);
    cursor.beginEditBlock();
    for (const auto &block : blocks) {
        QTextBlockFormat bf; bf.setHeadingLevel(spec.heading); bf.setAlignment(spec.align); bf.setLeftMargin(spec.left); bf.setTopMargin(spec.top); bf.setBottomMargin(spec.bottom);
        QTextCharFormat cf; cf.setFontPointSize(spec.size); cf.setFontWeight(spec.bold ? QFont::Bold : QFont::Normal); cf.setFontItalic(spec.italic);
        QTextCursor bc(block); bc.mergeBlockFormat(bf); bc.mergeBlockCharFormat(cf);
        bc.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor); bc.mergeCharFormat(cf);
    }
    cursor.endEditBlock();
}

void mapCharFormats(QTextCursor cursor, const std::function<void(QTextCharFormat &)> &fn) {
    struct Segment { int start, end; QTextCharFormat format; };
    QList<Segment> segments; const int start = cursor.selectionStart(), end = cursor.selectionEnd();
    if (start == end) return;
    for (const auto &b : selectedBlocks(cursor))
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const auto f = it.fragment(); const int a = qMax(f.position(), start), e = qMin(f.position() + f.length(), end);
            if (f.isValid() && a < e) segments.append({a, e, f.charFormat()});
        }
    QTextCursor edit(cursor.document()); edit.beginEditBlock();
    for (auto &s : segments) { fn(s.format); edit.setPosition(s.start); edit.setPosition(s.end, QTextCursor::KeepAnchor); edit.setCharFormat(s.format); }
    edit.endEditBlock();
}

void changeCase(QTextCursor cursor, CaseMode mode) {
    if (!cursor.hasSelection()) { cursor.select(QTextCursor::WordUnderCursor); if (!cursor.hasSelection()) return; }
    struct Edit { int start, end; QString text; QTextCharFormat format; };
    QList<Edit> edits; const int start = cursor.selectionStart(), end = cursor.selectionEnd();
    for (const auto &b : selectedBlocks(cursor)) {
        bool newWord = true, capitalize = true; // state restarts at every paragraph
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const auto f = it.fragment(); if (!f.isValid()) continue;
            const int a = qMax(f.position(), start), e = qMin(f.position() + f.length(), end); if (a >= e) { continue; }
            const QString text = f.text().mid(a - f.position(), e - a); QString mapped = text;
            if (f.charFormat().isImageFormat()) { newWord = true; continue; }
            for (qsizetype i = 0; i < text.size(); ++i) {
                const QChar c = text.at(i);
                switch (mode) {
                case CaseMode::Upper: mapped[i] = c.toUpper(); break;
                case CaseMode::Lower: mapped[i] = c.toLower(); break;
                case CaseMode::Title:
                    if (c.isLetterOrNumber()) { mapped[i] = newWord ? c.toUpper() : c.toLower(); newWord = false; }
                    else if (!((c == u'\'' || c == u'’') && !newWord)) newWord = true;
                    break;
                case CaseMode::Sentence:
                    if (c.isLetter()) { mapped[i] = capitalize ? c.toUpper() : c.toLower(); capitalize = false; }
                    else if (c == u'.' || c == u'!' || c == u'?' || c == u'…') capitalize = true;
                    break;
                }
            }
            if (mapped != text) edits.append({a, e, mapped, f.charFormat()});
        }
    }
    QTextCursor edit(cursor.document()); edit.beginEditBlock();
    for (const auto &item : edits) {
        edit.setPosition(item.start); edit.setPosition(item.end, QTextCursor::KeepAnchor); edit.insertText(item.text);
        edit.setPosition(item.start); edit.setPosition(item.end, QTextCursor::KeepAnchor); edit.setCharFormat(item.format); // insertText may inherit the neighbour's format
    }
    edit.endEditBlock();
}

void clearFormatting(QTextCursor cursor) {
    if (!cursor.hasSelection()) { cursor.movePosition(QTextCursor::StartOfBlock); cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor); }
    const auto blocks = selectedBlocks(cursor);
    cursor.beginEditBlock();
    mapCharFormats(cursor, [](QTextCharFormat &f) { if (!f.isImageFormat() && !f.isAnchor()) f = QTextCharFormat(); });
    for (const auto &block : blocks) {
        QTextBlockFormat bf; bf.setHeadingLevel(0); bf.setAlignment(Qt::AlignLeft); bf.setIndent(0); bf.setLeftMargin(0); bf.setTopMargin(0); bf.setBottomMargin(0);
        bf.setLineHeight(0, QTextBlockFormat::SingleHeight);
        QTextCursor bc(block); bc.mergeBlockFormat(bf); bc.setBlockCharFormat(QTextCharFormat());
    }
    cursor.endEditBlock();
}

QString tocTitle() { return QStringLiteral("Mục lục"); }

static void refreshTocNumbers(QTextDocument &doc, int titlePosition, const DocumentSettings &settings) {
    for (int pass = 0; pass < 2; ++pass) {
        const auto hs = headings(doc); const auto pages = headingPages(doc, settings); bool changed = false;
        QTextBlock b = doc.findBlock(titlePosition).next();
        for (int i = 0; i < hs.size() && i < pages.size() && b.isValid() && tocEntryPattern().match(b.text()).hasMatch(); ++i, b = b.next()) {
            const QString line = tocLine(hs[i], pages[i]);
            if (b.text() == line) continue;
            QTextCursor c(b); c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor); c.insertText(line); changed = true;
        }
        if (!changed) break;
    }
}

bool insertToc(QTextCursor cursor, const DocumentSettings &settings) {
    QTextDocument *doc = cursor.document(); const auto hs = headings(*doc);
    if (hs.isEmpty()) return false;
    cursor.beginEditBlock();
    if (cursor.hasSelection()) cursor.removeSelectedText();
    if (!cursor.atBlockStart()) cursor.insertBlock();
    const QTextBlockFormat originalBlock = cursor.blockFormat(); const QTextCharFormat originalChar = cursor.blockCharFormat();
    const int titlePosition = cursor.position();
    auto addLine = [&](const QString &text, bool title, int indent) {
        QTextBlockFormat bf; bf.setHeadingLevel(0); bf.setAlignment(Qt::AlignLeft); bf.setIndent(indent); bf.setTopMargin(0); bf.setBottomMargin(title ? 6 : 2); bf.setLeftMargin(0);
        QTextCharFormat cf; cf.setFontPointSize(title ? 16 : 12); cf.setFontWeight(title ? QFont::Bold : QFont::Normal);
        if (auto list = cursor.currentList()) list->remove(cursor.block());
        cursor.setBlockFormat(bf); cursor.setBlockCharFormat(cf); cursor.insertText(text, cf); cursor.insertBlock();
    };
    addLine(tocTitle(), true, 0);
    for (const auto &h : hs) addLine(tocLine(h, 0), false, h.level - 1);
    cursor.setBlockFormat(originalBlock); cursor.setBlockCharFormat(originalChar);
    cursor.endEditBlock();
    refreshTocNumbers(*doc, titlePosition, settings);
    return true;
}

bool updateToc(QTextDocument &doc, const DocumentSettings &settings) {
    for (QTextBlock b = doc.begin(); b.isValid(); b = b.next()) {
        if (b.text().trimmed() != tocTitle()) continue;
        QTextBlock last = b; while (last.next().isValid() && tocEntryPattern().match(last.next().text()).hasMatch()) last = last.next();
        if (last == b) continue; // a lone "Mục lục" line is not a table of contents
        const int start = b.position(); QTextCursor c(&doc); c.setPosition(start);
        c.setPosition(last.next().isValid() ? last.next().position() : last.position() + last.length() - 1, QTextCursor::KeepAnchor);
        c.beginEditBlock(); c.removeSelectedText(); const bool ok = insertToc(c, settings); c.endEditBlock(); return ok;
    }
    return false;
}

QStringList placeholders(const QTextDocument &templ) {
    static const QRegularExpression re(QStringLiteral("\\{\\{\\s*([^{}]+?)\\s*\\}\\}")); QStringList names;
    auto matches = re.globalMatch(templ.toPlainText());
    while (matches.hasNext()) { const QString n = matches.next().captured(1).trimmed(); if (!names.contains(n)) names << n; }
    return names;
}

bool mergeDocument(const QTextDocument &templ, const CsvRows &rows, QTextDocument &out, QStringList &unknownFields, QString &error) {
    error.clear(); unknownFields.clear();
    if (rows.size() < 2) { error = QStringLiteral("Danh sách cần có dòng tiêu đề và ít nhất một bản ghi."); return false; }
    if (rows.size() - 1 > maxMergeRecords) { error = QStringLiteral("Danh sách vượt giới hạn %1 bản ghi.").arg(maxMergeRecords); return false; }
    QHash<QString, int> columns;
    for (int i = 0; i < rows.first().size(); ++i) { const QString name = rows.first().at(i).trimmed().toLower(); if (!name.isEmpty() && !columns.contains(name)) columns.insert(name, i); }
    if (columns.isEmpty()) { error = QStringLiteral("Dòng tiêu đề của danh sách không có tên trường."); return false; }
    static const QRegularExpression re(QStringLiteral("\\{\\{\\s*([^{}]+?)\\s*\\}\\}"));
    out.clear(); out.setDefaultFont(templ.defaultFont());
    for (const auto &name : imageNames(templ)) { const QImage image = resourceImage(templ, name); if (!image.isNull()) out.addResource(QTextDocument::ImageResource, QUrl(name), image); }
    QTextCursor target(&out); QSet<QString> unknown;
    for (qsizetype r = 1; r < rows.size(); ++r) {
        std::unique_ptr<QTextDocument> record(templ.clone()); QTextCursor position(record.get());
        while (true) {
            QTextCursor found = record->find(re, position); if (found.isNull()) break;
            const QString field = re.match(found.selectedText()).captured(1).trimmed(); const int column = columns.value(field.toLower(), -1);
            if (column < 0) { unknown.insert(field); position = found; continue; }
            found.insertText(column < rows[r].size() ? rows[r].at(column) : QString()); position = found;
        }
        if (r > 1) target.insertBlock();
        const int start = target.position(); target.insertFragment(QTextDocumentFragment(record.get()));
        if (r > 1) { QTextCursor first(&out); first.setPosition(start); QTextBlockFormat bf = first.blockFormat(); bf.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore); first.setBlockFormat(bf); }
    }
    unknownFields = QStringList(unknown.begin(), unknown.end()); unknownFields.sort();
    return true;
}

QSet<QString> imageNames(const QTextDocument &doc) {
    QSet<QString> names;
    for (QTextBlock block = doc.begin(); block.isValid(); block = block.next())
        for (auto it = block.begin(); !it.atEnd(); ++it) { const auto f = it.fragment(); if (f.isValid() && f.charFormat().isImageFormat()) names.insert(f.charFormat().toImageFormat().name()); }
    return names;
}
QImage resourceImage(const QTextDocument &document, const QString &name) {
    const QVariant resource = const_cast<QTextDocument &>(document).resource(QTextDocument::ImageResource, QUrl(name));
    QImage image = qvariant_cast<QImage>(resource);
    if (image.isNull() && resource.canConvert<QPixmap>()) image = qvariant_cast<QPixmap>(resource).toImage();
    if (image.isNull() && resource.canConvert<QByteArray>()) image.loadFromData(resource.toByteArray());
    return image;
}
bool encodeImagePng(const QImage &image, QByteArray &png) {
    png.clear(); QBuffer buffer(&png); buffer.open(QIODevice::WriteOnly);
    return image.save(&buffer, "PNG") && png.size() <= maxImageBytes;
}

bool exportHtml(const QTextDocument &document, QByteArray &out, QString &error) {
    error.clear(); QString html = document.toHtml();
    for (const auto &name : imageNames(document)) {
        const QImage image = resourceImage(document, name); QByteArray png;
        if (image.isNull() || !encodeImagePng(image, png)) { error = QStringLiteral("Không thể nhúng ảnh '%1'.").arg(name); return false; }
        html.replace(QStringLiteral("src=\"%1\"").arg(name), QStringLiteral("src=\"data:image/png;base64,%1\"").arg(QString::fromLatin1(png.toBase64())));
    }
    out = html.toUtf8(); return true;
}
QByteArray exportMarkdown(const QTextDocument &document) { return document.toMarkdown().toUtf8(); }
bool exportOdt(const QTextDocument &document, QByteArray &out, QString &error) {
    error.clear(); out.clear(); QBuffer buffer(&out); buffer.open(QIODevice::WriteOnly);
    QTextDocumentWriter writer(&buffer, "ODF");
    if (!writer.write(&document)) { error = QStringLiteral("Không thể tạo tệp ODT."); out.clear(); return false; }
    return true;
}

bool printDocument(const QTextDocument &document, const DocumentSettings &settings, QPagedPaintDevice &device, QString &error) {
    error.clear(); auto p = prepare(document, device);
    QPainter painter(&device);
    if (!painter.isActive()) { error = QStringLiteral("Không thể bắt đầu ghi trang."); return false; }
    const double dpi = device.logicalDpiX(); const QMarginsF m = device.pageLayout().margins(QPageLayout::Point);
    const double top = m.top() * dpi / 72, bottom = m.bottom() * dpi / 72;
    painter.setFont(QFont(QStringLiteral("Sans Serif"), 9)); painter.setPen(Qt::black);
    const int pages = qMax(1, p.doc->pageCount());
    for (int page = 0; page < pages; ++page) {
        if (page) device.newPage();
        painter.save(); painter.translate(0, -page * p.body.height());
        p.doc->drawContents(&painter, QRectF(0, page * p.body.height(), p.body.width(), p.body.height())); painter.restore();
        if (!settings.header.isEmpty()) painter.drawText(QRectF(0, -top, p.body.width(), top), Qt::AlignCenter, settings.header);
        const QRectF footer(0, p.body.height(), p.body.width(), bottom);
        if (!settings.footer.isEmpty()) painter.drawText(footer, Qt::AlignVCenter | Qt::AlignLeft, settings.footer);
        if (settings.pageNumbers) painter.drawText(footer, Qt::AlignVCenter | Qt::AlignRight, QString::number(page + 1));
    }
    return painter.end();
}
bool exportPdf(const QTextDocument &document, const DocumentSettings &settings, QByteArray &out, QString &error) {
    out.clear(); QBuffer buffer(&out); buffer.open(QIODevice::WriteOnly);
    QPdfWriter writer(&buffer); writer.setPageLayout(settings.pageLayout()); writer.setCreator(QStringLiteral("Simhi Word"));
    if (!printDocument(document, settings, writer, error)) { out.clear(); return false; }
    return true;
}

bool decodeUtf8(const QByteArray &data, QString &text, QString &error) {
    QStringDecoder decoder(QStringDecoder::Utf8); text = decoder.decode(data);
    if (decoder.hasError() || text.toUtf8() != (data.startsWith("\xef\xbb\xbf") ? data.mid(3) : data)) { error = QStringLiteral("Tệp phải sử dụng mã hóa UTF-8."); text.clear(); return false; }
    return true;
}

QList<Template> templates() {
    const QString title = QStringLiteral("<p align='center' style='font-size:26pt; font-weight:700;'>%1</p>");
    const QString subtitle = QStringLiteral("<p align='center' style='font-size:16pt;'>%1</p>");
    const QString h1 = QStringLiteral("<h1 style='font-size:22pt;'>%1</h1>");
    const QString h2 = QStringLiteral("<h2 style='font-size:18pt;'>%1</h2>");
    return {
        {"blank", QStringLiteral("Trống"), {}},
        {"report", QStringLiteral("Báo cáo"),
         title.arg(QStringLiteral("Tiêu đề báo cáo")) + subtitle.arg(QStringLiteral("Đơn vị · Ngày tháng năm")) +
         h1.arg(QStringLiteral("Tóm tắt")) + QStringLiteral("<p>Nêu ngắn gọn mục tiêu, kết quả chính và đề xuất.</p>") +
         h1.arg(QStringLiteral("Giới thiệu")) + QStringLiteral("<p>Bối cảnh và phạm vi của báo cáo.</p>") +
         h1.arg(QStringLiteral("Nội dung")) + h2.arg(QStringLiteral("Phương pháp")) + QStringLiteral("<p>…</p>") + h2.arg(QStringLiteral("Kết quả")) + QStringLiteral("<p>…</p>") +
         h1.arg(QStringLiteral("Kết luận")) + QStringLiteral("<p>…</p>")},
        {"letter", QStringLiteral("Thư / Đơn"),
         QStringLiteral("<p align='right'>Địa điểm, ngày … tháng … năm …</p><p><b>Kính gửi:</b> …</p><p><b>V/v:</b> …</p>"
                        "<p>Nội dung thư hoặc đơn.</p><p>Trân trọng,</p><p align='right'><b>Họ và tên</b></p>")},
        {"resume", QStringLiteral("Sơ yếu lý lịch"),
         title.arg(QStringLiteral("Họ và tên")) + subtitle.arg(QStringLiteral("Vị trí ứng tuyển · Email · Điện thoại")) +
         h1.arg(QStringLiteral("Mục tiêu nghề nghiệp")) + QStringLiteral("<p>…</p>") + h1.arg(QStringLiteral("Kinh nghiệm")) + QStringLiteral("<ul><li>Thời gian · Công ty · Vai trò</li></ul>") +
         h1.arg(QStringLiteral("Học vấn")) + QStringLiteral("<ul><li>Thời gian · Trường · Ngành</li></ul>") + h1.arg(QStringLiteral("Kỹ năng")) + QStringLiteral("<ul><li>…</li></ul>")},
        {"minutes", QStringLiteral("Biên bản họp"),
         title.arg(QStringLiteral("Biên bản họp")) + QStringLiteral("<p><b>Thời gian:</b> …<br><b>Địa điểm:</b> …<br><b>Thành phần tham dự:</b> …</p>") +
         h1.arg(QStringLiteral("Nội dung thảo luận")) + QStringLiteral("<ol><li>…</li></ol>") + h1.arg(QStringLiteral("Quyết định và việc cần làm")) + QStringLiteral("<ul><li>Việc · Người phụ trách · Hạn</li></ul>")},
    };
}
}
