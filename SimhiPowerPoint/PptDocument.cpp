#include "SimhiPowerPoint/PptDocument.h"
#include "Core/Zip.h"
#include <QBuffer>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QPen>
#include <QPixmap>
#include <QPolygonF>
#include <algorithm>

namespace Simhi::Ppt {

const QList<SlideTheme> &builtinThemes() {
    static const QList<SlideTheme> themes = {
        {QStringLiteral("office-light"), QStringLiteral("Office Light"), QColor("#ffffff"), QColor("#1f2937"), QColor("#374151"), QColor("#c43e1c")},
        {QStringLiteral("dark-slate"), QStringLiteral("Dark Slate"), QColor("#1e293b"), QColor("#f8fafc"), QColor("#cbd5e1"), QColor("#38bdf8")},
        {QStringLiteral("ocean-blue"), QStringLiteral("Ocean Blue"), QColor("#f0f7ff"), QColor("#1e3a8a"), QColor("#334155"), QColor("#2563eb")},
        {QStringLiteral("forest-green"), QStringLiteral("Forest Green"), QColor("#f2f9f5"), QColor("#14532d"), QColor("#374151"), QColor("#16a34a")},
        {QStringLiteral("sunset-coral"), QStringLiteral("Sunset Coral"), QColor("#fff7f5"), QColor("#7c2d12"), QColor("#44403c"), QColor("#ea580c")},
    };
    return themes;
}

SlideTheme findTheme(const QString &id) {
    for (const auto &t : builtinThemes())
        if (t.id == id) return t;
    return builtinThemes().first();
}

Slide makeSlideWithLayout(SlideLayout layout, const SlideTheme &theme) {
    Slide s;
    s.layout = layout;
    auto addText = [&](const QRectF &r, const QString &text, int size, bool bold, const QColor &col, Qt::Alignment align) {
        SlideElement el;
        el.kind = ElementKind::TextBox;
        el.rect = r;
        el.text = text;
        el.fontSize = size;
        el.bold = bold;
        el.textColor = col;
        el.align = align;
        s.elements.append(el);
    };

    switch (layout) {
    case SlideLayout::TitleSlide:
        addText(QRectF(0.08, 0.24, 0.84, 0.24), QObject::tr("Nhấp để thêm tiêu đề"), 40, true, theme.titleColor, Qt::AlignCenter);
        addText(QRectF(0.16, 0.52, 0.68, 0.16), QObject::tr("Nhấp để thêm phụ đề"), 22, false, theme.bodyColor, Qt::AlignCenter);
        break;
    case SlideLayout::TitleAndContent:
        addText(QRectF(0.06, 0.06, 0.88, 0.14), QObject::tr("Tiêu đề trang chiếu"), 30, true, theme.titleColor, Qt::AlignLeft | Qt::AlignVCenter);
        addText(QRectF(0.06, 0.24, 0.88, 0.66), QObject::tr("• Nhấp để thêm nội dung\n• Ý chính thứ hai\n• Ý chính thứ ba"), 20, false, theme.bodyColor, Qt::AlignLeft | Qt::AlignTop);
        break;
    case SlideLayout::TwoColumn:
        addText(QRectF(0.06, 0.06, 0.88, 0.14), QObject::tr("So sánh / Hai cột"), 28, true, theme.titleColor, Qt::AlignLeft | Qt::AlignVCenter);
        addText(QRectF(0.06, 0.24, 0.42, 0.66), QObject::tr("• Nội dung cột trái"), 18, false, theme.bodyColor, Qt::AlignLeft | Qt::AlignTop);
        addText(QRectF(0.52, 0.24, 0.42, 0.66), QObject::tr("• Nội dung cột phải"), 18, false, theme.bodyColor, Qt::AlignLeft | Qt::AlignTop);
        break;
    case SlideLayout::SectionHeader: {
        SlideElement bar;
        bar.kind = ElementKind::Rect;
        bar.rect = QRectF(0.0, 0.0, 0.04, 1.0);
        bar.fillColor = theme.accent;
        s.elements.append(bar);
        addText(QRectF(0.10, 0.34, 0.82, 0.20), QObject::tr("Tiêu đề phần mới"), 36, true, theme.titleColor, Qt::AlignLeft | Qt::AlignVCenter);
        addText(QRectF(0.10, 0.56, 0.72, 0.14), QObject::tr("Mô tả ngắn cho phần này"), 18, false, theme.bodyColor, Qt::AlignLeft | Qt::AlignTop);
        break;
    }
    case SlideLayout::Blank:
        break;
    }
    return s;
}

namespace {

QJsonObject encodeElement(const SlideElement &el) {
    QJsonObject o;
    o["k"] = int(el.kind);
    o["x"] = el.rect.x();
    o["y"] = el.rect.y();
    o["w"] = el.rect.width();
    o["h"] = el.rect.height();
    if (!el.text.isEmpty()) o["t"] = el.text;
    if (!el.altText.isEmpty()) o["alt"] = el.altText;
    if (el.fontFamily != QStringLiteral("Noto Sans")) o["ff"] = el.fontFamily;
    if (el.fontSize != 20) o["fs"] = el.fontSize;
    if (el.bold) o["b"] = true;
    if (el.italic) o["i"] = true;
    if (el.underline) o["u"] = true;
    if (el.textColor.isValid()) o["tc"] = el.textColor.name(QColor::HexArgb);
    if (el.fillColor.isValid() && el.fillColor.alpha() > 0) o["fc"] = el.fillColor.name(QColor::HexArgb);
    if (el.strokeColor.isValid() && el.strokeColor.alpha() > 0) o["sc"] = el.strokeColor.name(QColor::HexArgb);
    if (el.strokeWidth != 2) o["sw"] = el.strokeWidth;
    o["al"] = int(el.align);
    if (el.animation != AnimationType::None) {
        o["anim"] = int(el.animation);
        o["animD"] = el.animDelayMs;
        o["animT"] = el.animDurationMs;
    }
    if (el.kind == ElementKind::Table) {
        o["tr"] = el.tableRows;
        o["tc_n"] = el.tableCols;
    }
    if (el.kind == ElementKind::Chart) o["ck"] = int(el.chartKind);
    if (el.kind == ElementKind::Image && !el.image.isNull()) {
        QByteArray bytes;
        QBuffer buf(&bytes);
        buf.open(QIODevice::WriteOnly);
        el.image.save(&buf, "PNG");
        o["img"] = QString::fromLatin1(bytes.toBase64());
    }
    return o;
}

SlideElement decodeElement(const QJsonObject &o) {
    SlideElement el;
    el.kind = static_cast<ElementKind>(o["k"].toInt(0));
    el.rect = QRectF(o["x"].toDouble(0.1), o["y"].toDouble(0.1), o["w"].toDouble(0.3), o["h"].toDouble(0.2));
    el.text = o["t"].toString();
    el.altText = o["alt"].toString();
    if (o.contains("ff")) el.fontFamily = o["ff"].toString();
    el.fontSize = o["fs"].toInt(20);
    el.bold = o["b"].toBool();
    el.italic = o["i"].toBool();
    el.underline = o["u"].toBool();
    if (o.contains("tc")) el.textColor = QColor(o["tc"].toString());
    if (o.contains("fc")) el.fillColor = QColor(o["fc"].toString());
    if (o.contains("sc")) el.strokeColor = QColor(o["sc"].toString());
    el.strokeWidth = o["sw"].toInt(2);
    el.align = static_cast<Qt::Alignment>(o["al"].toInt(int(Qt::AlignLeft | Qt::AlignTop)));
    el.animation = static_cast<AnimationType>(o["anim"].toInt(0));
    el.animDelayMs = o["animD"].toInt(0);
    el.animDurationMs = o["animT"].toInt(500);
    el.tableRows = o["tr"].toInt(3);
    el.tableCols = o["tc_n"].toInt(3);
    el.chartKind = static_cast<ChartKind>(o["ck"].toInt(0));
    if (el.kind == ElementKind::Image && o.contains("img")) {
        el.image.loadFromData(QByteArray::fromBase64(o["img"].toString().toLatin1()), "PNG");
    }
    return el;
}

QString xmlEsc(const QString &s) {
    QString out;
    out.reserve(s.size() + 8);
    for (QChar ch : s) {
        switch (ch.unicode()) {
        case '&': out += QStringLiteral("&amp;"); break;
        case '<': out += QStringLiteral("&lt;"); break;
        case '>': out += QStringLiteral("&gt;"); break;
        case '"': out += QStringLiteral("&quot;"); break;
        case '\'': out += QStringLiteral("&apos;"); break;
        default: out += ch; break;
        }
    }
    return out;
}

} // namespace

bool encodePresentation(const Presentation &pres, QByteArray &out, QString &error) {
    Q_UNUSED(error);
    QJsonObject root;
    root["format"] = QStringLiteral("simhi-slides");
    root["version"] = 2;
    root["theme"] = pres.themeId;
    root["widescreen"] = pres.widescreen;

    QJsonArray arr;
    for (const auto &s : pres.slides) {
        QJsonObject so;
        so["layout"] = int(s.layout);
        so["transition"] = int(s.transition);
        if (s.transitionDurationMs != 450) so["tDur"] = s.transitionDurationMs;
        if (s.customBg.isValid()) so["bg"] = s.customBg.name();
        if (s.useGradientBg) so["grad"] = true;
        if (!s.notes.isEmpty()) so["notes"] = s.notes;
        if (!s.comments.isEmpty()) {
            QJsonArray ca;
            for (const auto &c : s.comments) ca.append(c);
            so["comments"] = ca;
        }
        QJsonArray els;
        for (const auto &el : s.elements) els.append(encodeElement(el));
        so["elements"] = els;
        arr.append(so);
    }
    root["slides"] = arr;
    out = QJsonDocument(root).toJson(QJsonDocument::Compact);
    return true;
}

bool decodePresentation(const QByteArray &data, Presentation &pres, QString &error) {
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        error = QObject::tr("Tệp trình chiếu không hợp lệ.");
        return false;
    }
    const QJsonObject root = doc.object();
    if (root["format"].toString() != QStringLiteral("simhi-slides")) {
        error = QObject::tr("Định dạng trình chiếu không được nhận dạng.");
        return false;
    }
    const int ver = root["version"].toInt(0);
    const QJsonArray arr = root["slides"].toArray();
    if (arr.isEmpty()) {
        error = QObject::tr("Tệp trình chiếu không có trang chiếu nào.");
        return false;
    }

