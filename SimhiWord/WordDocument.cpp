#include "SimhiWord/WordDocument.h"
#include <QBuffer>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPixmap>
#include <QRegularExpression>
#include <QSet>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextFragment>
#include <QUrl>

namespace Simhi::Word {
namespace {
constexpr qsizetype maxDocumentBytes = 100 * 1024 * 1024;
}
bool encode(const QTextDocument &doc, QByteArray &data, QString &error) { return encode(doc, DocumentSettings{}, data, error); }
bool encode(const QTextDocument &doc, const DocumentSettings &settings, QByteArray &data, QString &error) {
    error.clear(); QJsonObject images;
    for (const auto &name : imageNames(doc)) {
        const QImage image = resourceImage(doc, name);
        if (image.isNull()) { error = QStringLiteral("Không thể lưu ảnh '%1': dữ liệu ảnh không có sẵn.").arg(name); return false; }
        QByteArray png;
        if (!encodeImagePng(image, png)) { error = QStringLiteral("Ảnh quá lớn hoặc không thể mã hóa."); return false; }
        images.insert(name, QString::fromLatin1(png.toBase64()));
    }
    const QJsonObject obj{{"format", "simhi-word"}, {"version", 2}, {"html", doc.toHtml()}, {"images", images}, {"page", settings.toJson()}};
    const QByteArray result = QJsonDocument(obj).toJson();
    if (result.size() > maxDocumentBytes) { error = QStringLiteral("Tài liệu vượt giới hạn 100 MB."); return false; }
    data = result; return true;
}
bool decode(const QByteArray &data, QTextDocument &document, QString &error) { DocumentSettings ignored; return decode(data, document, ignored, error); }
bool decode(const QByteArray &data, QTextDocument &document, DocumentSettings &settings, QString &error) {
    error.clear();
    if (data.size() > maxDocumentBytes) { error = QStringLiteral("Tài liệu vượt giới hạn 100 MB."); return false; }
    QJsonParseError parse; const auto json = QJsonDocument::fromJson(data, &parse); const auto obj = json.object();
    const int version = obj.value("version").toInt();
    if (parse.error != QJsonParseError::NoError || !json.isObject() || obj.value("format").toString() != QStringLiteral("simhi-word") || (version != 1 && version != 2) || !obj.value("html").isString() || (version == 2 && !obj.value("images").isObject())) {
        error = QStringLiteral("Tệp Simhi Word không hợp lệ hoặc phiên bản không được hỗ trợ."); return false;
    }
    QMap<QString, QImage> images;
    const auto encodedImages = obj.value("images").toObject();
    for (auto it = encodedImages.begin(); it != encodedImages.end(); ++it) {
        if (!it.value().isString() || it.key().isEmpty() || it.value().toString().size() > (maxImageBytes * 4 / 3 + 8)) { error = QStringLiteral("Dữ liệu ảnh không hợp lệ."); return false; }
        const auto decoded = QByteArray::fromBase64Encoding(it.value().toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
        QImage image;
        if (!decoded || decoded.decoded.size() > maxImageBytes || !image.loadFromData(decoded.decoded, "PNG") || qint64(image.width()) * image.height() > 40000000) { error = QStringLiteral("Dữ liệu ảnh không hợp lệ hoặc quá lớn."); return false; }
        images.insert(it.key(), image);
    }
    // Validate against a temporary document before touching the editor.
    QTextDocument candidate; candidate.setHtml(obj.value("html").toString());
    if (version == 2) {
        for (const auto &name : imageNames(candidate)) if (!images.contains(name)) { error = QStringLiteral("Thiếu dữ liệu ảnh '%1'.").arg(name); return false; }
    }
    document.setHtml(obj.value("html").toString());
    for (auto it = images.begin(); it != images.end(); ++it) document.addResource(QTextDocument::ImageResource, QUrl(it.key()), it.value());
    document.markContentsDirty(0, document.characterCount());
    settings = DocumentSettings::fromJson(obj.value("page").toObject());
    return true;
}
}
