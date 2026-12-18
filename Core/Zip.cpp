#include "Core/Zip.h"
#include <QtEndian>
#include <zlib.h>

namespace Simhi {
namespace {

constexpr quint32 kLocalHeaderSig = 0x04034b50;
constexpr quint32 kCentralHeaderSig = 0x02014b50;
constexpr quint32 kEocdSig = 0x06054b50;
constexpr quint16 kFlagUtf8 = 0x0800;
constexpr quint16 kMethodStore = 0;
constexpr quint16 kMethodDeflate = 8;
constexpr qsizetype kMaxUncompressedEntry = 100 * 1024 * 1024;
constexpr int kMaxEntries = 4096;

void appendU16(QByteArray &buf, quint16 v) {
    uchar b[2];
    qToLittleEndian(v, b);
    buf.append(reinterpret_cast<const char *>(b), 2);
}

void appendU32(QByteArray &buf, quint32 v) {
    uchar b[4];
    qToLittleEndian(v, b);
    buf.append(reinterpret_cast<const char *>(b), 4);
}

quint16 readU16(const char *p) { return qFromLittleEndian<quint16>(reinterpret_cast<const uchar *>(p)); }
quint32 readU32(const char *p) { return qFromLittleEndian<quint32>(reinterpret_cast<const uchar *>(p)); }

quint32 computeCrc32(const QByteArray &data) {
    uLong crc = crc32(0L, Z_NULL, 0);
    if (!data.isEmpty()) {
        crc = crc32(crc, reinterpret_cast<const Bytef *>(data.constData()), static_cast<uInt>(data.size()));
    }
    return static_cast<quint32>(crc);
}

bool deflateRaw(const QByteArray &in, QByteArray &out) {
    if (in.isEmpty()) {
        out.clear();
        return true;
    }
    z_stream zs{};
    if (deflateInit2(&zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK)
        return false;
    zs.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(in.constData()));
    zs.avail_in = static_cast<uInt>(in.size());

    out.clear();
    char buf[16384];
    int ret = Z_OK;
    do {
        zs.next_out = reinterpret_cast<Bytef *>(buf);
        zs.avail_out = sizeof(buf);
        ret = deflate(&zs, Z_FINISH);
        if (ret == Z_STREAM_ERROR) {
            deflateEnd(&zs);
            return false;
        }
        const qsizetype have = sizeof(buf) - zs.avail_out;
        if (have > 0) out.append(buf, have);
    } while (zs.avail_out == 0);
    deflateEnd(&zs);
    return ret == Z_STREAM_END;
}

bool inflateRaw(const QByteArray &in, quint32 expectedSize, QByteArray &out) {
    if (expectedSize > static_cast<quint32>(kMaxUncompressedEntry))
        return false;
    if (expectedSize == 0 && in.isEmpty()) {
        out.clear();
        return true;
    }
    z_stream zs{};
    if (inflateInit2(&zs, -MAX_WBITS) != Z_OK)
        return false;
    zs.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(in.constData()));
    zs.avail_in = static_cast<uInt>(in.size());

    out.clear();
    out.reserve(static_cast<qsizetype>(expectedSize));
    char buf[16384];
    int ret = Z_OK;
    do {
        zs.next_out = reinterpret_cast<Bytef *>(buf);
        zs.avail_out = sizeof(buf);
        ret = inflate(&zs, Z_NO_FLUSH);
        if (ret != Z_OK && ret != Z_STREAM_END) {
            inflateEnd(&zs);
            return false;
        }
        const qsizetype have = sizeof(buf) - zs.avail_out;
        if (have > 0) {
            if (out.size() + have > kMaxUncompressedEntry) {
                inflateEnd(&zs);
                return false;
            }
            out.append(buf, have);
        }
    } while (ret != Z_STREAM_END && zs.avail_in > 0);
    inflateEnd(&zs);
    return ret == Z_STREAM_END;
}

struct CentralRecord {
    QByteArray nameUtf8;
    quint16 method = kMethodStore;
    quint32 crc = 0;
    quint32 compSize = 0;
    quint32 uncompSize = 0;
    quint32 localOffset = 0;
};

} // namespace

bool ZipArchive::write(const QList<ZipEntry> &entries, QByteArray &out, QString &error) {
    error.clear();
    out.clear();
    QList<CentralRecord> central;
    central.reserve(entries.size());

    for (const auto &entry : entries) {
        const QByteArray nameUtf8 = entry.name.toUtf8();
        if (nameUtf8.isEmpty() || nameUtf8.size() > 65535) {
            error = QStringLiteral("Tên mục ZIP không hợp lệ.");
            return false;
        }
        const quint32 crc = computeCrc32(entry.data);
        QByteArray compressed;
        quint16 method = kMethodStore;
        const QByteArray *payload = &entry.data;
        if (entry.data.size() > 32 && deflateRaw(entry.data, compressed) && compressed.size() < entry.data.size()) {
            method = kMethodDeflate;
            payload = &compressed;
        }

        const quint32 offset = static_cast<quint32>(out.size());
        appendU32(out, kLocalHeaderSig);
        appendU16(out, 20); // version needed 2.0
        appendU16(out, kFlagUtf8);
        appendU16(out, method);
        appendU16(out, 0); // mod time
        appendU16(out, 0x5421); // mod date
        appendU32(out, crc);
        appendU32(out, static_cast<quint32>(payload->size()));
        appendU32(out, static_cast<quint32>(entry.data.size()));
        appendU16(out, static_cast<quint16>(nameUtf8.size()));
        appendU16(out, 0); // extra len
        out.append(nameUtf8);
        out.append(*payload);

        central.append({nameUtf8, method, crc, static_cast<quint32>(payload->size()),
                        static_cast<quint32>(entry.data.size()), offset});
    }

    const quint32 centralOffset = static_cast<quint32>(out.size());
    for (const auto &rec : central) {
        appendU32(out, kCentralHeaderSig);
        appendU16(out, 20); // version made by
        appendU16(out, 20); // version needed
        appendU16(out, kFlagUtf8);
        appendU16(out, rec.method);
        appendU16(out, 0);
        appendU16(out, 0x5421);
        appendU32(out, rec.crc);
        appendU32(out, rec.compSize);
        appendU32(out, rec.uncompSize);
        appendU16(out, static_cast<quint16>(rec.nameUtf8.size()));
        appendU16(out, 0); // extra len
        appendU16(out, 0); // comment len
        appendU16(out, 0); // disk number
        appendU16(out, 0); // internal attrs
        appendU32(out, 0); // external attrs
        appendU32(out, rec.localOffset);
        out.append(rec.nameUtf8);
    }
    const quint32 centralSize = static_cast<quint32>(out.size()) - centralOffset;

    appendU32(out, kEocdSig);
    appendU16(out, 0);
    appendU16(out, 0);
    appendU16(out, static_cast<quint16>(central.size()));
    appendU16(out, static_cast<quint16>(central.size()));
    appendU32(out, centralSize);
    appendU32(out, centralOffset);
    appendU16(out, 0); // comment len
    return true;
}