    Presentation loaded;
    if (ver == 1) {
        const SlideTheme theme = findTheme(QStringLiteral("office-light"));
        for (const auto &v : arr) {
            Slide s = makeSlideWithLayout(SlideLayout::TitleAndContent, theme);
            const QString txt = v.toString();
            const QString first = txt.section(QLatin1Char('\n'), 0, 0);
            const QString rest = txt.section(QLatin1Char('\n'), 1);
            if (s.elements.size() >= 2) {
                s.elements[0].text = first;
                s.elements[1].text = rest;
            }
            loaded.slides.append(s);
        }
        pres = std::move(loaded);
        return true;
    }

    if (ver != 2) {
        error = QObject::tr("Phiên bản tệp trình chiếu không được hỗ trợ.");
        return false;
    }

    loaded.themeId = root["theme"].toString(QStringLiteral("office-light"));
    loaded.widescreen = root.contains("widescreen") ? root["widescreen"].toBool(true) : true;
    for (const auto &v : arr) {
        const QJsonObject so = v.toObject();
        Slide s;
        s.layout = static_cast<SlideLayout>(so["layout"].toInt(1));
        s.transition = static_cast<TransitionType>(so["transition"].toInt(0));
        s.transitionDurationMs = so["tDur"].toInt(450);
        if (so.contains("bg")) s.customBg = QColor(so["bg"].toString());
        s.useGradientBg = so["grad"].toBool(false);
        s.notes = so["notes"].toString();
        for (const auto &cv : so["comments"].toArray()) s.comments.append(cv.toString());
        for (const auto &ev : so["elements"].toArray())
            s.elements.append(decodeElement(ev.toObject()));
        loaded.slides.append(s);
    }
    pres = std::move(loaded);
    return true;
}

