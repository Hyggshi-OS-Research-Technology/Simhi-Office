#include "SimhiWord/WordDocx.h"
#include "Core/Zip.h"
#include <QBuffer>
#include <QHash>
#include <QImage>
#include <QPageSize>
#include <QSet>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFrame>
#include <QTextImageFormat>
#include <QTextList>
#include <QTextTable>
#include <QUrl>
#include <QUuid>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <cmath>

namespace Simhi::Word {
namespace {

constexpr double kMmToTwips = 56.6929133858; // 1440 / 25.4
constexpr double kPtToTwips = 20.0;
constexpr qint64 kPxToEmu = 9525; // 914400 / 96

const QString kNsW = QStringLiteral("http://schemas.openxmlformats.org/wordprocessingml/2006/main");
const QString kNsR = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships");
const QString kNsWp = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing");
const QString kNsA = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/main");
const QString kNsPic = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/picture");

int mmToTwips(double mm) { return qRound(mm * kMmToTwips); }
double twipsToMm(int twips) { return twips / kMmToTwips; }

struct RelItem {
    QString id;
    QString type;
    QString target;
    bool external = false;
};

struct ExportContext {
    const QTextDocument &doc;
    QList<RelItem> rels;
    QHash<QString, QString> imageRels; // resource name -> rId
    QHash<QString, QString> linkRels;  // href -> rId
    QList<ZipEntry> mediaEntries;
    int nextRelNum = 1;
    int nextImageNum = 1;
    int nextDocPrId = 1;

    QString allocRel(const QString &type, const QString &target, bool external = false) {
        const QString id = QStringLiteral("rId%1").arg(nextRelNum++);
        rels.append({id, type, target, external});
        return id;
    }

    QString ensureImageRel(const QString &name, QString &error) {
        if (imageRels.contains(name)) return imageRels.value(name);
        const QImage img = resourceImage(doc, name);
        if (img.isNull()) {
            error = QStringLiteral("Không thể xuất ảnh '%1'.").arg(name);
            return {};
        }
        QByteArray png;
        if (!encodeImagePng(img, png)) {
            error = QStringLiteral("Không thể mã hóa ảnh '%1' sang PNG.").arg(name);
            return {};
        }
        const QString fileName = QStringLiteral("image%1.png").arg(nextImageNum++);
        mediaEntries.append({QStringLiteral("word/media/%1").arg(fileName), png});
        const QString id = allocRel(
            QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/image"),
            QStringLiteral("media/%1").arg(fileName));
        imageRels.insert(name, id);
        return id;
    }