bool ZipArchive::read(const QByteArray &data, QHash<QString, QByteArray> &entries, QString &error) {
    error.clear();
    entries.clear();
    if (data.size() < 22) {
        error = QStringLiteral("Tệp ZIP quá ngắn hoặc không hợp lệ.");
        return false;
    }

    const char *raw = data.constData();
    const qsizetype size = data.size();
    qsizetype eocdPos = -1;
    const qsizetype minSearch = qMax<qsizetype>(0, size - 65557);
    for (qsizetype i = size - 22; i >= minSearch; --i) {
        if (readU32(raw + i) == kEocdSig) {
            eocdPos = i;
            break;
        }
    }
    if (eocdPos < 0) {
        error = QStringLiteral("Không tìm thấy cấu trúc ZIP hợp lệ.");
        return false;
    }

    const quint16 entryCount = readU16(raw + eocdPos + 10);
    const quint32 centralSize = readU32(raw + eocdPos + 12);
    const quint32 centralOffset = readU32(raw + eocdPos + 16);
    if (entryCount > kMaxEntries || static_cast<qsizetype>(centralOffset) + centralSize > eocdPos) {
        error = QStringLiteral("Thư mục trung tâm ZIP không hợp lệ.");
        return false;
    }

    qsizetype pos = centralOffset;
    for (quint16 i = 0; i < entryCount; ++i) {
        if (pos + 46 > eocdPos || readU32(raw + pos) != kCentralHeaderSig) {
            error = QStringLiteral("Mục thư mục ZIP bị hỏng.");
            return false;
        }
        const quint16 method = readU16(raw + pos + 10);
        const quint32 crc = readU32(raw + pos + 16);
        const quint32 compSize = readU32(raw + pos + 20);
        const quint32 uncompSize = readU32(raw + pos + 24);
        const quint16 nameLen = readU16(raw + pos + 28);
        const quint16 extraLen = readU16(raw + pos + 30);
        const quint16 commentLen = readU16(raw + pos + 32);
        const quint32 localOffset = readU32(raw + pos + 42);

        if (pos + 46 + nameLen + extraLen + commentLen > eocdPos) {
            error = QStringLiteral("Mục ZIP vượt quá kích thước tệp.");
            return false;
        }
        const QString name = QString::fromUtf8(raw + pos + 46, nameLen);
        pos += 46 + nameLen + extraLen + commentLen;

        if (name.endsWith(QLatin1Char('/')))
            continue;

        if (static_cast<qsizetype>(localOffset) + 30 > size || readU32(raw + localOffset) != kLocalHeaderSig) {
            error = QStringLiteral("Tiêu đề cục bộ ZIP không hợp lệ cho '%1'.").arg(name);
            return false;
        }
        const quint16 lNameLen = readU16(raw + localOffset + 26);
        const quint16 lExtraLen = readU16(raw + localOffset + 28);
        const qsizetype dataOffset = static_cast<qsizetype>(localOffset) + 30 + lNameLen + lExtraLen;
        if (dataOffset + compSize > size) {
            error = QStringLiteral("Dữ liệu nén bị cắt cụt cho '%1'.").arg(name);
            return false;
        }

        const QByteArray compressed = QByteArray::fromRawData(raw + dataOffset, static_cast<qsizetype>(compSize));
        QByteArray uncompressed;
        if (method == kMethodStore) {
            if (compSize != uncompSize || uncompSize > static_cast<quint32>(kMaxUncompressedEntry)) {
                error = QStringLiteral("Kích thước mục '%1' không hợp lệ.").arg(name);
                return false;
            }
            uncompressed = QByteArray(compressed.constData(), compressed.size());
        } else if (method == kMethodDeflate) {
            if (!inflateRaw(compressed, uncompSize, uncompressed)) {
                error = QStringLiteral("Giải nén '%1' thất bại.").arg(name);
                return false;
            }
        } else {
            error = QStringLiteral("Phương thức nén ZIP không được hỗ trợ (%1).").arg(method);
            return false;
        }

        if (computeCrc32(uncompressed) != crc) {
            error = QStringLiteral("Lỗi kiểm tra CRC32 cho '%1'.").arg(name);
            return false;
        }
        entries.insert(name, uncompressed);
    }
    return true;
}

} // namespace Simhi