bool exportPptx(const Presentation &pres, QByteArray &out, QString &error) {
    if (pres.slides.isEmpty()) {
        error = QObject::tr("Không có trang chiếu để xuất.");
        return false;
    }
    const qint64 slideW = 9144000;
    const qint64 slideH = pres.widescreen ? 5143500 : 6858000;

    QList<Simhi::ZipEntry> entries;

    QString ct = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Override PartName=\"/ppt/presentation.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml\"/>");
    for (int i = 0; i < pres.slides.size(); ++i) {
        ct += QStringLiteral("<Override PartName=\"/ppt/slides/slide%1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.presentationml.slide+xml\"/>")
                  .arg(i + 1);
    }
    ct += QStringLiteral("</Types>");
    entries.append({QStringLiteral("[Content_Types].xml"), ct.toUtf8()});

    entries.append({QStringLiteral("_rels/.rels"), QByteArray(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"ppt/presentation.xml\"/>"
        "</Relationships>")});

    QString presXml = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<p:presentation xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
        "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
        "xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\">"
        "<p:sldIdLst>");
    QString presRels = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">");

    for (int i = 0; i < pres.slides.size(); ++i) {
        presXml += QStringLiteral("<p:sldId id=\"%1\" r:id=\"rId%2\"/>").arg(256 + i).arg(i + 1);
        presRels += QStringLiteral("<Relationship Id=\"rId%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide\" Target=\"slides/slide%1.xml\"/>").arg(i + 1);

        QString sXml = QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<p:sld xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
            "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
            "xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\">"
            "<p:cSld><p:spTree>"
            "<p:nvGrpSpPr><p:cNvPr id=\"1\" name=\"\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr>"
            "<p:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"0\" cy=\"0\"/></a:xfrm></p:grpSpPr>");

        int spId = 2;
        for (const auto &el : pres.slides[i].elements) {
            const qint64 x = qint64(el.rect.x() * slideW);
            const qint64 y = qint64(el.rect.y() * slideH);
            const qint64 cx = std::max<qint64>(100000, qint64(el.rect.width() * slideW));
            const qint64 cy = std::max<qint64>(100000, qint64(el.rect.height() * slideH));
            if (el.kind == ElementKind::TextBox) {
                sXml += QStringLiteral(
                    "<p:sp><p:nvSpPr><p:cNvPr id=\"%1\" name=\"TextBox %1\" descr=\"%6\"/><p:cNvSpPr txBox=\"1\"/><p:nvPr/></p:nvSpPr>"
                    "<p:spPr><a:xfrm><a:off x=\"%2\" y=\"%3\"/><a:ext cx=\"%4\" cy=\"%5\"/></a:xfrm>"
                    "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom><a:noFill/></p:spPr>"
                    "<p:txBody><a:bodyPr/><a:lstStyle/>")
                            .arg(spId++).arg(x).arg(y).arg(cx).arg(cy).arg(xmlEsc(el.altText));
                for (const QString &line : el.text.split(QLatin1Char('\n'))) {
                    sXml += QStringLiteral("<a:p><a:r><a:rPr lang=\"en-US\" sz=\"%1\" b=\"%2\" i=\"%3\"/><a:t>%4</a:t></a:r></a:p>")
                                .arg(el.fontSize * 100)
                                .arg(el.bold ? "1" : "0")
                                .arg(el.italic ? "1" : "0")
                                .arg(xmlEsc(line));
                }
                sXml += QStringLiteral("</p:txBody></p:sp>");
            } else if (el.kind != ElementKind::Image) {
                QString prst = QStringLiteral("rect");
                if (el.kind == ElementKind::RoundedRect) prst = QStringLiteral("roundRect");
                else if (el.kind == ElementKind::Ellipse) prst = QStringLiteral("ellipse");
                else if (el.kind == ElementKind::Triangle) prst = QStringLiteral("triangle");
                else if (el.kind == ElementKind::Arrow) prst = QStringLiteral("rightArrow");
                sXml += QStringLiteral(
                    "<p:sp><p:nvSpPr><p:cNvPr id=\"%1\" name=\"Shape %1\" descr=\"%7\"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr>"
                    "<p:spPr><a:xfrm><a:off x=\"%2\" y=\"%3\"/><a:ext cx=\"%4\" cy=\"%5\"/></a:xfrm>"
                    "<a:prstGeom prst=\"%6\"><a:avLst/></a:prstGeom></p:spPr></p:sp>")
                            .arg(spId++).arg(x).arg(y).arg(cx).arg(cy).arg(prst, xmlEsc(el.altText));
            }
        }
        sXml += QStringLiteral("</p:spTree></p:cSld></p:sld>");
        entries.append({QStringLiteral("ppt/slides/slide%1.xml").arg(i + 1), sXml.toUtf8()});
    }

    presXml += QStringLiteral("</p:sldIdLst><p:sldSz cx=\"%1\" cy=\"%2\"/></p:presentation>").arg(slideW).arg(slideH);
    presRels += QStringLiteral("</Relationships>");
    entries.append({QStringLiteral("ppt/presentation.xml"), presXml.toUtf8()});
    entries.append({QStringLiteral("ppt/_rels/presentation.xml.rels"), presRels.toUtf8()});

    return Simhi::ZipArchive::write(entries, out, error);
}