    QString ensureLinkRel(const QString &href) {
        if (linkRels.contains(href)) return linkRels.value(href);
        const QString id = allocRel(
            QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink"),
            href, true);
        linkRels.insert(href, id);
        return id;
    }
};

void writeRunProps(QXmlStreamWriter &w, const QTextCharFormat &cf) {
    const QStringList families = cf.fontFamilies().toStringList();
    const QString family = !families.isEmpty() ? families.first() : cf.font().family();
    const double pt = cf.fontPointSize();
    const bool bold = cf.fontWeight() >= QFont::Bold;
    const bool italic = cf.fontItalic();
    const bool underline = cf.fontUnderline();
    const bool strike = cf.fontStrikeOut();
    const bool hasColor = cf.hasProperty(QTextFormat::ForegroundBrush) && cf.foreground().color().isValid();
    const bool hasBg = cf.hasProperty(QTextFormat::BackgroundBrush) && cf.background().color().isValid();
    const auto valign = cf.verticalAlignment();

    if (family.isEmpty() && pt <= 0 && !bold && !italic && !underline && !strike && !hasColor && !hasBg &&
        valign == QTextCharFormat::AlignNormal) {
        return;
    }

    w.writeStartElement(QStringLiteral("w:rPr"));
    if (!family.isEmpty()) {
        w.writeEmptyElement(QStringLiteral("w:rFonts"));
        w.writeAttribute(QStringLiteral("w:ascii"), family);
        w.writeAttribute(QStringLiteral("w:hAnsi"), family);
        w.writeAttribute(QStringLiteral("w:cs"), family);
    }
    if (bold) w.writeEmptyElement(QStringLiteral("w:b"));
    if (italic) w.writeEmptyElement(QStringLiteral("w:i"));
    if (strike) w.writeEmptyElement(QStringLiteral("w:strike"));
    if (underline) {
        w.writeEmptyElement(QStringLiteral("w:u"));
        w.writeAttribute(QStringLiteral("w:val"), QStringLiteral("single"));
    }
    if (hasColor) {
        w.writeEmptyElement(QStringLiteral("w:color"));
        w.writeAttribute(QStringLiteral("w:val"), cf.foreground().color().name(QColor::HexRgb).mid(1).toUpper());
    }
    if (pt > 0) {
        const int halfPt = qRound(pt * 2.0);
        w.writeEmptyElement(QStringLiteral("w:sz"));
        w.writeAttribute(QStringLiteral("w:val"), QString::number(halfPt));
        w.writeEmptyElement(QStringLiteral("w:szCs"));
        w.writeAttribute(QStringLiteral("w:val"), QString::number(halfPt));
    }
    if (hasBg) {
        w.writeEmptyElement(QStringLiteral("w:shd"));
        w.writeAttribute(QStringLiteral("w:val"), QStringLiteral("clear"));
        w.writeAttribute(QStringLiteral("w:color"), QStringLiteral("auto"));
        w.writeAttribute(QStringLiteral("w:fill"), cf.background().color().name(QColor::HexRgb).mid(1).toUpper());
    }
    if (valign == QTextCharFormat::AlignSuperScript || valign == QTextCharFormat::AlignSubScript) {
        w.writeEmptyElement(QStringLiteral("w:vertAlign"));
        w.writeAttribute(QStringLiteral("w:val"),
                         valign == QTextCharFormat::AlignSuperScript ? QStringLiteral("superscript")
                                                                     : QStringLiteral("subscript"));
    }
    w.writeEndElement();
}

void writeInlineImage(QXmlStreamWriter &w, ExportContext &ctx, const QTextImageFormat &imgFmt, QString &error) {
    const QString relId = ctx.ensureImageRel(imgFmt.name(), error);
    if (relId.isEmpty()) return;
    const QImage img = resourceImage(ctx.doc, imgFmt.name());
    const double widthPx = imgFmt.width() > 0 ? imgFmt.width() : (img.isNull() ? 200.0 : img.width());
    const double heightPx = imgFmt.height() > 0 ? imgFmt.height() : (img.isNull() ? 200.0 : img.height());
    const qint64 cx = qMax<qint64>(9525, qRound64(widthPx * kPxToEmu));
    const qint64 cy = qMax<qint64>(9525, qRound64(heightPx * kPxToEmu));
    const int docPrId = ctx.nextDocPrId++;

    w.writeStartElement(QStringLiteral("w:r"));
    w.writeStartElement(QStringLiteral("w:drawing"));
    w.writeStartElement(QStringLiteral("wp:inline"));
    w.writeAttribute(QStringLiteral("distT"), QStringLiteral("0"));
    w.writeAttribute(QStringLiteral("distB"), QStringLiteral("0"));
    w.writeAttribute(QStringLiteral("distL"), QStringLiteral("0"));
    w.writeAttribute(QStringLiteral("distR"), QStringLiteral("0"));

    w.writeEmptyElement(QStringLiteral("wp:extent"));
    w.writeAttribute(QStringLiteral("cx"), QString::number(cx));
    w.writeAttribute(QStringLiteral("cy"), QString::number(cy));

    w.writeEmptyElement(QStringLiteral("wp:docPr"));
    w.writeAttribute(QStringLiteral("id"), QString::number(docPrId));
    w.writeAttribute(QStringLiteral("name"), QStringLiteral("Picture %1").arg(docPrId));

    w.writeStartElement(QStringLiteral("a:graphic"));
    w.writeAttribute(QStringLiteral("xmlns:a"), kNsA);
    w.writeStartElement(QStringLiteral("a:graphicData"));
    w.writeAttribute(QStringLiteral("uri"), kNsPic);
    w.writeStartElement(QStringLiteral("pic:pic"));
    w.writeAttribute(QStringLiteral("xmlns:pic"), kNsPic);

    w.writeStartElement(QStringLiteral("pic:nvPicPr"));
    w.writeEmptyElement(QStringLiteral("pic:cNvPr"));
    w.writeAttribute(QStringLiteral("id"), QString::number(docPrId));
    w.writeAttribute(QStringLiteral("name"), QStringLiteral("image%1.png").arg(docPrId));
    w.writeEmptyElement(QStringLiteral("pic:cNvPicPr"));
    w.writeEndElement();

    w.writeStartElement(QStringLiteral("pic:blipFill"));
    w.writeEmptyElement(QStringLiteral("a:blip"));
    w.writeAttribute(QStringLiteral("r:embed"), relId);
    w.writeStartElement(QStringLiteral("a:stretch"));
    w.writeEmptyElement(QStringLiteral("a:fillRect"));
    w.writeEndElement();
    w.writeEndElement();

    w.writeStartElement(QStringLiteral("pic:spPr"));
    w.writeStartElement(QStringLiteral("a:xfrm"));
    w.writeEmptyElement(QStringLiteral("a:off"));
    w.writeAttribute(QStringLiteral("x"), QStringLiteral("0"));
    w.writeAttribute(QStringLiteral("y"), QStringLiteral("0"));
    w.writeEmptyElement(QStringLiteral("a:ext"));
    w.writeAttribute(QStringLiteral("cx"), QString::number(cx));
    w.writeAttribute(QStringLiteral("cy"), QString::number(cy));
    w.writeEndElement();
    w.writeStartElement(QStringLiteral("a:prstGeom"));
    w.writeAttribute(QStringLiteral("prst"), QStringLiteral("rect"));
    w.writeEmptyElement(QStringLiteral("a:avLst"));
    w.writeEndElement();
    w.writeEndElement();

    w.writeEndElement(); // pic:pic
    w.writeEndElement(); // a:graphicData
    w.writeEndElement(); // a:graphic
    w.writeEndElement(); // wp:inline
    w.writeEndElement(); // w:drawing
    w.writeEndElement(); // w:r
}

bool writeParagraph(QXmlStreamWriter &w, ExportContext &ctx, const QTextBlock &block, QString &error) {
    const QTextBlockFormat bf = block.blockFormat();
    w.writeStartElement(QStringLiteral("w:p"));

    w.writeStartElement(QStringLiteral("w:pPr"));
    const int heading = bf.headingLevel();
    if (heading >= 1 && heading <= 3) {
        w.writeEmptyElement(QStringLiteral("w:pStyle"));
        w.writeAttribute(QStringLiteral("w:val"), QStringLiteral("Heading%1").arg(heading));
    }
    if (bf.pageBreakPolicy() & QTextFormat::PageBreak_AlwaysBefore) {
        w.writeEmptyElement(QStringLiteral("w:pageBreakBefore"));
    }
    if (QTextList *list = block.textList()) {
        const auto style = list->format().style();
        const int numId = (style == QTextListFormat::ListDecimal || style == QTextListFormat::ListLowerAlpha ||
                           style == QTextListFormat::ListUpperAlpha || style == QTextListFormat::ListLowerRoman ||
                           style == QTextListFormat::ListUpperRoman)
                              ? 1
                              : 2;
        w.writeStartElement(QStringLiteral("w:numPr"));
        w.writeEmptyElement(QStringLiteral("w:ilvl"));
        w.writeAttribute(QStringLiteral("w:val"), QString::number(qMax(0, list->format().indent() - 1)));
        w.writeEmptyElement(QStringLiteral("w:numId"));
        w.writeAttribute(QStringLiteral("w:val"), QString::number(numId));
        w.writeEndElement();
    }
    if (bf.topMargin() > 0 || bf.bottomMargin() > 0 ||
        (bf.lineHeightType() == QTextBlockFormat::ProportionalHeight && bf.lineHeight() > 0)) {
        w.writeEmptyElement(QStringLiteral("w:spacing"));
        if (bf.topMargin() > 0)
            w.writeAttribute(QStringLiteral("w:before"), QString::number(qRound(bf.topMargin() * kPtToTwips)));
        if (bf.bottomMargin() > 0)
            w.writeAttribute(QStringLiteral("w:after"), QString::number(qRound(bf.bottomMargin() * kPtToTwips)));
        if (bf.lineHeightType() == QTextBlockFormat::ProportionalHeight && bf.lineHeight() > 0) {
            w.writeAttribute(QStringLiteral("w:line"), QString::number(qRound(bf.lineHeight() * 2.4)));
            w.writeAttribute(QStringLiteral("w:lineRule"), QStringLiteral("auto"));
        }
    }
    const int leftTwips = qRound(bf.leftMargin() * kPtToTwips) + bf.indent() * 720;
    if (leftTwips > 0) {
        w.writeEmptyElement(QStringLiteral("w:ind"));
        w.writeAttribute(QStringLiteral("w:left"), QString::number(leftTwips));
    }
    const Qt::Alignment align = bf.alignment();
    QString jc;
    if (align & Qt::AlignHCenter) jc = QStringLiteral("center");
    else if (align & Qt::AlignRight) jc = QStringLiteral("right");
    else if (align & Qt::AlignJustify) jc = QStringLiteral("both");
    if (!jc.isEmpty()) {
        w.writeEmptyElement(QStringLiteral("w:jc"));
        w.writeAttribute(QStringLiteral("w:val"), jc);
    }
    w.writeEndElement(); // w:pPr

    for (auto it = block.begin(); !it.atEnd(); ++it) {
        const QTextFragment frag = it.fragment();
        if (!frag.isValid()) continue;
        const QTextCharFormat cf = frag.charFormat();
        if (cf.isImageFormat()) {
            writeInlineImage(w, ctx, cf.toImageFormat(), error);
            if (!error.isEmpty()) return false;
            continue;
        }
        const QString text = frag.text();
        if (text.isEmpty()) continue;

        const bool isLink = cf.isAnchor() && !cf.anchorHref().isEmpty();
        if (isLink) {
            const QString relId = ctx.ensureLinkRel(cf.anchorHref());
            w.writeStartElement(QStringLiteral("w:hyperlink"));
            w.writeAttribute(QStringLiteral("r:id"), relId);
        }

        w.writeStartElement(QStringLiteral("w:r"));
        writeRunProps(w, cf);
        const QStringList parts = text.split(QChar(0x2028)); // line separator
        for (int i = 0; i < parts.size(); ++i) {
            if (i > 0) w.writeEmptyElement(QStringLiteral("w:br"));
            if (!parts[i].isEmpty()) {
                w.writeStartElement(QStringLiteral("w:t"));
                w.writeAttribute(QStringLiteral("xml:space"), QStringLiteral("preserve"));
                w.writeCharacters(parts[i]);
                w.writeEndElement();
            }
        }
        w.writeEndElement(); // w:r

        if (isLink) w.writeEndElement(); // w:hyperlink
    }

    if (bf.pageBreakPolicy() & QTextFormat::PageBreak_AlwaysAfter) {
        w.writeStartElement(QStringLiteral("w:r"));
        w.writeEmptyElement(QStringLiteral("w:br"));
        w.writeAttribute(QStringLiteral("w:type"), QStringLiteral("page"));
        w.writeEndElement();
    }

    w.writeEndElement(); // w:p
    return true;
}

bool writeTable(QXmlStreamWriter &w, ExportContext &ctx, QTextTable *table, QString &error) {
    const int rows = table->rows();
    const int cols = table->columns();
    if (rows <= 0 || cols <= 0) return true;

    w.writeStartElement(QStringLiteral("w:tbl"));
    w.writeStartElement(QStringLiteral("w:tblPr"));
    w.writeEmptyElement(QStringLiteral("w:tblW"));
    w.writeAttribute(QStringLiteral("w:w"), QStringLiteral("5000"));
    w.writeAttribute(QStringLiteral("w:type"), QStringLiteral("pct"));
    w.writeStartElement(QStringLiteral("w:tblBorders"));
    for (const char *edge : {"top", "left", "bottom", "right", "insideH", "insideV"}) {
        w.writeEmptyElement(QStringLiteral("w:%1").arg(QLatin1String(edge)));
        w.writeAttribute(QStringLiteral("w:val"), QStringLiteral("single"));
        w.writeAttribute(QStringLiteral("w:sz"), QStringLiteral("4"));
        w.writeAttribute(QStringLiteral("w:space"), QStringLiteral("0"));
        w.writeAttribute(QStringLiteral("w:color"), QStringLiteral("auto"));
    }
    w.writeEndElement(); // w:tblBorders
    w.writeEndElement(); // w:tblPr

    w.writeStartElement(QStringLiteral("w:tblGrid"));
    const int colTwips = qMax(720, 9000 / cols);
    for (int c = 0; c < cols; ++c) {
        w.writeEmptyElement(QStringLiteral("w:gridCol"));
        w.writeAttribute(QStringLiteral("w:w"), QString::number(colTwips));
    }
    w.writeEndElement();

    const int headerRows = table->format().headerRowCount();
    for (int r = 0; r < rows; ++r) {
        w.writeStartElement(QStringLiteral("w:tr"));
        if (r < headerRows) {
            w.writeStartElement(QStringLiteral("w:trPr"));
            w.writeEmptyElement(QStringLiteral("w:tblHeader"));
            w.writeEndElement();
        }
        for (int c = 0; c < cols; ++c) {
            const QTextTableCell cell = table->cellAt(r, c);
            if (cell.row() != r || cell.column() != c) continue; // spanned cell
            w.writeStartElement(QStringLiteral("w:tc"));
            if (cell.columnSpan() > 1) {
                w.writeStartElement(QStringLiteral("w:tcPr"));
                w.writeEmptyElement(QStringLiteral("w:gridSpan"));
                w.writeAttribute(QStringLiteral("w:val"), QString::number(cell.columnSpan()));
                w.writeEndElement();
            }
            bool wroteBlock = false;
            for (auto it = cell.begin(); !it.atEnd(); ++it) {
                const QTextBlock b = it.currentBlock();
                if (b.isValid()) {
                    if (!writeParagraph(w, ctx, b, error)) return false;
                    wroteBlock = true;
                }
            }
            if (!wroteBlock) {
                w.writeEmptyElement(QStringLiteral("w:p"));
            }
            w.writeEndElement(); // w:tc
        }
        w.writeEndElement(); // w:tr
    }
    w.writeEndElement(); // w:tbl
    return true;
}

QByteArray buildHeaderFooterXml(const QString &text, bool withPageNumber, bool isHeader) {
    QByteArray out;
    QXmlStreamWriter w(&out);
    w.setAutoFormatting(false);
    w.writeStartDocument();
    w.writeStartElement(isHeader ? QStringLiteral("w:hdr") : QStringLiteral("w:ftr"));
    w.writeAttribute(QStringLiteral("xmlns:w"), kNsW);
    w.writeStartElement(QStringLiteral("w:p"));
    if (!isHeader) {
        w.writeStartElement(QStringLiteral("w:pPr"));
        w.writeEmptyElement(QStringLiteral("w:jc"));
        w.writeAttribute(QStringLiteral("w:val"), text.isEmpty() ? QStringLiteral("right") : QStringLiteral("left"));
        w.writeEndElement();
    }
    if (!text.isEmpty()) {
        w.writeStartElement(QStringLiteral("w:r"));
        w.writeStartElement(QStringLiteral("w:t"));
        w.writeAttribute(QStringLiteral("xml:space"), QStringLiteral("preserve"));
        w.writeCharacters(text);
        w.writeEndElement();
        w.writeEndElement();
    }
    if (withPageNumber) {
        if (!text.isEmpty()) {
            w.writeStartElement(QStringLiteral("w:r"));
            w.writeStartElement(QStringLiteral("w:t"));
            w.writeAttribute(QStringLiteral("xml:space"), QStringLiteral("preserve"));
            w.writeCharacters(QStringLiteral("  |  "));
            w.writeEndElement();
            w.writeEndElement();
        }
        w.writeStartElement(QStringLiteral("w:r"));
        w.writeEmptyElement(QStringLiteral("w:fldChar"));
        w.writeAttribute(QStringLiteral("w:fldCharType"), QStringLiteral("begin"));
        w.writeEndElement();
        w.writeStartElement(QStringLiteral("w:r"));
        w.writeStartElement(QStringLiteral("w:instrText"));
        w.writeAttribute(QStringLiteral("xml:space"), QStringLiteral("preserve"));
        w.writeCharacters(QStringLiteral(" PAGE "));
        w.writeEndElement();
        w.writeEndElement();
        w.writeStartElement(QStringLiteral("w:r"));
        w.writeEmptyElement(QStringLiteral("w:fldChar"));
        w.writeAttribute(QStringLiteral("w:fldCharType"), QStringLiteral("end"));
        w.writeEndElement();
    }
    w.writeEndElement(); // w:p
    w.writeEndElement(); // w:hdr/ftr
    w.writeEndDocument();
    return out;
}

QByteArray buildStylesXml() {
    QByteArray out;
    QXmlStreamWriter w(&out);
    w.writeStartDocument();
    w.writeStartElement(QStringLiteral("w:styles"));
    w.writeAttribute(QStringLiteral("xmlns:w"), kNsW);

    const auto writeStyle = [&](const QString &id, const QString &name, int halfPt, bool bold, int outline) {
        w.writeStartElement(QStringLiteral("w:style"));
        w.writeAttribute(QStringLiteral("w:type"), QStringLiteral("paragraph"));
        w.writeAttribute(QStringLiteral("w:styleId"), id);
        if (id == QStringLiteral("Normal")) w.writeAttribute(QStringLiteral("w:default"), QStringLiteral("1"));
        w.writeEmptyElement(QStringLiteral("w:name"));
        w.writeAttribute(QStringLiteral("w:val"), name);
        if (outline >= 0) {
            w.writeStartElement(QStringLiteral("w:pPr"));
            w.writeEmptyElement(QStringLiteral("w:outlineLvl"));
            w.writeAttribute(QStringLiteral("w:val"), QString::number(outline));
            w.writeEndElement();
        }
        w.writeStartElement(QStringLiteral("w:rPr"));
        if (bold) w.writeEmptyElement(QStringLiteral("w:b"));
        w.writeEmptyElement(QStringLiteral("w:sz"));
        w.writeAttribute(QStringLiteral("w:val"), QString::number(halfPt));
        w.writeEndElement();
        w.writeEndElement();
    };
    writeStyle(QStringLiteral("Normal"), QStringLiteral("Normal"), 24, false, -1);
    writeStyle(QStringLiteral("Heading1"), QStringLiteral("heading 1"), 44, true, 0);
    writeStyle(QStringLiteral("Heading2"), QStringLiteral("heading 2"), 36, true, 1);
    writeStyle(QStringLiteral("Heading3"), QStringLiteral("heading 3"), 30, true, 2);

    w.writeEndElement();
    w.writeEndDocument();
    return out;
}

QByteArray buildNumberingXml() {
    QByteArray out;
    QXmlStreamWriter w(&out);
    w.writeStartDocument();
    w.writeStartElement(QStringLiteral("w:numbering"));
    w.writeAttribute(QStringLiteral("xmlns:w"), kNsW);

    const auto writeAbstract = [&](int id, const QString &fmt, const QString &lvlText) {
        w.writeStartElement(QStringLiteral("w:abstractNum"));
        w.writeAttribute(QStringLiteral("w:abstractNumId"), QString::number(id));
        w.writeStartElement(QStringLiteral("w:lvl"));
        w.writeAttribute(QStringLiteral("w:ilvl"), QStringLiteral("0"));
        w.writeEmptyElement(QStringLiteral("w:start"));
        w.writeAttribute(QStringLiteral("w:val"), QStringLiteral("1"));
        w.writeEmptyElement(QStringLiteral("w:numFmt"));
        w.writeAttribute(QStringLiteral("w:val"), fmt);
        w.writeEmptyElement(QStringLiteral("w:lvlText"));
        w.writeAttribute(QStringLiteral("w:val"), lvlText);
        w.writeEmptyElement(QStringLiteral("w:lvlJc"));
        w.writeAttribute(QStringLiteral("w:val"), QStringLiteral("left"));
        w.writeEndElement();
        w.writeEndElement();
    };
    writeAbstract(1, QStringLiteral("decimal"), QStringLiteral("%1."));
    writeAbstract(2, QStringLiteral("bullet"), QStringLiteral("•"));

    for (int id : {1, 2}) {
        w.writeStartElement(QStringLiteral("w:num"));
        w.writeAttribute(QStringLiteral("w:numId"), QString::number(id));
        w.writeEmptyElement(QStringLiteral("w:abstractNumId"));
        w.writeAttribute(QStringLiteral("w:val"), QString::number(id));
        w.writeEndElement();
    }
    w.writeEndElement();
    w.writeEndDocument();
    return out;
}

} // namespace

bool exportDocx(const QTextDocument &document, const DocumentSettings &settings, QByteArray &out, QString &error) {
    error.clear();
    ExportContext ctx{document};

    QString headerRel, footerRel;
    const bool hasHeader = !settings.header.trimmed().isEmpty();
    const bool hasFooter = !settings.footer.trimmed().isEmpty() || settings.pageNumbers;
    if (hasHeader) {
        headerRel = ctx.allocRel(
            QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/header"),
            QStringLiteral("header1.xml"));
    }
    if (hasFooter) {
        footerRel = ctx.allocRel(
            QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/footer"),
            QStringLiteral("footer1.xml"));
    }
    ctx.allocRel(QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles"),
                 QStringLiteral("styles.xml"));
    ctx.allocRel(QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/numbering"),
                 QStringLiteral("numbering.xml"));

    QByteArray docXml;
    {
        QXmlStreamWriter w(&docXml);
        w.writeStartDocument();
        w.writeStartElement(QStringLiteral("w:document"));
        w.writeAttribute(QStringLiteral("xmlns:w"), kNsW);
        w.writeAttribute(QStringLiteral("xmlns:r"), kNsR);
        w.writeAttribute(QStringLiteral("xmlns:wp"), kNsWp);
        w.writeStartElement(QStringLiteral("w:body"));

        QTextFrame *root = document.rootFrame();
        for (auto it = root->begin(); !it.atEnd(); ++it) {
            if (QTextFrame *frame = it.currentFrame()) {
                if (auto *table = qobject_cast<QTextTable *>(frame)) {
                    if (!writeTable(w, ctx, table, error)) return false;
                }
            } else {
                const QTextBlock block = it.currentBlock();
                if (block.isValid()) {
                    if (!writeParagraph(w, ctx, block, error)) return false;
                }
            }
        }

        // Page setup (sectPr)
        const QPageLayout layout = settings.pageLayout();
        const QSizeF mmSize = layout.pageSize().size(QPageSize::Millimeter);
        const int widthTwips = mmToTwips(settings.landscape ? mmSize.height() : mmSize.width());
        const int heightTwips = mmToTwips(settings.landscape ? mmSize.width() : mmSize.height());

        w.writeStartElement(QStringLiteral("w:sectPr"));
        if (!headerRel.isEmpty()) {
            w.writeEmptyElement(QStringLiteral("w:headerReference"));
            w.writeAttribute(QStringLiteral("w:type"), QStringLiteral("default"));
            w.writeAttribute(QStringLiteral("r:id"), headerRel);
        }
        if (!footerRel.isEmpty()) {
            w.writeEmptyElement(QStringLiteral("w:footerReference"));
            w.writeAttribute(QStringLiteral("w:type"), QStringLiteral("default"));
            w.writeAttribute(QStringLiteral("r:id"), footerRel);
        }
        w.writeEmptyElement(QStringLiteral("w:pgSz"));
        w.writeAttribute(QStringLiteral("w:w"), QString::number(widthTwips));
        w.writeAttribute(QStringLiteral("w:h"), QString::number(heightTwips));
        if (settings.landscape) w.writeAttribute(QStringLiteral("w:orient"), QStringLiteral("landscape"));

        w.writeEmptyElement(QStringLiteral("w:pgMar"));
        w.writeAttribute(QStringLiteral("w:top"), QString::number(mmToTwips(settings.marginTop)));
        w.writeAttribute(QStringLiteral("w:right"), QString::number(mmToTwips(settings.marginRight)));
        w.writeAttribute(QStringLiteral("w:bottom"), QString::number(mmToTwips(settings.marginBottom)));
        w.writeAttribute(QStringLiteral("w:left"), QString::number(mmToTwips(settings.marginLeft)));
        w.writeAttribute(QStringLiteral("w:header"), QStringLiteral("720"));
        w.writeAttribute(QStringLiteral("w:footer"), QStringLiteral("720"));
        w.writeEndElement(); // w:sectPr

        w.writeEndElement(); // w:body
        w.writeEndElement(); // w:document
        w.writeEndDocument();
    }

    QByteArray contentTypesXml;
    {
        QXmlStreamWriter w(&contentTypesXml);
        w.writeStartDocument();
        w.writeStartElement(QStringLiteral("Types"));
        w.writeAttribute(QStringLiteral("xmlns"), QStringLiteral("http://schemas.openxmlformats.org/package/2006/content-types"));
        w.writeEmptyElement(QStringLiteral("Default"));
        w.writeAttribute(QStringLiteral("Extension"), QStringLiteral("rels"));
        w.writeAttribute(QStringLiteral("ContentType"), QStringLiteral("application/vnd.openxmlformats-package.relationships+xml"));
        w.writeEmptyElement(QStringLiteral("Default"));
        w.writeAttribute(QStringLiteral("Extension"), QStringLiteral("xml"));
        w.writeAttribute(QStringLiteral("ContentType"), QStringLiteral("application/xml"));
        w.writeEmptyElement(QStringLiteral("Default"));
        w.writeAttribute(QStringLiteral("Extension"), QStringLiteral("png"));
        w.writeAttribute(QStringLiteral("ContentType"), QStringLiteral("image/png"));

        const auto addOverride = [&](const QString &part, const QString &ct) {
            w.writeEmptyElement(QStringLiteral("Override"));
            w.writeAttribute(QStringLiteral("PartName"), part);
            w.writeAttribute(QStringLiteral("ContentType"), ct);
        };
        addOverride(QStringLiteral("/word/document.xml"),
                    QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
        addOverride(QStringLiteral("/word/styles.xml"),
                    QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"));
        addOverride(QStringLiteral("/word/numbering.xml"),
                    QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml"));
        if (hasHeader) {
            addOverride(QStringLiteral("/word/header1.xml"),
                        QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"));
        }
        if (hasFooter) {
            addOverride(QStringLiteral("/word/footer1.xml"),
                        QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.footer+xml"));
        }
        w.writeEndElement();
        w.writeEndDocument();
    }

    QByteArray rootRelsXml;
    {
        QXmlStreamWriter w(&rootRelsXml);
        w.writeStartDocument();
        w.writeStartElement(QStringLiteral("Relationships"));
        w.writeAttribute(QStringLiteral("xmlns"), QStringLiteral("http://schemas.openxmlformats.org/package/2006/relationships"));
        w.writeEmptyElement(QStringLiteral("Relationship"));
        w.writeAttribute(QStringLiteral("Id"), QStringLiteral("rId1"));
        w.writeAttribute(QStringLiteral("Type"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"));
        w.writeAttribute(QStringLiteral("Target"), QStringLiteral("word/document.xml"));
        w.writeEndElement();
        w.writeEndDocument();
    }

    QByteArray docRelsXml;
    {
        QXmlStreamWriter w(&docRelsXml);
        w.writeStartDocument();
        w.writeStartElement(QStringLiteral("Relationships"));
        w.writeAttribute(QStringLiteral("xmlns"), QStringLiteral("http://schemas.openxmlformats.org/package/2006/relationships"));
        for (const auto &rel : ctx.rels) {
            w.writeEmptyElement(QStringLiteral("Relationship"));
            w.writeAttribute(QStringLiteral("Id"), rel.id);
            w.writeAttribute(QStringLiteral("Type"), rel.type);
            w.writeAttribute(QStringLiteral("Target"), rel.target);
            if (rel.external) w.writeAttribute(QStringLiteral("TargetMode"), QStringLiteral("External"));
        }
        w.writeEndElement();
        w.writeEndDocument();
    }

    QList<ZipEntry> entries{
        {QStringLiteral("[Content_Types].xml"), contentTypesXml},
        {QStringLiteral("_rels/.rels"), rootRelsXml},
        {QStringLiteral("word/_rels/document.xml.rels"), docRelsXml},
        {QStringLiteral("word/document.xml"), docXml},
        {QStringLiteral("word/styles.xml"), buildStylesXml()},
        {QStringLiteral("word/numbering.xml"), buildNumberingXml()},
    };
    if (hasHeader) entries.append({QStringLiteral("word/header1.xml"), buildHeaderFooterXml(settings.header, false, true)});
    if (hasFooter) entries.append({QStringLiteral("word/footer1.xml"), buildHeaderFooterXml(settings.footer, settings.pageNumbers, false)});
    entries.append(ctx.mediaEntries);

    return ZipArchive::write(entries, out, error);
}

namespace {

struct ImportedRel {
    QString type;
    QString target;
    bool external = false;
};

QHash<QString, ImportedRel> parseRels(const QByteArray &xml) {
    QHash<QString, ImportedRel> map;
    if (xml.isEmpty()) return map;
    QXmlStreamReader r(xml);
    while (!r.atEnd()) {
        if (r.readNext() == QXmlStreamReader::StartElement && r.name() == QStringLiteral("Relationship")) {
            const auto attrs = r.attributes();
            const QString id = attrs.value(QStringLiteral("Id")).toString();
            const QString type = attrs.value(QStringLiteral("Type")).toString();
            const QString target = attrs.value(QStringLiteral("Target")).toString();
            const bool external = attrs.value(QStringLiteral("TargetMode")).toString().compare(QStringLiteral("External"), Qt::CaseInsensitive) == 0;
            if (!id.isEmpty()) map.insert(id, {type, target, external});
        }
    }
    return map;
}

QString wAttr(const QXmlStreamAttributes &attrs, QLatin1StringView name) {
    QString v = attrs.value(kNsW, name).toString();
    if (v.isEmpty()) v = attrs.value(name).toString();
    return v;
}

QHash<QString, int> parseStyleHeadings(const QByteArray &xml) {
    QHash<QString, int> headings;
    if (xml.isEmpty()) return headings;
    QXmlStreamReader r(xml);
    QString currentId;
    while (!r.atEnd()) {
        const auto token = r.readNext();
        if (token == QXmlStreamReader::StartElement) {
            if (r.name() == QStringLiteral("style")) {
                currentId = wAttr(r.attributes(), QLatin1StringView("styleId"));
            } else if (r.name() == QStringLiteral("outlineLvl") && !currentId.isEmpty()) {
                bool ok = false;
                const int lvl = wAttr(r.attributes(), QLatin1StringView("val")).toInt(&ok);
                if (ok && lvl >= 0 && lvl <= 5) headings.insert(currentId, lvl + 1);
            } else if (r.name() == QStringLiteral("name") && !currentId.isEmpty()) {
                const QString val = wAttr(r.attributes(), QLatin1StringView("val")).toLower();
                if (val.startsWith(QStringLiteral("heading "))) {
                    bool ok = false;
                    const int lvl = val.mid(8).trimmed().toInt(&ok);
                    if (ok && lvl >= 1 && lvl <= 6 && !headings.contains(currentId)) headings.insert(currentId, lvl);
                }
            }
        } else if (token == QXmlStreamReader::EndElement && r.name() == QStringLiteral("style")) {
            currentId.clear();
        }
    }
    return headings;
}

QHash<QString, QTextListFormat::Style> parseNumbering(const QByteArray &xml) {
    QHash<QString, QTextListFormat::Style> numStyles;
    if (xml.isEmpty()) return numStyles;
    QHash<QString, QTextListFormat::Style> abstractStyles;
    QXmlStreamReader r(xml);
    QString curAbstract;
    QString curNum;
    while (!r.atEnd()) {
        const auto token = r.readNext();
        if (token == QXmlStreamReader::StartElement) {
            if (r.name() == QStringLiteral("abstractNum")) {
                curAbstract = wAttr(r.attributes(), QLatin1StringView("abstractNumId"));
            } else if (r.name() == QStringLiteral("numFmt") && !curAbstract.isEmpty() && !abstractStyles.contains(curAbstract)) {
                const QString fmt = wAttr(r.attributes(), QLatin1StringView("val"));
                abstractStyles.insert(curAbstract, fmt == QStringLiteral("bullet") ? QTextListFormat::ListDisc
                                                                                  : QTextListFormat::ListDecimal);
            } else if (r.name() == QStringLiteral("num")) {
                curNum = wAttr(r.attributes(), QLatin1StringView("numId"));
            } else if (r.name() == QStringLiteral("abstractNumId") && !curNum.isEmpty()) {
                const QString absId = wAttr(r.attributes(), QLatin1StringView("val"));
                numStyles.insert(curNum, abstractStyles.value(absId, QTextListFormat::ListDisc));
            }
        } else if (token == QXmlStreamReader::EndElement) {
            if (r.name() == QStringLiteral("abstractNum")) curAbstract.clear();
            else if (r.name() == QStringLiteral("num")) curNum.clear();
        }
    }
    return numStyles;
}

QString extractHeaderFooterText(const QByteArray &xml) {
    if (xml.isEmpty()) return {};
    QXmlStreamReader r(xml);
    QString text;
    while (!r.atEnd()) {
        if (r.readNext() == QXmlStreamReader::StartElement && r.name() == QStringLiteral("t")) {
            text += r.readElementText();
        }
    }
    const int sep = text.indexOf(QStringLiteral("  |  "));
    if (sep >= 0) text = text.left(sep);
    return text.trimmed();
}

QColor parseDocxColor(const QString &hex) {
    if (hex.isEmpty() || hex.compare(QStringLiteral("auto"), Qt::CaseInsensitive) == 0) return {};
    QColor c(QStringLiteral("#") + hex);
    return c.isValid() ? c : QColor();
}

QString matchPageSizeName(int wTwips, int hTwips, bool &landscape) {
    const int minT = qMin(wTwips, hTwips);
    const int maxT = qMax(wTwips, hTwips);
    landscape = wTwips > hTwips;
    const double minMm = twipsToMm(minT);
    const double maxMm = twipsToMm(maxT);
    struct Candidate { const char *name; double w, h; };
    constexpr Candidate cands[] = {
        {"A3", 297.0, 420.0},
        {"A4", 210.0, 297.0},
        {"A5", 148.0, 210.0},
        {"Letter", 215.9, 279.4},
        {"Legal", 215.9, 355.6},
    };
    QString best = QStringLiteral("A4");
    double bestDiff = 1e9;
    for (const auto &c : cands) {
        const double diff = std::abs(minMm - c.w) + std::abs(maxMm - c.h);
        if (diff < bestDiff) {
            bestDiff = diff;
            best = QString::fromLatin1(c.name);
        }
    }
    return best;
}

struct DocxParser {
    const QHash<QString, QByteArray> &zip;
    const QHash<QString, ImportedRel> &rels;
    const QHash<QString, int> &styleHeadings;
    const QHash<QString, QTextListFormat::Style> &numStyles;
    QTextDocument &doc;
    DocumentSettings &settings;
    QHash<QString, QTextList *> activeLists;
    bool firstBlock = true;

    void skipElement(QXmlStreamReader &r) {
        int depth = 1;
        while (depth > 0 && !r.atEnd()) {
            const auto t = r.readNext();
            if (t == QXmlStreamReader::StartElement) ++depth;
            else if (t == QXmlStreamReader::EndElement) --depth;
        }
    }

    QTextCharFormat parseRPr(QXmlStreamReader &r) {
        QTextCharFormat cf;
        while (!r.atEnd()) {
            const auto t = r.readNext();
            if (t == QXmlStreamReader::EndElement && r.name() == QStringLiteral("rPr")) break;
            if (t != QXmlStreamReader::StartElement) continue;
            const auto n = r.name();
            const auto attrs = r.attributes();
            if (n == QStringLiteral("rFonts")) {
                QString fam = wAttr(attrs, QLatin1StringView("ascii"));
                if (fam.isEmpty()) fam = wAttr(attrs, QLatin1StringView("hAnsi"));
                if (!fam.isEmpty()) cf.setFontFamilies({fam});
            } else if (n == QStringLiteral("b")) {
                const QString v = wAttr(attrs, QLatin1StringView("val"));
                cf.setFontWeight((v == QStringLiteral("0") || v == QStringLiteral("false")) ? QFont::Normal : QFont::Bold);
            } else if (n == QStringLiteral("i")) {
                const QString v = wAttr(attrs, QLatin1StringView("val"));
                cf.setFontItalic(v != QStringLiteral("0") && v != QStringLiteral("false"));
            } else if (n == QStringLiteral("strike")) {
                const QString v = wAttr(attrs, QLatin1StringView("val"));
                cf.setFontStrikeOut(v != QStringLiteral("0") && v != QStringLiteral("false"));
            } else if (n == QStringLiteral("u")) {
                const QString v = wAttr(attrs, QLatin1StringView("val"));
                cf.setFontUnderline(!v.isEmpty() && v != QStringLiteral("none"));
            } else if (n == QStringLiteral("sz")) {
                bool ok = false;
                const int halfPt = wAttr(attrs, QLatin1StringView("val")).toInt(&ok);
                if (ok && halfPt > 0) cf.setFontPointSize(halfPt / 2.0);
            } else if (n == QStringLiteral("color")) {
                const QColor c = parseDocxColor(wAttr(attrs, QLatin1StringView("val")));
                if (c.isValid()) cf.setForeground(c);
            } else if (n == QStringLiteral("shd")) {
                const QColor c = parseDocxColor(wAttr(attrs, QLatin1StringView("fill")));
                if (c.isValid()) cf.setBackground(c);
            } else if (n == QStringLiteral("highlight")) {
                const QString val = wAttr(attrs, QLatin1StringView("val"));
                if (val != QStringLiteral("none")) {
                    QColor c(val);
                    if (!c.isValid()) c = QColor(QStringLiteral("#fff176"));
                    cf.setBackground(c);
                }
            } else if (n == QStringLiteral("vertAlign")) {
                const QString val = wAttr(attrs, QLatin1StringView("val"));
                if (val == QStringLiteral("superscript")) cf.setVerticalAlignment(QTextCharFormat::AlignSuperScript);
                else if (val == QStringLiteral("subscript")) cf.setVerticalAlignment(QTextCharFormat::AlignSubScript);
            }
        }
        return cf;
    }

    void parseDrawing(QXmlStreamReader &r, QTextCursor &cursor) {
        QString relId;
        qint64 cx = 0, cy = 0;
        while (!r.atEnd()) {
            const auto t = r.readNext();
            if (t == QXmlStreamReader::EndElement && r.name() == QStringLiteral("drawing")) break;
            if (t != QXmlStreamReader::StartElement) continue;
            if (r.name() == QStringLiteral("extent") && cx == 0) {
                cx = r.attributes().value(QStringLiteral("cx")).toLongLong();
                cy = r.attributes().value(QStringLiteral("cy")).toLongLong();
            } else if (r.name() == QStringLiteral("blip")) {
                relId = r.attributes().value(kNsR, QStringLiteral("embed")).toString();
                if (relId.isEmpty()) relId = r.attributes().value(QStringLiteral("r:embed")).toString();
            }
        }
        if (relId.isEmpty() || !rels.contains(relId)) return;
        QString target = rels.value(relId).target;
        if (!target.startsWith(QStringLiteral("word/"))) target = QStringLiteral("word/") + target;
        if (!zip.contains(target)) return;
        QImage img;
        if (!img.loadFromData(zip.value(target)) || img.isNull()) return;
        if (qint64(img.width()) * img.height() > 40000000) return;
        const QString resName = QStringLiteral("simhi-image:/%1.png").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
        doc.addResource(QTextDocument::ImageResource, QUrl(resName), img);
        QTextImageFormat fmt;
        fmt.setName(resName);
        double w = cx > 0 ? double(cx) / kPxToEmu : img.width();
        double h = cy > 0 ? double(cy) / kPxToEmu : img.height();
        if (w > 500.0 && w > 0.0) {
            h = h * (500.0 / w);
            w = 500.0;
        }
        fmt.setWidth(qRound(w));
        fmt.setHeight(qRound(h));
        cursor.insertImage(fmt);
    }

    void parseRun(QXmlStreamReader &r, QTextCursor &cursor, const QString &linkHref = {}) {
        QTextCharFormat cf;
        if (!linkHref.isEmpty()) {
            cf.setAnchor(true);
            cf.setAnchorHref(linkHref);
            cf.setForeground(QColor(QStringLiteral("#295fb8")));
            cf.setFontUnderline(true);
        }
        while (!r.atEnd()) {
            const auto t = r.readNext();
            if (t == QXmlStreamReader::EndElement && r.name() == QStringLiteral("r")) break;
            if (t != QXmlStreamReader::StartElement) continue;
            const auto n = r.name();
            if (n == QStringLiteral("rPr")) {
                const QTextCharFormat parsed = parseRPr(r);
                cf.merge(parsed);
            } else if (n == QStringLiteral("t")) {
                cursor.insertText(r.readElementText(), cf);
            } else if (n == QStringLiteral("tab")) {
                cursor.insertText(QStringLiteral("\t"), cf);
            } else if (n == QStringLiteral("br")) {
                const QString brType = r.attributes().value(QStringLiteral("type")).toString();
                if (brType == QStringLiteral("page")) {
                    auto bf = cursor.blockFormat();
                    bf.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysAfter);
                    cursor.setBlockFormat(bf);
                } else {
                    cursor.insertText(QString(QChar(0x2028)), cf);
                }
            } else if (n == QStringLiteral("drawing")) {
                parseDrawing(r, cursor);
            } else {
                skipElement(r);
            }
        }
    }

    void parseParagraph(QXmlStreamReader &r, QTextCursor &cursor, bool allowFirstReuse) {
        if (allowFirstReuse && firstBlock) {
            firstBlock = false;
        } else {
            cursor.insertBlock();
        }
        QTextBlockFormat bf;
        QString numId;
        int ilvl = 0;

        while (!r.atEnd()) {
            const auto t = r.readNext();
            if (t == QXmlStreamReader::EndElement && r.name() == QStringLiteral("p")) break;
            if (t != QXmlStreamReader::StartElement) continue;
            const auto n = r.name();
            if (n == QStringLiteral("pPr")) {
                while (!r.atEnd()) {
                    const auto pt = r.readNext();
                    if (pt == QXmlStreamReader::EndElement && r.name() == QStringLiteral("pPr")) break;
                    if (pt != QXmlStreamReader::StartElement) continue;
                    const auto pn = r.name();
                    const auto attrs = r.attributes();
                    if (pn == QStringLiteral("pStyle")) {
                        const QString sid = wAttr(attrs, QLatin1StringView("val"));
                        int lvl = styleHeadings.value(sid, 0);
                        if (lvl == 0 && sid.startsWith(QStringLiteral("Heading"), Qt::CaseInsensitive)) {
                            bool ok = false;
                            const int nLvl = sid.mid(7).toInt(&ok);
                            if (ok && nLvl >= 1 && nLvl <= 6) lvl = nLvl;
                        }
                        if (lvl > 0) bf.setHeadingLevel(lvl);
                    } else if (pn == QStringLiteral("jc")) {
                        const QString jc = wAttr(attrs, QLatin1StringView("val"));
                        if (jc == QStringLiteral("center")) bf.setAlignment(Qt::AlignHCenter);
                        else if (jc == QStringLiteral("right")) bf.setAlignment(Qt::AlignRight);
                        else if (jc == QStringLiteral("both") || jc == QStringLiteral("distribute")) bf.setAlignment(Qt::AlignJustify);
                        else bf.setAlignment(Qt::AlignLeft);
                    } else if (pn == QStringLiteral("spacing")) {
                        bool ok = false;
                        const int before = wAttr(attrs, QLatin1StringView("before")).toInt(&ok);
                        if (ok && before >= 0) bf.setTopMargin(before / kPtToTwips);
                        const int after = wAttr(attrs, QLatin1StringView("after")).toInt(&ok);
                        if (ok && after >= 0) bf.setBottomMargin(after / kPtToTwips);
                        const int line = wAttr(attrs, QLatin1StringView("line")).toInt(&ok);
                        if (ok && line > 0 && wAttr(attrs, QLatin1StringView("lineRule")) != QStringLiteral("exact")) {
                            bf.setLineHeight(line / 2.4, QTextBlockFormat::ProportionalHeight);
                        }
                    } else if (pn == QStringLiteral("ind")) {
                        bool ok = false;
                        const int left = wAttr(attrs, QLatin1StringView("left")).toInt(&ok);
                        if (ok && left > 0) bf.setIndent(qBound(0, left / 720, 8));
                    } else if (pn == QStringLiteral("pageBreakBefore")) {
                        bf.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore);
                    } else if (pn == QStringLiteral("numPr")) {
                        while (!r.atEnd()) {
                            const auto nt = r.readNext();
                            if (nt == QXmlStreamReader::EndElement && r.name() == QStringLiteral("numPr")) break;
                            if (nt != QXmlStreamReader::StartElement) continue;
                            if (r.name() == QStringLiteral("numId")) numId = wAttr(r.attributes(), QLatin1StringView("val"));
                            else if (r.name() == QStringLiteral("ilvl")) ilvl = wAttr(r.attributes(), QLatin1StringView("val")).toInt();
                        }
                    }
                }
                cursor.setBlockFormat(bf);
                if (!numId.isEmpty() && numId != QStringLiteral("0")) {
                    const QString key = numId + QLatin1Char(':') + QString::number(ilvl);
                    if (QTextList *existing = activeLists.value(key)) {
                        existing->add(cursor.block());
                    } else {
                        QTextListFormat lf;
                        lf.setStyle(numStyles.value(numId, QTextListFormat::ListDisc));
                        lf.setIndent(ilvl + 1);
                        activeLists.insert(key, cursor.createList(lf));
                    }
                }
            } else if (n == QStringLiteral("r")) {
                parseRun(r, cursor);
            } else if (n == QStringLiteral("hyperlink")) {
                QString rid = r.attributes().value(kNsR, QStringLiteral("id")).toString();
                if (rid.isEmpty()) rid = r.attributes().value(QStringLiteral("r:id")).toString();
                const QString href = rels.contains(rid) ? rels.value(rid).target : QString();
                while (!r.atEnd()) {
                    const auto ht = r.readNext();
                    if (ht == QXmlStreamReader::EndElement && r.name() == QStringLiteral("hyperlink")) break;
                    if (ht == QXmlStreamReader::StartElement && r.name() == QStringLiteral("r")) {
                        parseRun(r, cursor, href);
                    }
                }
            } else {
                skipElement(r);
            }
        }
    }

    void parseTable(QXmlStreamReader &r, QTextCursor &cursor) {
        struct CellData {
            int colSpan = 1;
            QList<QString> paragraphs; // simple fallback; we actually build cells directly
        };
        Q_UNUSED(CellData{});
        // Collect rows and columns first, then insert QTextTable and populate
        struct RawCell {
            int colSpan = 1;
            QByteArray xmlPlaceholder; // not used
            QList<QPair<QTextBlockFormat, QList<QPair<QString, QTextCharFormat>>>> blocks;
        };
        // Simpler: create QTextTable after counting max columns, or parse into a small structure
        struct RowInfo { QList<int> spans; int totalCols = 0; };
        Q_UNUSED(RowInfo{});

        // Streamed approach: parse table XML fragment into a mini QTextDocument per cell?
        // Even cleaner: capture raw cells as QList<QList<int>>? Let's parse rows directly into a temporary QList of cells where each cell has a list of runs/paras.
        struct RunItem { QString text; QTextCharFormat fmt; };
        struct ParaItem { QTextBlockFormat fmt; QList<RunItem> runs; };
        struct CellItem { int colSpan = 1; QList<ParaItem> paras; };
        QList<QList<CellItem>> grid;
        int headerRows = 0;

        while (!r.atEnd()) {
            const auto t = r.readNext();
            if (t == QXmlStreamReader::EndElement && r.name() == QStringLiteral("tbl")) break;
            if (t != QXmlStreamReader::StartElement) continue;
            if (r.name() == QStringLiteral("tr")) {
                QList<CellItem> row;
                bool isHeader = false;
                while (!r.atEnd()) {
                    const auto rt = r.readNext();
                    if (rt == QXmlStreamReader::EndElement && r.name() == QStringLiteral("tr")) break;
                    if (rt != QXmlStreamReader::StartElement) continue;
                    if (r.name() == QStringLiteral("tblHeader")) {
                        isHeader = true;
                    } else if (r.name() == QStringLiteral("tc")) {
                        CellItem cell;
                        while (!r.atEnd()) {
                            const auto ct = r.readNext();
                            if (ct == QXmlStreamReader::EndElement && r.name() == QStringLiteral("tc")) break;
                            if (ct != QXmlStreamReader::StartElement) continue;
                            if (r.name() == QStringLiteral("gridSpan")) {
                                cell.colSpan = qMax(1, r.attributes().value(QStringLiteral("val")).toInt());
                            } else if (r.name() == QStringLiteral("p")) {
                                ParaItem p;
                                while (!r.atEnd()) {
                                    const auto pt = r.readNext();
                                    if (pt == QXmlStreamReader::EndElement && r.name() == QStringLiteral("p")) break;
                                    if (pt != QXmlStreamReader::StartElement) continue;
                                    if (r.name() == QStringLiteral("jc")) {
                                        const QString jc = r.attributes().value(QStringLiteral("val")).toString();
                                        if (jc == QStringLiteral("center")) p.fmt.setAlignment(Qt::AlignHCenter);
                                        else if (jc == QStringLiteral("right")) p.fmt.setAlignment(Qt::AlignRight);
                                        else if (jc == QStringLiteral("both")) p.fmt.setAlignment(Qt::AlignJustify);
                                    } else if (r.name() == QStringLiteral("r")) {
                                        QTextCharFormat cf;
                                        QString runText;
                                        while (!r.atEnd()) {
                                            const auto rrt = r.readNext();
                                            if (rrt == QXmlStreamReader::EndElement && r.name() == QStringLiteral("r")) break;
                                            if (rrt != QXmlStreamReader::StartElement) continue;
                                            if (r.name() == QStringLiteral("rPr")) cf = parseRPr(r);
                                            else if (r.name() == QStringLiteral("t")) runText += r.readElementText();
                                            else if (r.name() == QStringLiteral("tab")) runText += QLatin1Char('\t');
                                        }
                                        if (!runText.isEmpty()) p.runs.append({runText, cf});
                                    }
                                }
                                cell.paras.append(p);
                            }
                        }
                        row.append(cell);
                    }
                }
                if (isHeader && headerRows == grid.size()) ++headerRows;
                if (!row.isEmpty()) grid.append(row);
            } else {
                skipElement(r);
            }
        }

        if (grid.isEmpty()) return;
        int maxCols = 0;
        for (const auto &row : grid) {
            int cols = 0;
            for (const auto &c : row) cols += c.colSpan;
            maxCols = qMax(maxCols, cols);
        }
        if (maxCols <= 0) return;

        QTextTableFormat tf;
        tf.setBorder(1);
        tf.setCellPadding(5);
        tf.setCellSpacing(0);
        tf.setHeaderRowCount(headerRows);
        QTextTable *table = cursor.insertTable(grid.size(), maxCols, tf);
        firstBlock = false;

        for (int rowIdx = 0; rowIdx < grid.size(); ++rowIdx) {
            int colIdx = 0;
            for (const auto &cell : grid[rowIdx]) {
                if (colIdx >= maxCols) break;
                if (cell.colSpan > 1 && colIdx + cell.colSpan <= maxCols) {
                    table->mergeCells(rowIdx, colIdx, 1, cell.colSpan);
                }
                QTextCursor cc = table->cellAt(rowIdx, colIdx).firstCursorPosition();
                for (int pi = 0; pi < cell.paras.size(); ++pi) {
                    if (pi > 0) cc.insertBlock();
                    cc.setBlockFormat(cell.paras[pi].fmt);
                    for (const auto &run : cell.paras[pi].runs) {
                        cc.insertText(run.text, run.fmt);
                    }
                }
                colIdx += cell.colSpan;
            }
        }
        cursor.movePosition(QTextCursor::End);
    }

    void parseSectPr(QXmlStreamReader &r) {
        while (!r.atEnd()) {
            const auto t = r.readNext();
            if (t == QXmlStreamReader::EndElement && r.name() == QStringLiteral("sectPr")) break;
            if (t != QXmlStreamReader::StartElement) continue;
            const auto attrs = r.attributes();
            if (r.name() == QStringLiteral("pgSz")) {
                const int w = wAttr(attrs, QLatin1StringView("w")).toInt();
                const int h = wAttr(attrs, QLatin1StringView("h")).toInt();
                if (w > 0 && h > 0) {
                    bool landscape = false;
                    settings.pageSize = matchPageSizeName(w, h, landscape);
                    settings.landscape = landscape;
                }
                if (wAttr(attrs, QLatin1StringView("orient")) == QStringLiteral("landscape")) {
                    settings.landscape = true;
                }
            } else if (r.name() == QStringLiteral("pgMar")) {
                const auto readMargin = [&](QLatin1StringView attr, double fallback) {
                    bool ok = false;
                    const int v = wAttr(attrs, attr).toInt(&ok);
                    return ok ? qBound(0.0, twipsToMm(v), 50.0) : fallback;
                };
                settings.marginTop = readMargin(QLatin1StringView("top"), settings.marginTop);
                settings.marginRight = readMargin(QLatin1StringView("right"), settings.marginRight);
                settings.marginBottom = readMargin(QLatin1StringView("bottom"), settings.marginBottom);
                settings.marginLeft = readMargin(QLatin1StringView("left"), settings.marginLeft);
            } else if (r.name() == QStringLiteral("headerReference")) {
                const QString rid = attrs.value(kNsR, QStringLiteral("id")).toString();
                if (rels.contains(rid)) {
                    QString target = rels.value(rid).target;
                    if (!target.startsWith(QStringLiteral("word/"))) target = QStringLiteral("word/") + target;
                    settings.header = extractHeaderFooterText(zip.value(target));
                }
            } else if (r.name() == QStringLiteral("footerReference")) {
                const QString rid = attrs.value(kNsR, QStringLiteral("id")).toString();
                if (rels.contains(rid)) {
                    QString target = rels.value(rid).target;
                    if (!target.startsWith(QStringLiteral("word/"))) target = QStringLiteral("word/") + target;
                    settings.footer = extractHeaderFooterText(zip.value(target));
                }
            }
        }
    }

    bool parseDocumentXml(const QByteArray &xml, QString &error) {
        QXmlStreamReader r(xml);
        QTextCursor cursor(&doc);
        bool sawBody = false;
        while (!r.atEnd()) {
            const auto t = r.readNext();
            if (t != QXmlStreamReader::StartElement) continue;
            if (r.name() == QStringLiteral("body")) {
                sawBody = true;
                while (!r.atEnd()) {
                    const auto bt = r.readNext();
                    if (bt == QXmlStreamReader::EndElement && r.name() == QStringLiteral("body")) break;
                    if (bt != QXmlStreamReader::StartElement) continue;
                    if (r.name() == QStringLiteral("p")) {
                        parseParagraph(r, cursor, true);
                    } else if (r.name() == QStringLiteral("tbl")) {
                        parseTable(r, cursor);
                    } else if (r.name() == QStringLiteral("sectPr")) {
                        parseSectPr(r);
                    } else {
                        skipElement(r);
                    }
                }
            }
        }
        if (r.hasError() || !sawBody) {
            error = QStringLiteral("Nội dung XML của tệp DOCX không hợp lệ.");
            return false;
        }
        return true;
    }
};

} // namespace

bool importDocx(const QByteArray &data, QTextDocument &document, DocumentSettings &settings, QString &error) {
    error.clear();
    QHash<QString, QByteArray> zip;
    if (!ZipArchive::read(data, zip, error)) return false;

    if (!zip.contains(QStringLiteral("word/document.xml"))) {
        error = QStringLiteral("Tệp DOCX thiếu word/document.xml.");
        return false;
    }

    const auto rels = parseRels(zip.value(QStringLiteral("word/_rels/document.xml.rels")));
    const auto styleHeadings = parseStyleHeadings(zip.value(QStringLiteral("word/styles.xml")));
    const auto numStyles = parseNumbering(zip.value(QStringLiteral("word/numbering.xml")));

    QTextDocument candidate;
    DocumentSettings candidateSettings;
    DocxParser parser{zip, rels, styleHeadings, numStyles, candidate, candidateSettings};
    if (!parser.parseDocumentXml(zip.value(QStringLiteral("word/document.xml")), error)) return false;

    // Copy parsed document into target document atomically
    document.clear();
    for (const auto &name : imageNames(candidate)) {
        const QImage img = resourceImage(candidate, name);
        if (!img.isNull()) document.addResource(QTextDocument::ImageResource, QUrl(name), img);
    }
    document.setHtml(candidate.toHtml());
    for (const auto &name : imageNames(candidate)) {
        const QImage img = resourceImage(candidate, name);
        if (!img.isNull()) document.addResource(QTextDocument::ImageResource, QUrl(name), img);
    }
    document.markContentsDirty(0, document.characterCount());
    settings = candidateSettings;
    return true;
}

} // namespace Simhi::Word