bool exportOdp(const Presentation &pres, QByteArray &out, QString &error) {
    if (pres.slides.isEmpty()) {
        error = QObject::tr("Không có trang chiếu để xuất.");
        return false;
    }
    const double pwCm = 25.4;
    const double phCm = pres.widescreen ? 14.287 : 19.05;

    QString content = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<office:document-content "
        "xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" "
        "xmlns:draw=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\" "
        "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
        "xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\" "
        "xmlns:presentation=\"urn:oasis:names:tc:opendocument:xmlns:presentation:1.0\" "
        "office:version=\"1.2\"><office:body><office:presentation>");

    for (int i = 0; i < pres.slides.size(); ++i) {
        content += QStringLiteral("<draw:page draw:name=\"Slide%1\">").arg(i + 1);
        for (const auto &el : pres.slides[i].elements) {
            const double x = el.rect.x() * pwCm;
            const double y = el.rect.y() * phCm;
            const double w = el.rect.width() * pwCm;
            const double h = el.rect.height() * phCm;
            if (el.kind == ElementKind::TextBox) {
                content += QStringLiteral(
                    "<draw:frame svg:x=\"%1cm\" svg:y=\"%2cm\" svg:width=\"%3cm\" svg:height=\"%4cm\">"
                    "<draw:text-box>")
                               .arg(x, 0, 'f', 2).arg(y, 0, 'f', 2).arg(w, 0, 'f', 2).arg(h, 0, 'f', 2);
                for (const QString &line : el.text.split(QLatin1Char('\n')))
                    content += QStringLiteral("<text:p>%1</text:p>").arg(xmlEsc(line));
                content += QStringLiteral("</draw:text-box></draw:frame>");
            }
        }
        content += QStringLiteral("</draw:page>");
    }
    content += QStringLiteral("</office:presentation></office:body></office:document-content>");

    QList<Simhi::ZipEntry> entries;
    entries.append({QStringLiteral("mimetype"), QByteArray("application/vnd.oasis.opendocument.presentation")});
    entries.append({QStringLiteral("content.xml"), content.toUtf8()});
    entries.append({QStringLiteral("META-INF/manifest.xml"), QByteArray(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\" manifest:version=\"1.2\">"
        "<manifest:file-entry manifest:full-path=\"/\" manifest:media-type=\"application/vnd.oasis.opendocument.presentation\"/>"
        "<manifest:file-entry manifest:full-path=\"content.xml\" manifest:media-type=\"text/xml\"/>"
        "</manifest:manifest>")});

    return Simhi::ZipArchive::write(entries, out, error);
}

bool exportSlidesAsImages(const Presentation &pres, const QString &dirPath, const QString &format, QString &error) {
    if (pres.slides.isEmpty()) {
        error = QObject::tr("Không có trang chiếu để xuất.");
        return false;
    }
    QDir dir(dirPath);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        error = QObject::tr("Không thể tạo thư mục xuất ảnh.");
        return false;
    }
    const QSize sz = pres.widescreen ? QSize(1920, 1080) : QSize(1440, 1080);
    const SlideTheme theme = findTheme(pres.themeId);
    const QString ext = format.toLower() == QStringLiteral("jpg") ? QStringLiteral("jpg") : QStringLiteral("png");
    for (int i = 0; i < pres.slides.size(); ++i) {
        QImage img(sz, QImage::Format_RGB32);
        QPainter p(&img);
        renderSlide(p, QRectF(0, 0, sz.width(), sz.height()), pres.slides[i], theme, -1, false);
        p.end();
        const QString file = dir.filePath(QStringLiteral("slide_%1.%2").arg(i + 1, 2, 10, QLatin1Char('0')).arg(ext));
        if (!img.save(file, ext.toUpper().toLatin1().constData(), 92)) {
            error = QObject::tr("Không thể lưu ảnh: %1").arg(file);
            return false;
        }
    }
    return true;
}

void renderSlide(QPainter &p, const QRectF &target, const Slide &slide, const SlideTheme &theme, int selectedIndex, bool showGuides, int animElapsedMs) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setClipRect(target);

    // Background (solid or gradient)
    const QColor bg = slide.customBg.isValid() ? slide.customBg : theme.background;
    if (slide.useGradientBg) {
        QLinearGradient grad(target.topLeft(), target.bottomRight());
        grad.setColorAt(0.0, bg);
        grad.setColorAt(1.0, bg.darker(118));
        p.fillRect(target, grad);
    } else {
        p.fillRect(target, bg);
    }

    if (slide.layout != SlideLayout::Blank) {
        p.fillRect(QRectF(target.left(), target.bottom() - target.height() * 0.012, target.width(), target.height() * 0.012), theme.accent);
    }

    if (showGuides) {
        p.setPen(QPen(QColor(150, 150, 150, 90), 1, Qt::DashLine));
        p.drawLine(QPointF(target.center().x(), target.top()), QPointF(target.center().x(), target.bottom()));
        p.drawLine(QPointF(target.left(), target.center().y()), QPointF(target.right(), target.center().y()));
    }

    const double scale = target.width() / 960.0;

    for (int i = 0; i < slide.elements.size(); ++i) {
        const auto &el = slide.elements[i];
        QRectF r(target.left() + el.rect.x() * target.width(),
                 target.top() + el.rect.y() * target.height(),
                 el.rect.width() * target.width(),
                 el.rect.height() * target.height());

        // Per-element animation transform when playing slideshow
        p.save();
        if (animElapsedMs >= 0 && el.animation != AnimationType::None) {
            const int dur = std::max(100, el.animDurationMs);
            const double t = std::clamp((animElapsedMs - el.animDelayMs) / double(dur), 0.0, 1.0);
            const double eased = 1.0 - (1.0 - t) * (1.0 - t); // easeOutQuad
            if (el.animation == AnimationType::FadeIn) {
                p.setOpacity(eased);
            } else if (el.animation == AnimationType::FlyIn) {
                p.setOpacity(std::min(1.0, eased * 1.4));
                r.translate(0, (1.0 - eased) * target.height() * 0.18);
            } else if (el.animation == AnimationType::Zoom) {
                const QPointF c = r.center();
                const double s = 0.25 + 0.75 * eased;
                p.setOpacity(eased);
                p.translate(c);
                p.scale(s, s);
                p.translate(-c);
            }
        }

        switch (el.kind) {
        case ElementKind::TextBox: {
            if (el.fillColor.isValid() && el.fillColor.alpha() > 0) p.fillRect(r, el.fillColor);
            if (el.strokeColor.isValid() && el.strokeColor.alpha() > 0) {
                p.setPen(QPen(el.strokeColor, std::max(1.0, el.strokeWidth * scale)));
                p.drawRect(r);
            }
            QFont f(el.fontFamily);
            f.setPixelSize(std::max(6, int(el.fontSize * scale * 1.25)));
            f.setBold(el.bold);
            f.setItalic(el.italic);
            f.setUnderline(el.underline);
            p.setFont(f);
            p.setPen(el.textColor.isValid() ? el.textColor : theme.bodyColor);
            p.drawText(r.adjusted(6 * scale, 4 * scale, -6 * scale, -4 * scale), int(el.align | Qt::TextWordWrap), el.text);
            break;
        }
        case ElementKind::Rect:
            p.setBrush(el.fillColor.isValid() ? el.fillColor : QBrush(Qt::NoBrush));
            p.setPen(el.strokeColor.isValid() && el.strokeColor.alpha() > 0 ? QPen(el.strokeColor, std::max(1.0, el.strokeWidth * scale)) : QPen(Qt::NoPen));
            p.drawRect(r);
            break;
        case ElementKind::RoundedRect:
            p.setBrush(el.fillColor.isValid() ? el.fillColor : QBrush(Qt::NoBrush));
            p.setPen(el.strokeColor.isValid() && el.strokeColor.alpha() > 0 ? QPen(el.strokeColor, std::max(1.0, el.strokeWidth * scale)) : QPen(Qt::NoPen));
            p.drawRoundedRect(r, 14 * scale, 14 * scale);
            break;
        case ElementKind::Ellipse:
            p.setBrush(el.fillColor.isValid() ? el.fillColor : QBrush(Qt::NoBrush));
            p.setPen(el.strokeColor.isValid() && el.strokeColor.alpha() > 0 ? QPen(el.strokeColor, std::max(1.0, el.strokeWidth * scale)) : QPen(Qt::NoPen));
            p.drawEllipse(r);
            break;
        case ElementKind::Triangle: {
            p.setBrush(el.fillColor.isValid() ? el.fillColor : QBrush(Qt::NoBrush));
            p.setPen(el.strokeColor.isValid() && el.strokeColor.alpha() > 0 ? QPen(el.strokeColor, std::max(1.0, el.strokeWidth * scale)) : QPen(Qt::NoPen));
            QPolygonF tri;
            tri << QPointF(r.center().x(), r.top()) << r.bottomRight() << r.bottomLeft();
            p.drawPolygon(tri);
            break;
        }
        case ElementKind::Arrow: {
            p.setBrush(el.fillColor.isValid() ? el.fillColor : theme.accent);
            p.setPen(el.strokeColor.isValid() && el.strokeColor.alpha() > 0 ? QPen(el.strokeColor, std::max(1.0, el.strokeWidth * scale)) : QPen(Qt::NoPen));
            const double midY = r.center().y();
            const double shaftH = r.height() * 0.36;
            const double headX = r.left() + r.width() * 0.65;
            QPolygonF poly;
            poly << QPointF(r.left(), midY - shaftH / 2)
                 << QPointF(headX, midY - shaftH / 2)
                 << QPointF(headX, r.top())
                 << QPointF(r.right(), midY)
                 << QPointF(headX, r.bottom())
                 << QPointF(headX, midY + shaftH / 2)
                 << QPointF(r.left(), midY + shaftH / 2);
            p.drawPolygon(poly);
            break;
        }
        case ElementKind::Line:
            p.setPen(QPen(el.strokeColor.isValid() && el.strokeColor.alpha() > 0 ? el.strokeColor : theme.accent,
                          std::max(1.5, el.strokeWidth * scale)));
            p.drawLine(r.bottomLeft(), r.topRight());
            break;
        case ElementKind::Table: {
            const int rows = std::max(1, el.tableRows);
            const int cols = std::max(1, el.tableCols);
            const double rh = r.height() / rows;
            const double cw = r.width() / cols;
            p.fillRect(r, Qt::white);
            p.fillRect(QRectF(r.left(), r.top(), r.width(), rh), theme.accent);
            p.setPen(QPen(QColor("#94a3b8"), std::max(1.0, scale)));
            for (int rr = 0; rr <= rows; ++rr)
                p.drawLine(QPointF(r.left(), r.top() + rr * rh), QPointF(r.right(), r.top() + rr * rh));
            for (int cc = 0; cc <= cols; ++cc)
                p.drawLine(QPointF(r.left() + cc * cw, r.top()), QPointF(r.left() + cc * cw, r.bottom()));
            break;
        }
        case ElementKind::Chart: {
            p.fillRect(r, QColor(255, 255, 255, 235));
            p.setPen(QPen(QColor("#cbd5e1"), std::max(1.0, scale)));
            p.drawRect(r);
            static const double kVals[] = {0.35, 0.72, 0.54, 0.88, 0.62};
            static const QColor kCols[] = {QColor("#c43e1c"), QColor("#2563eb"), QColor("#16a34a"), QColor("#f59e0b"), QColor("#7c3aed")};
            const QRectF plot = r.adjusted(14 * scale, 12 * scale, -14 * scale, -12 * scale);
            if (el.chartKind == ChartKind::Pie) {
                const double side = std::min(plot.width(), plot.height());
                const QRectF c(plot.center().x() - side / 2, plot.center().y() - side / 2, side, side);
                double sum = 0; for (double v : kVals) sum += v;
                double ang = 0;
                for (int k = 0; k < 5; ++k) {
                    const double span = 360.0 * kVals[k] / sum;
                    p.setBrush(kCols[k]); p.setPen(QPen(Qt::white, 1.2 * scale));
                    p.drawPie(c, int(ang * 16), int(span * 16));
                    ang += span;
                }
            } else if (el.chartKind == ChartKind::Line || el.chartKind == ChartKind::Area) {
                QPolygonF line, area;
                area << plot.bottomLeft();
                for (int k = 0; k < 5; ++k) {
                    const QPointF pt(plot.left() + plot.width() * k / 4.0, plot.bottom() - plot.height() * kVals[k]);
                    line << pt; area << pt;
                }
                area << plot.bottomRight();
                if (el.chartKind == ChartKind::Area) {
                    p.setPen(Qt::NoPen);
                    p.setBrush(QColor(theme.accent.red(), theme.accent.green(), theme.accent.blue(), 80));
                    p.drawPolygon(area);
                }
                p.setPen(QPen(theme.accent, std::max(2.0, 2.5 * scale)));
                p.drawPolyline(line);
            } else {
                const double step = plot.width() / 5.0;
                for (int k = 0; k < 5; ++k) {
                    const double h = plot.height() * kVals[k];
                    p.setPen(Qt::NoPen); p.setBrush(kCols[k]);
                    p.drawRect(QRectF(plot.left() + k * step + step * 0.16, plot.bottom() - h, step * 0.68, h));
                }
            }
            break;
        }
        case ElementKind::Image:
            if (!el.image.isNull()) p.drawImage(r, el.image);
            break;
        }

        if (i == selectedIndex) {
            p.setPen(QPen(QColor("#c43e1c"), 1.6, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawRect(r);
            const QRectF handle(r.right() - 6, r.bottom() - 6, 10, 10);
            p.setPen(QPen(QColor("#c43e1c"), 1.2));
            p.setBrush(Qt::white);
            p.drawRect(handle);
        }
        p.restore();
    }

    p.restore();
}

QPixmap renderThumbnail(const Slide &slide, const SlideTheme &theme, const QSize &size, int slideNumber) {
    QPixmap pm(size * 2);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    const QRectF card(2, 2, size.width() - 4, size.height() - 4);
    renderSlide(p, card, slide, theme, -1, false);
    p.setPen(QPen(QColor(120, 120, 120, 120), 1));
    p.setBrush(Qt::NoBrush);
    p.drawRect(card);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 120));
    p.drawRoundedRect(QRectF(5, 5, 18, 14), 3, 3);
    QFont f(QStringLiteral("Sans Serif")); f.setPixelSize(9); f.setBold(true);
    p.setFont(f); p.setPen(Qt::white);
    p.drawText(QRectF(5, 5, 18, 14), Qt::AlignCenter, QString::number(slideNumber));
    return pm;
}

} // namespace Simhi::Ppt
