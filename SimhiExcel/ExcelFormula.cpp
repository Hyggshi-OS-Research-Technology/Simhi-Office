#include "SimhiExcel/ExcelFormula.h"
#include <QDate>
#include <QDateTime>
#include <QLocale>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace Simhi::Excel {

QString colToName(int col) {
    QString s;
    int c = col;
    while (c >= 0) {
        s.prepend(QChar('A' + (c % 26)));
        c = c / 26 - 1;
    }
    return s;
}

int nameToCol(const QString &name) {
    if (name.isEmpty()) return -1;
    int col = 0;
    for (QChar ch : name.toUpper()) {
        if (ch < 'A' || ch > 'Z') return -1;
        col = col * 26 + (ch.unicode() - 'A' + 1);
    }
    return col - 1;
}

QString cellAddress(int row, int col, bool absRow, bool absCol) {
    return (absCol ? QStringLiteral("$") : QString()) + colToName(col) +
           (absRow ? QStringLiteral("$") : QString()) + QString::number(row + 1);
}

bool parseAddress(const QString &addr, int &row, int &col) {
    static const QRegularExpression re(QStringLiteral("^\\$?([A-Za-z]+)\\$?(\\d+)$"));
    const auto m = re.match(addr.trimmed());
    if (!m.hasMatch()) return false;
    const int c = nameToCol(m.captured(1));
    bool ok = false;
    const int r = m.captured(2).toInt(&ok) - 1;
    if (!ok || r < 0 || c < 0 || r >= kMaxRows || c >= kMaxCols) return false;
    row = r;
    col = c;
    return true;
}

QString rangeAddress(const CellRange &range) {
    const auto n = range.normalized();
    if (n.r1 == n.r2 && n.c1 == n.c2) return cellAddress(n.r1, n.c1);
    return cellAddress(n.r1, n.c1) + QLatin1Char(':') + cellAddress(n.r2, n.c2);
}

bool parseRange(const QString &text, CellRange &range) {
    const QString trimmed = text.trimmed();
    const int colon = trimmed.indexOf(QLatin1Char(':'));
    if (colon < 0) {
        int r = 0, c = 0;
        if (!parseAddress(trimmed, r, c)) return false;
        range = {r, c, r, c};
        return true;
    }
    int r1 = 0, c1 = 0, r2 = 0, c2 = 0;
    if (!parseAddress(trimmed.left(colon), r1, c1) || !parseAddress(trimmed.mid(colon + 1), r2, c2))
        return false;
    range = CellRange{r1, c1, r2, c2}.normalized();
    return true;
}

QVariant parseLiteralValue(const QString &raw) {
    if (raw.isEmpty()) return QVariant();
    const QString trimmed = raw.trimmed();
    if (trimmed.compare(QStringLiteral("TRUE"), Qt::CaseInsensitive) == 0) return true;
    if (trimmed.compare(QStringLiteral("FALSE"), Qt::CaseInsensitive) == 0) return false;
    bool ok = false;
    const double num = trimmed.toDouble(&ok);
    if (ok && std::isfinite(num)) return num;
    // Strip trailing %
    if (trimmed.endsWith(QLatin1Char('%'))) {
        const double pct = trimmed.chopped(1).trimmed().toDouble(&ok);
        if (ok && std::isfinite(pct)) return pct / 100.0;
    }
    return raw;
}

static QString formatWithThousands(double val, int decimals, bool useThousands) {
    const QLocale loc = QLocale::c();
    QString s = loc.toString(val, 'f', decimals);
    if (!useThousands) return s;
    const int dot = s.indexOf(QLatin1Char('.'));
    const int start = (s.startsWith(QLatin1Char('-')) ? 1 : 0);
    QString intPart = (dot >= 0 ? s.mid(start, dot - start) : s.mid(start));
    QString out;
    int count = 0;
    for (int i = intPart.size() - 1; i >= 0; --i) {
        if (count > 0 && count % 3 == 0) out.prepend(QLatin1Char(','));
        out.prepend(intPart[i]);
        ++count;
    }
    if (start) out.prepend(QLatin1Char('-'));
    if (dot >= 0) out += s.mid(dot);
    return out;
}

QString formatCellValue(const Cell &cell) {
    if (!cell.error.isEmpty()) return cell.error;
    if (cell.raw.isEmpty() && !cell.value.isValid()) return QString();
    const auto &fmt = cell.format;
    if (fmt.numFormat == NumberFormat::Text) return cell.raw.isEmpty() ? cell.value.toString() : cell.raw;

    const auto v = cell.value;
    if (!v.isValid()) return cell.raw;
    if (v.metaType().id() == QMetaType::Bool) return v.toBool() ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
    if (v.metaType().id() == QMetaType::Double || v.metaType().id() == QMetaType::Int) {
        const double d = v.toDouble();
        switch (fmt.numFormat) {
        case NumberFormat::Number:
            return formatWithThousands(d, fmt.decimals, fmt.useThousands);
        case NumberFormat::Currency:
            return formatWithThousands(d, fmt.decimals, fmt.useThousands) + QStringLiteral(" ") + fmt.currencySymbol;
        case NumberFormat::Percentage:
            return formatWithThousands(d * 100.0, fmt.decimals, false) + QLatin1Char('%');
        case NumberFormat::Date: {
            const QDate base(1899, 12, 30);
            const QDate dt = base.addDays(static_cast<qint64>(std::floor(d)));
            return dt.isValid() ? dt.toString(QStringLiteral("dd/MM/yyyy")) : QString::number(d);
        }
        case NumberFormat::General:
        default: {
            if (std::abs(d) >= 1e12 || (d != 0.0 && std::abs(d) < 1e-6))
                return QString::number(d, 'g', 10);
            double rounded = std::round(d);
            if (std::abs(d - rounded) < 1e-10)
                return QString::number(static_cast<qlonglong>(rounded));
            return QString::number(d, 'g', 12);
        }
        }
    }
    return v.toString();
}

const QList<FunctionInfo> &builtinFunctions() {
    static const QList<FunctionInfo> list = {
        {QStringLiteral("SUM"), QStringLiteral("Toán học"), QStringLiteral("SUM(số1, [số2], ...)"), QStringLiteral("Tính tổng các giá trị hoặc vùng ô.")},
        {QStringLiteral("AVERAGE"), QStringLiteral("Thống kê"), QStringLiteral("AVERAGE(số1, [số2], ...)"), QStringLiteral("Tính trung bình cộng của các số.")},
        {QStringLiteral("MIN"), QStringLiteral("Thống kê"), QStringLiteral("MIN(số1, [số2], ...)"), QStringLiteral("Tìm giá trị nhỏ nhất.")},
        {QStringLiteral("MAX"), QStringLiteral("Thống kê"), QStringLiteral("MAX(số1, [số2], ...)"), QStringLiteral("Tìm giá trị lớn nhất.")},
        {QStringLiteral("COUNT"), QStringLiteral("Thống kê"), QStringLiteral("COUNT(giá_trị1, ...)"), QStringLiteral("Đếm số ô chứa giá trị số.")},
        {QStringLiteral("COUNTA"), QStringLiteral("Thống kê"), QStringLiteral("COUNTA(giá_trị1, ...)"), QStringLiteral("Đếm số ô không rỗng.")},
        {QStringLiteral("COUNTIF"), QStringLiteral("Thống kê"), QStringLiteral("COUNTIF(vùng, điều_kiện)"), QStringLiteral("Đếm số ô thỏa mãn điều kiện.")},
        {QStringLiteral("SUMIF"), QStringLiteral("Toán học"), QStringLiteral("SUMIF(vùng, điều_kiện, [vùng_tổng])"), QStringLiteral("Tính tổng các ô thỏa mãn điều kiện.")},
        {QStringLiteral("PRODUCT"), QStringLiteral("Toán học"), QStringLiteral("PRODUCT(số1, ...)"), QStringLiteral("Tính tích các số.")},
        {QStringLiteral("ABS"), QStringLiteral("Toán học"), QStringLiteral("ABS(số)"), QStringLiteral("Trả về giá trị tuyệt đối.")},
        {QStringLiteral("ROUND"), QStringLiteral("Toán học"), QStringLiteral("ROUND(số, chữ_số)"), QStringLiteral("Làm tròn số đến số chữ số thập phân.")},
        {QStringLiteral("ROUNDUP"), QStringLiteral("Toán học"), QStringLiteral("ROUNDUP(số, chữ_số)"), QStringLiteral("Làm tròn lên.")},
        {QStringLiteral("ROUNDDOWN"), QStringLiteral("Toán học"), QStringLiteral("ROUNDDOWN(số, chữ_số)"), QStringLiteral("Làm tròn xuống.")},
        {QStringLiteral("INT"), QStringLiteral("Toán học"), QStringLiteral("INT(số)"), QStringLiteral("Làm tròn xuống số nguyên gần nhất.")},
        {QStringLiteral("MOD"), QStringLiteral("Toán học"), QStringLiteral("MOD(số, số_chia)"), QStringLiteral("Trả về phần dư của phép chia.")},
        {QStringLiteral("POWER"), QStringLiteral("Toán học"), QStringLiteral("POWER(cơ_số, số_mũ)"), QStringLiteral("Tính lũy thừa.")},
        {QStringLiteral("SQRT"), QStringLiteral("Toán học"), QStringLiteral("SQRT(số)"), QStringLiteral("Tính căn bậc hai.")},
        {QStringLiteral("PI"), QStringLiteral("Toán học"), QStringLiteral("PI()"), QStringLiteral("Trả về hằng số π.")},
        {QStringLiteral("RAND"), QStringLiteral("Toán học"), QStringLiteral("RAND()"), QStringLiteral("Số ngẫu nhiên từ 0 đến 1.")},
        {QStringLiteral("IF"), QStringLiteral("Logic"), QStringLiteral("IF(điều_kiện, nếu_đúng, [nếu_sai])"), QStringLiteral("Kiểm tra điều kiện và trả về giá trị tương ứng.")},
        {QStringLiteral("AND"), QStringLiteral("Logic"), QStringLiteral("AND(đk1, [đk2], ...)"), QStringLiteral("Trả về TRUE nếu tất cả đều đúng.")},
        {QStringLiteral("OR"), QStringLiteral("Logic"), QStringLiteral("OR(đk1, [đk2], ...)"), QStringLiteral("Trả về TRUE nếu có ít nhất một đúng.")},
        {QStringLiteral("NOT"), QStringLiteral("Logic"), QStringLiteral("NOT(điều_kiện)"), QStringLiteral("Đảo ngược giá trị logic.")},
        {QStringLiteral("IFERROR"), QStringLiteral("Logic"), QStringLiteral("IFERROR(biểu_thức, giá_trị_nếu_lỗi)"), QStringLiteral("Trả về giá trị thay thế nếu có lỗi.")},
        {QStringLiteral("CONCAT"), QStringLiteral("Văn bản"), QStringLiteral("CONCAT(chuỗi1, [chuỗi2], ...)"), QStringLiteral("Nối các chuỗi văn bản.")},
        {QStringLiteral("LEN"), QStringLiteral("Văn bản"), QStringLiteral("LEN(chuỗi)"), QStringLiteral("Đếm số ký tự trong chuỗi.")},
        {QStringLiteral("UPPER"), QStringLiteral("Văn bản"), QStringLiteral("UPPER(chuỗi)"), QStringLiteral("Chuyển thành chữ IN HOA.")},
        {QStringLiteral("LOWER"), QStringLiteral("Văn bản"), QStringLiteral("LOWER(chuỗi)"), QStringLiteral("Chuyển thành chữ thường.")},
        {QStringLiteral("PROPER"), QStringLiteral("Văn bản"), QStringLiteral("PROPER(chuỗi)"), QStringLiteral("Viết hoa chữ cái đầu mỗi từ.")},
        {QStringLiteral("TRIM"), QStringLiteral("Văn bản"), QStringLiteral("TRIM(chuỗi)"), QStringLiteral("Xóa khoảng trắng thừa.")},
        {QStringLiteral("LEFT"), QStringLiteral("Văn bản"), QStringLiteral("LEFT(chuỗi, [số_ký_tự])"), QStringLiteral("Lấy các ký tự bên trái.")},
        {QStringLiteral("RIGHT"), QStringLiteral("Văn bản"), QStringLiteral("RIGHT(chuỗi, [số_ký_tự])"), QStringLiteral("Lấy các ký tự bên phải.")},
        {QStringLiteral("MID"), QStringLiteral("Văn bản"), QStringLiteral("MID(chuỗi, bắt_đầu, số_ký_tự)"), QStringLiteral("Lấy chuỗi con từ vị trí bất kỳ.")},
        {QStringLiteral("FIND"), QStringLiteral("Văn bản"), QStringLiteral("FIND(tìm, trong_chuỗi, [bắt_đầu])"), QStringLiteral("Tìm vị trí chuỗi con (phân biệt hoa/thường).")},
        {QStringLiteral("SUBSTITUTE"), QStringLiteral("Văn bản"), QStringLiteral("SUBSTITUTE(chuỗi, cũ, mới)"), QStringLiteral("Thay thế chuỗi con.")},
        {QStringLiteral("TODAY"), QStringLiteral("Ngày giờ"), QStringLiteral("TODAY()"), QStringLiteral("Trả về ngày hôm nay.")},
        {QStringLiteral("NOW"), QStringLiteral("Ngày giờ"), QStringLiteral("NOW()"), QStringLiteral("Trả về ngày và giờ hiện tại.")},
        {QStringLiteral("VLOOKUP"), QStringLiteral("Tra cứu"), QStringLiteral("VLOOKUP(giá_trị, bảng, cột, [chính_xác])"), QStringLiteral("Tìm kiếm theo cột đầu tiên của bảng.")},
    };
    return list;
}

namespace {

struct EvalResult {
    QVariant value;
    QString error;
    bool isRange = false;
    int rangeSheet = -1;
    CellRange range{};

    bool isError() const { return !error.isEmpty(); }
    static EvalResult err(const QString &e) { EvalResult r; r.error = e; return r; }
    static EvalResult num(double d) {
        if (!std::isfinite(d)) return err(QStringLiteral("#NUM!"));
        EvalResult r; r.value = d; return r;
    }
    static EvalResult str(const QString &s) { EvalResult r; r.value = s; return r; }
    static EvalResult boolean(bool b) { EvalResult r; r.value = b; return r; }
};

struct CellKey {
    int sheet = 0;
    int row = 0;
    int col = 0;
    bool operator==(const CellKey &o) const = default;
};

size_t qHash(const CellKey &k, size_t seed = 0) {
    return ::qHash(k.sheet, seed) ^ (::qHash(k.row, seed) << 3) ^ (::qHash(k.col, seed) << 7);
}

class Evaluator {
public:
    Evaluator(QList<Sheet> &sheets, QSet<CellKey> &visiting)
        : sheets_(sheets), visiting_(visiting) {}

    EvalResult evalCell(int sheetIdx, int r, int c) {
        if (sheetIdx < 0 || sheetIdx >= sheets_.size()) return EvalResult::err(QStringLiteral("#REF!"));
        Cell *cell = sheets_[sheetIdx].findCell(r, c);
        if (!cell) return EvalResult{};
        if (!cell->isFormula()) {
            cell->value = parseLiteralValue(cell->raw);
            cell->error.clear();
            EvalResult res;
            res.value = cell->value;
            return res;
        }
        const CellKey key{sheetIdx, r, c};
        if (visiting_.contains(key)) {
            cell->error = QStringLiteral("#CIRCULAR!");
            cell->value = QVariant();
            return EvalResult::err(cell->error);
        }
        visiting_.insert(key);
        const EvalResult res = evalExpression(sheetIdx, cell->raw.mid(1));
        visiting_.remove(key);
        if (res.isError()) {
            cell->error = res.error;
            cell->value = QVariant();
        } else {
            cell->error.clear();
            cell->value = res.value;
        }
        return res;
    }

    EvalResult evalExpression(int sheetIdx, const QString &expr) {
        const QString prevExpr = expr_;
        const int prevPos = pos_;
        const int prevSheet = curSheet_;
        expr_ = expr;
        pos_ = 0;
        curSheet_ = sheetIdx;
        skipSpaces();
        EvalResult res;
        if (pos_ < expr_.size()) {
            res = parseComparison();
            if (res.isRange) res = resolveCell(res.rangeSheet, res.range.r1, res.range.c1);
            skipSpaces();
            if (pos_ < expr_.size() && !res.isError()) res = EvalResult::err(QStringLiteral("#ERROR!"));
        }
        expr_ = prevExpr;
        pos_ = prevPos;
        curSheet_ = prevSheet;
        return res;
    }

private:
    QList<Sheet> &sheets_;
    QSet<CellKey> &visiting_;
    QString expr_;
    int pos_ = 0;
    int curSheet_ = 0;

    void skipSpaces() {
        while (pos_ < expr_.size() && expr_[pos_].isSpace()) ++pos_;
    }

    bool match(QChar ch) {
        skipSpaces();
        if (pos_ < expr_.size() && expr_[pos_] == ch) { ++pos_; return true; }
        return false;
    }

    bool matchStr(const QString &s) {
        skipSpaces();
        if (expr_.mid(pos_, s.size()) == s) { pos_ += s.size(); return true; }
        return false;
    }

    EvalResult resolveCell(int sheetIdx, int r, int c) {
        return evalCell(sheetIdx, r, c);
    }

    double toNumber(const EvalResult &r, bool &ok) {
        ok = true;
        if (r.isError()) { ok = false; return 0.0; }
        const auto &v = r.value;
        if (!v.isValid() || v.toString().isEmpty()) return 0.0;
        if (v.metaType().id() == QMetaType::Bool) return v.toBool() ? 1.0 : 0.0;
        if (v.metaType().id() == QMetaType::Double || v.metaType().id() == QMetaType::Int) return v.toDouble();
        bool conv = false;
        const double d = v.toString().trimmed().toDouble(&conv);
        if (!conv) { ok = false; return 0.0; }
        return d;
    }

    bool toBool(const EvalResult &r) {
        if (r.value.metaType().id() == QMetaType::Bool) return r.value.toBool();
        if (r.value.metaType().id() == QMetaType::Double || r.value.metaType().id() == QMetaType::Int)
            return r.value.toDouble() != 0.0;
        const QString s = r.value.toString().trimmed();
        if (s.compare(QStringLiteral("TRUE"), Qt::CaseInsensitive) == 0) return true;
        if (s.compare(QStringLiteral("FALSE"), Qt::CaseInsensitive) == 0) return false;
        return !s.isEmpty();
    }

    QString toString(const EvalResult &r) {
        if (!r.value.isValid()) return QString();
        if (r.value.metaType().id() == QMetaType::Bool)
            return r.value.toBool() ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
        if (r.value.metaType().id() == QMetaType::Double) {
            const double d = r.value.toDouble();
            if (std::abs(d - std::round(d)) < 1e-10 && std::abs(d) < 1e12)
                return QString::number(static_cast<qlonglong>(std::round(d)));
            return QString::number(d, 'g', 12);
        }
        return r.value.toString();
    }

    int findSheetByName(const QString &name) const {
        for (int i = 0; i < sheets_.size(); ++i)
            if (sheets_[i].name.compare(name, Qt::CaseInsensitive) == 0) return i;
        return -1;
    }

    void collectValues(const QList<EvalResult> &args, QList<EvalResult> &out) {
        for (const auto &a : args) {
            if (!a.isRange) {
                out.append(a);
                continue;
            }
            if (a.rangeSheet < 0 || a.rangeSheet >= sheets_.size()) {
                out.append(EvalResult::err(QStringLiteral("#REF!")));
                continue;
            }
            const auto n = a.range.normalized();
            for (int r = n.r1; r <= n.r2; ++r) {
                for (int c = n.c1; c <= n.c2; ++c) {
                    if (sheets_[a.rangeSheet].findCell(r, c))
                        out.append(evalCell(a.rangeSheet, r, c));
                    else
                        out.append(EvalResult{});
                }
            }
        }
    }

    bool matchesCriteria(const EvalResult &val, const QString &criteria) {
        static const QRegularExpression opRe(QStringLiteral("^(<=|>=|<>|<|>|=)(.*)$"));
        const auto m = opRe.match(criteria.trimmed());
        QString op = QStringLiteral("=");
        QString rhs = criteria;
        if (m.hasMatch()) { op = m.captured(1); rhs = m.captured(2).trimmed(); }
        bool rhsNumOk = false;
        const double rhsNum = rhs.toDouble(&rhsNumOk);
        bool lhsNumOk = false;
        const double lhsNum = toNumber(val, lhsNumOk);
        if (rhsNumOk && lhsNumOk) {
            if (op == "=") return std::abs(lhsNum - rhsNum) < 1e-12;
            if (op == "<>") return std::abs(lhsNum - rhsNum) >= 1e-12;
            if (op == "<") return lhsNum < rhsNum;
            if (op == "<=") return lhsNum <= rhsNum;
            if (op == ">") return lhsNum > rhsNum;
            if (op == ">=") return lhsNum >= rhsNum;
        }
        const QString ls = toString(val);
        if (op == "=") return ls.compare(rhs, Qt::CaseInsensitive) == 0;
        if (op == "<>") return ls.compare(rhs, Qt::CaseInsensitive) != 0;
        const int cmp = ls.compare(rhs, Qt::CaseInsensitive);
        if (op == "<") return cmp < 0;
        if (op == "<=") return cmp <= 0;
        if (op == ">") return cmp > 0;
        if (op == ">=") return cmp >= 0;
        return false;
    }

    EvalResult parseComparison() {
        EvalResult left = parseConcat();
        if (left.isError()) return left;
        while (true) {
            skipSpaces();
            QString op;
            if (matchStr(QStringLiteral("<="))) op = QStringLiteral("<=");
            else if (matchStr(QStringLiteral(">="))) op = QStringLiteral(">=");
            else if (matchStr(QStringLiteral("<>"))) op = QStringLiteral("<>");
            else if (match('<')) op = QStringLiteral("<");
            else if (match('>')) op = QStringLiteral(">");
            else if (match('=')) op = QStringLiteral("=");
            else break;

            EvalResult right = parseConcat();
            if (left.isRange) left = resolveCell(left.rangeSheet, left.range.r1, left.range.c1);
            if (right.isRange) right = resolveCell(right.rangeSheet, right.range.r1, right.range.c1);
            if (left.isError()) return left;
            if (right.isError()) return right;

            bool lOk = false, rOk = false;
            const double ln = toNumber(left, lOk);
            const double rn = toNumber(right, rOk);
            bool res = false;
            if (lOk && rOk && left.value.metaType().id() != QMetaType::QString && right.value.metaType().id() != QMetaType::QString) {
                if (op == "=") res = std::abs(ln - rn) < 1e-12;
                else if (op == "<>") res = std::abs(ln - rn) >= 1e-12;
                else if (op == "<") res = ln < rn;
                else if (op == "<=") res = ln <= rn;
                else if (op == ">") res = ln > rn;
                else if (op == ">=") res = ln >= rn;
            } else {
                const int cmp = toString(left).compare(toString(right), Qt::CaseInsensitive);
                if (op == "=") res = (cmp == 0);
                else if (op == "<>") res = (cmp != 0);
                else if (op == "<") res = (cmp < 0);
                else if (op == "<=") res = (cmp <= 0);
                else if (op == ">") res = (cmp > 0);
                else if (op == ">=") res = (cmp >= 0);
            }
            left = EvalResult::boolean(res);
        }
        return left;
    }

    EvalResult parseConcat() {
        EvalResult left = parseAddSub();
        while (match('&')) {
            EvalResult right = parseAddSub();
            if (left.isRange) left = resolveCell(left.rangeSheet, left.range.r1, left.range.c1);
            if (right.isRange) right = resolveCell(right.rangeSheet, right.range.r1, right.range.c1);
            if (left.isError()) return left;
            if (right.isError()) return right;
            left = EvalResult::str(toString(left) + toString(right));
        }
        return left;
    }

    EvalResult parseAddSub() {
        EvalResult left = parseMulDiv();
        while (true) {
            skipSpaces();
            QChar op;
            if (match('+')) op = '+';
            else if (match('-')) op = '-';
            else break;
            EvalResult right = parseMulDiv();
            if (left.isRange) left = resolveCell(left.rangeSheet, left.range.r1, left.range.c1);
            if (right.isRange) right = resolveCell(right.rangeSheet, right.range.r1, right.range.c1);
            if (left.isError()) return left;
            if (right.isError()) return right;
            bool lOk = false, rOk = false;
            const double ln = toNumber(left, lOk);
            const double rn = toNumber(right, rOk);
            if (!lOk || !rOk) return EvalResult::err(QStringLiteral("#VALUE!"));
            left = EvalResult::num(op == '+' ? ln + rn : ln - rn);
        }
        return left;
    }

    EvalResult parseMulDiv() {
        EvalResult left = parsePower();
        while (true) {
            skipSpaces();
            QChar op;
            if (match('*')) op = '*';
            else if (match('/')) op = '/';
            else break;
            EvalResult right = parsePower();
            if (left.isRange) left = resolveCell(left.rangeSheet, left.range.r1, left.range.c1);
            if (right.isRange) right = resolveCell(right.rangeSheet, right.range.r1, right.range.c1);
            if (left.isError()) return left;
            if (right.isError()) return right;
            bool lOk = false, rOk = false;
            const double ln = toNumber(left, lOk);
            const double rn = toNumber(right, rOk);
            if (!lOk || !rOk) return EvalResult::err(QStringLiteral("#VALUE!"));
            if (op == '/') {
                if (std::abs(rn) < 1e-15) return EvalResult::err(QStringLiteral("#DIV/0!"));
                left = EvalResult::num(ln / rn);
            } else {
                left = EvalResult::num(ln * rn);
            }
        }
        return left;
    }

    EvalResult parsePower() {
        EvalResult left = parseUnary();
        if (match('^')) {
            EvalResult right = parsePower();
            if (left.isRange) left = resolveCell(left.rangeSheet, left.range.r1, left.range.c1);
            if (right.isRange) right = resolveCell(right.rangeSheet, right.range.r1, right.range.c1);
            if (left.isError()) return left;
            if (right.isError()) return right;
            bool lOk = false, rOk = false;
            const double ln = toNumber(left, lOk);
            const double rn = toNumber(right, rOk);
            if (!lOk || !rOk) return EvalResult::err(QStringLiteral("#VALUE!"));
            return EvalResult::num(std::pow(ln, rn));
        }
        return left;
    }

    EvalResult parseUnary() {
        skipSpaces();
        if (match('-')) {
            EvalResult v = parseUnary();
            if (v.isRange) v = resolveCell(v.rangeSheet, v.range.r1, v.range.c1);
            if (v.isError()) return v;
            bool ok = false; const double d = toNumber(v, ok);
            return ok ? EvalResult::num(-d) : EvalResult::err(QStringLiteral("#VALUE!"));
        }
        if (match('+')) return parseUnary();
        EvalResult v = parsePrimary();
        while (match('%')) {
            if (v.isRange) v = resolveCell(v.rangeSheet, v.range.r1, v.range.c1);
            if (v.isError()) return v;
            bool ok = false; const double d = toNumber(v, ok);
            if (!ok) return EvalResult::err(QStringLiteral("#VALUE!"));
            v = EvalResult::num(d / 100.0);
        }
        return v;
    }

    EvalResult parsePrimary() {
        skipSpaces();
        if (pos_ >= expr_.size()) return EvalResult::err(QStringLiteral("#ERROR!"));
        const QChar ch = expr_[pos_];

        // Parenthesized expression
        if (ch == '(') {
            ++pos_;
            EvalResult v = parseComparison();
            if (!match(')')) return EvalResult::err(QStringLiteral("#ERROR!"));
            return v;
        }

        // String literal
        if (ch == '"') {
            ++pos_;
            QString s;
            while (pos_ < expr_.size()) {
                if (expr_[pos_] == '"') {
                    if (pos_ + 1 < expr_.size() && expr_[pos_ + 1] == '"') { s += '"'; pos_ += 2; continue; }
                    ++pos_;
                    return EvalResult::str(s);
                }
                s += expr_[pos_++];
            }
            return EvalResult::err(QStringLiteral("#ERROR!"));
        }

        // Number literal
        if (ch.isDigit() || (ch == '.' && pos_ + 1 < expr_.size() && expr_[pos_ + 1].isDigit())) {
            const int start = pos_;
            while (pos_ < expr_.size() && (expr_[pos_].isDigit() || expr_[pos_] == '.')) ++pos_;
            if (pos_ < expr_.size() && (expr_[pos_] == 'e' || expr_[pos_] == 'E')) {
                ++pos_;
                if (pos_ < expr_.size() && (expr_[pos_] == '+' || expr_[pos_] == '-')) ++pos_;
                while (pos_ < expr_.size() && expr_[pos_].isDigit()) ++pos_;
            }
            bool ok = false;
            const double d = expr_.mid(start, pos_ - start).toDouble(&ok);
            return ok ? EvalResult::num(d) : EvalResult::err(QStringLiteral("#NUM!"));
        }

        // Quoted sheet name e.g. 'Sheet 2'!A1
        if (ch == '\'') {
            ++pos_;
            QString sheetName;
            while (pos_ < expr_.size() && expr_[pos_] != '\'') sheetName += expr_[pos_++];
            if (pos_ >= expr_.size() || expr_[pos_] != '\'') return EvalResult::err(QStringLiteral("#REF!"));
            ++pos_;
            if (!match('!')) return EvalResult::err(QStringLiteral("#REF!"));
            const int targetSheet = findSheetByName(sheetName);
            if (targetSheet < 0) return EvalResult::err(QStringLiteral("#REF!"));
            return parseRef(targetSheet);
        }

        // Identifier: function call, boolean, sheet!ref, or cell/range ref
        if (ch.isLetter() || ch == '$' || ch == '_') {
            const int start = pos_;
            while (pos_ < expr_.size() && (expr_[pos_].isLetterOrNumber() || expr_[pos_] == '$' || expr_[pos_] == '_' || expr_[pos_] == '.'))
                ++pos_;
            const QString ident = expr_.mid(start, pos_ - start);
            skipSpaces();

            // Sheet reference: SheetName!A1
            if (pos_ < expr_.size() && expr_[pos_] == '!') {
                ++pos_;
                const int targetSheet = findSheetByName(ident);
                if (targetSheet < 0) return EvalResult::err(QStringLiteral("#REF!"));
                return parseRef(targetSheet);
            }

            // Function call: NAME(...)
            if (pos_ < expr_.size() && expr_[pos_] == '(') {
                ++pos_;
                QList<EvalResult> args;
                skipSpaces();
                if (pos_ < expr_.size() && expr_[pos_] != ')') {
                    while (true) {
                        args.append(parseComparison());
                        skipSpaces();
                        if (match(',')) continue;
                        break;
                    }
                }
                if (!match(')')) return EvalResult::err(QStringLiteral("#ERROR!"));
                return callFunction(ident.toUpper(), args);
            }

            // Boolean literals
            if (ident.compare(QStringLiteral("TRUE"), Qt::CaseInsensitive) == 0) return EvalResult::boolean(true);
            if (ident.compare(QStringLiteral("FALSE"), Qt::CaseInsensitive) == 0) return EvalResult::boolean(false);

            // Cell or range ref
            pos_ = start;
            return parseRef(curSheet_);
        }

        return EvalResult::err(QStringLiteral("#ERROR!"));
    }

    EvalResult parseRef(int sheetIdx) {
        const int start = pos_;
        while (pos_ < expr_.size() && (expr_[pos_].isLetterOrNumber() || expr_[pos_] == '$')) ++pos_;
        const QString first = expr_.mid(start, pos_ - start);
        int r1 = 0, c1 = 0;
        if (!parseAddress(first, r1, c1)) return EvalResult::err(QStringLiteral("#NAME?"));
        skipSpaces();
        if (match(':')) {
            const int s2 = pos_;
            while (pos_ < expr_.size() && (expr_[pos_].isLetterOrNumber() || expr_[pos_] == '$')) ++pos_;
            const QString second = expr_.mid(s2, pos_ - s2);
            int r2 = 0, c2 = 0;
            if (!parseAddress(second, r2, c2)) return EvalResult::err(QStringLiteral("#REF!"));
            EvalResult res;
            res.isRange = true;
            res.rangeSheet = sheetIdx;
            res.range = CellRange{r1, c1, r2, c2}.normalized();
            return res;
        }
        return resolveCell(sheetIdx, r1, c1);
    }

    EvalResult callFunction(const QString &name, const QList<EvalResult> &args) {
        auto resolveArg = [this](const EvalResult &a) {
            return a.isRange ? resolveCell(a.rangeSheet, a.range.r1, a.range.c1) : a;
        };

        if (name == "SUM") {
            QList<EvalResult> vals; collectValues(args, vals);
            double sum = 0.0;
            for (const auto &v : vals) {
                if (v.isError()) return v;
                if (v.value.metaType().id() == QMetaType::Double || v.value.metaType().id() == QMetaType::Int)
                    sum += v.value.toDouble();
            }
            return EvalResult::num(sum);
        }
        if (name == "AVERAGE" || name == "AVG") {
            QList<EvalResult> vals; collectValues(args, vals);
            double sum = 0.0; int cnt = 0;
            for (const auto &v : vals) {
                if (v.isError()) return v;
                if (v.value.metaType().id() == QMetaType::Double || v.value.metaType().id() == QMetaType::Int) {
                    sum += v.value.toDouble(); ++cnt;
                }
            }
            return cnt == 0 ? EvalResult::err(QStringLiteral("#DIV/0!")) : EvalResult::num(sum / cnt);
        }
        if (name == "MIN") {
            QList<EvalResult> vals; collectValues(args, vals);
            bool found = false; double mn = 0.0;
            for (const auto &v : vals) {
                if (v.isError()) return v;
                if (v.value.metaType().id() == QMetaType::Double || v.value.metaType().id() == QMetaType::Int) {
                    const double d = v.value.toDouble();
                    if (!found || d < mn) { mn = d; found = true; }
                }
            }
            return EvalResult::num(found ? mn : 0.0);
        }
        if (name == "MAX") {
            QList<EvalResult> vals; collectValues(args, vals);
            bool found = false; double mx = 0.0;
            for (const auto &v : vals) {
                if (v.isError()) return v;
                if (v.value.metaType().id() == QMetaType::Double || v.value.metaType().id() == QMetaType::Int) {
                    const double d = v.value.toDouble();
                    if (!found || d > mx) { mx = d; found = true; }
                }
            }
            return EvalResult::num(found ? mx : 0.0);
        }
        if (name == "COUNT") {
            QList<EvalResult> vals; collectValues(args, vals);
            int cnt = 0;
            for (const auto &v : vals)
                if (!v.isError() && (v.value.metaType().id() == QMetaType::Double || v.value.metaType().id() == QMetaType::Int))
                    ++cnt;
            return EvalResult::num(cnt);
        }
        if (name == "COUNTA") {
            QList<EvalResult> vals; collectValues(args, vals);
            int cnt = 0;
            for (const auto &v : vals)
                if (v.isError() || (v.value.isValid() && !v.value.toString().isEmpty())) ++cnt;
            return EvalResult::num(cnt);
        }
        if (name == "PRODUCT") {
            QList<EvalResult> vals; collectValues(args, vals);
            double prod = 1.0; bool any = false;
            for (const auto &v : vals) {
                if (v.isError()) return v;
                if (v.value.metaType().id() == QMetaType::Double || v.value.metaType().id() == QMetaType::Int) {
                    prod *= v.value.toDouble(); any = true;
                }
            }
            return EvalResult::num(any ? prod : 0.0);
        }
        if (name == "COUNTIF") {
            if (args.size() < 2) return EvalResult::err(QStringLiteral("#VALUE!"));
            QList<EvalResult> vals; collectValues({args[0]}, vals);
            const QString crit = toString(resolveArg(args[1]));
            int cnt = 0;
            for (const auto &v : vals) if (!v.isError() && matchesCriteria(v, crit)) ++cnt;
            return EvalResult::num(cnt);
        }
        if (name == "SUMIF") {
            if (args.size() < 2) return EvalResult::err(QStringLiteral("#VALUE!"));
            QList<EvalResult> vals; collectValues({args[0]}, vals);
            QList<EvalResult> sumVals;
            if (args.size() >= 3) collectValues({args[2]}, sumVals); else sumVals = vals;
            const QString crit = toString(resolveArg(args[1]));
            double sum = 0.0;
            for (int i = 0; i < vals.size() && i < sumVals.size(); ++i) {
                if (!vals[i].isError() && matchesCriteria(vals[i], crit)) {
                    const auto &sv = sumVals[i];
                    if (sv.value.metaType().id() == QMetaType::Double || sv.value.metaType().id() == QMetaType::Int)
                        sum += sv.value.toDouble();
                }
            }
            return EvalResult::num(sum);
        }
        if (name == "ABS") {
            if (args.size() != 1) return EvalResult::err(QStringLiteral("#VALUE!"));
            bool ok = false; const double d = toNumber(resolveArg(args[0]), ok);
            return ok ? EvalResult::num(std::abs(d)) : EvalResult::err(QStringLiteral("#VALUE!"));
        }
        if (name == "ROUND" || name == "ROUNDUP" || name == "ROUNDDOWN") {
            if (args.isEmpty()) return EvalResult::err(QStringLiteral("#VALUE!"));
            bool ok1 = false, ok2 = true;
            const double d = toNumber(resolveArg(args[0]), ok1);
            const double dec = args.size() >= 2 ? toNumber(resolveArg(args[1]), ok2) : 0.0;
            if (!ok1 || !ok2) return EvalResult::err(QStringLiteral("#VALUE!"));
            const double factor = std::pow(10.0, static_cast<int>(dec));
            double res = d * factor;
            if (name == "ROUND") res = std::round(res);
            else if (name == "ROUNDUP") res = d >= 0 ? std::ceil(res) : std::floor(res);
            else res = d >= 0 ? std::floor(res) : std::ceil(res);
            return EvalResult::num(res / factor);
        }
        if (name == "INT") {
            if (args.size() != 1) return EvalResult::err(QStringLiteral("#VALUE!"));
            bool ok = false; const double d = toNumber(resolveArg(args[0]), ok);
            return ok ? EvalResult::num(std::floor(d)) : EvalResult::err(QStringLiteral("#VALUE!"));
        }
        if (name == "MOD") {
            if (args.size() != 2) return EvalResult::err(QStringLiteral("#VALUE!"));
            bool ok1 = false, ok2 = false;
            const double a = toNumber(resolveArg(args[0]), ok1);
            const double b = toNumber(resolveArg(args[1]), ok2);
            if (!ok1 || !ok2) return EvalResult::err(QStringLiteral("#VALUE!"));
            if (std::abs(b) < 1e-15) return EvalResult::err(QStringLiteral("#DIV/0!"));
            return EvalResult::num(std::fmod(a, b));
        }
        if (name == "POWER") {
            if (args.size() != 2) return EvalResult::err(QStringLiteral("#VALUE!"));
            bool ok1 = false, ok2 = false;
            const double a = toNumber(resolveArg(args[0]), ok1);
            const double b = toNumber(resolveArg(args[1]), ok2);
            return (ok1 && ok2) ? EvalResult::num(std::pow(a, b)) : EvalResult::err(QStringLiteral("#VALUE!"));
        }
        if (name == "SQRT") {
            if (args.size() != 1) return EvalResult::err(QStringLiteral("#VALUE!"));
            bool ok = false; const double d = toNumber(resolveArg(args[0]), ok);
            if (!ok) return EvalResult::err(QStringLiteral("#VALUE!"));
            if (d < 0) return EvalResult::err(QStringLiteral("#NUM!"));
            return EvalResult::num(std::sqrt(d));
        }
        if (name == "PI") return EvalResult::num(3.14159265358979323846);
        if (name == "RAND") return EvalResult::num(QRandomGenerator::global()->generateDouble());
        if (name == "IF") {
            if (args.size() < 2) return EvalResult::err(QStringLiteral("#VALUE!"));
            const EvalResult cond = resolveArg(args[0]);
            if (cond.isError()) return cond;
            if (toBool(cond)) return resolveArg(args[1]);
            return args.size() >= 3 ? resolveArg(args[2]) : EvalResult::boolean(false);
        }
        if (name == "IFERROR") {
            if (args.size() != 2) return EvalResult::err(QStringLiteral("#VALUE!"));
            const EvalResult val = resolveArg(args[0]);
            return val.isError() ? resolveArg(args[1]) : val;
        }
        if (name == "AND") {
            QList<EvalResult> vals; collectValues(args, vals);
            for (const auto &v : vals) {
                if (v.isError()) return v;
                if (!toBool(v)) return EvalResult::boolean(false);
            }
            return EvalResult::boolean(true);
        }
        if (name == "OR") {
            QList<EvalResult> vals; collectValues(args, vals);
            for (const auto &v : vals) {
                if (v.isError()) return v;
                if (toBool(v)) return EvalResult::boolean(true);
            }
            return EvalResult::boolean(false);
        }
        if (name == "NOT") {
            if (args.size() != 1) return EvalResult::err(QStringLiteral("#VALUE!"));
            const EvalResult v = resolveArg(args[0]);
            if (v.isError()) return v;
            return EvalResult::boolean(!toBool(v));
        }
        if (name == "CONCAT" || name == "CONCATENATE") {
            QList<EvalResult> vals; collectValues(args, vals);
            QString out;
            for (const auto &v : vals) { if (v.isError()) return v; out += toString(v); }
            return EvalResult::str(out);
        }
        if (name == "LEN") {
            if (args.size() != 1) return EvalResult::err(QStringLiteral("#VALUE!"));
            return EvalResult::num(toString(resolveArg(args[0])).size());
        }
        if (name == "UPPER") return args.isEmpty() ? EvalResult::err("#VALUE!") : EvalResult::str(toString(resolveArg(args[0])).toUpper());
        if (name == "LOWER") return args.isEmpty() ? EvalResult::err("#VALUE!") : EvalResult::str(toString(resolveArg(args[0])).toLower());
        if (name == "TRIM") return args.isEmpty() ? EvalResult::err("#VALUE!") : EvalResult::str(toString(resolveArg(args[0])).simplified());
        if (name == "PROPER") {
            if (args.isEmpty()) return EvalResult::err("#VALUE!");
            QString s = toString(resolveArg(args[0])).toLower();
            bool cap = true;
            for (QChar &c : s) {
                if (c.isLetter()) { if (cap) c = c.toUpper(); cap = false; }
                else cap = true;
            }
            return EvalResult::str(s);
        }
        if (name == "LEFT" || name == "RIGHT") {
            if (args.isEmpty()) return EvalResult::err("#VALUE!");
            const QString s = toString(resolveArg(args[0]));
            bool ok = true;
            const int n = args.size() >= 2 ? static_cast<int>(toNumber(resolveArg(args[1]), ok)) : 1;
            if (!ok || n < 0) return EvalResult::err("#VALUE!");
            return EvalResult::str(name == "LEFT" ? s.left(n) : s.right(n));
        }
        if (name == "MID") {
            if (args.size() < 3) return EvalResult::err("#VALUE!");
            const QString s = toString(resolveArg(args[0]));
            bool ok1 = false, ok2 = false;
            const int start = static_cast<int>(toNumber(resolveArg(args[1]), ok1)) - 1;
            const int len = static_cast<int>(toNumber(resolveArg(args[2]), ok2));
            if (!ok1 || !ok2 || start < 0 || len < 0) return EvalResult::err("#VALUE!");
            return EvalResult::str(s.mid(start, len));
        }
        if (name == "FIND") {
            if (args.size() < 2) return EvalResult::err("#VALUE!");
            const QString needle = toString(resolveArg(args[0]));
            const QString hay = toString(resolveArg(args[1]));
            bool ok = true;
            const int start = args.size() >= 3 ? static_cast<int>(toNumber(resolveArg(args[2]), ok)) - 1 : 0;
            if (!ok || start < 0) return EvalResult::err("#VALUE!");
            const int idx = hay.indexOf(needle, start);
            return idx >= 0 ? EvalResult::num(idx + 1) : EvalResult::err("#VALUE!");
        }
        if (name == "SUBSTITUTE") {
            if (args.size() < 3) return EvalResult::err("#VALUE!");
            QString s = toString(resolveArg(args[0]));
            const QString oldS = toString(resolveArg(args[1]));
            const QString newS = toString(resolveArg(args[2]));
            return EvalResult::str(s.replace(oldS, newS));
        }
        if (name == "TODAY") {
            const QDate base(1899, 12, 30);
            return EvalResult::num(static_cast<double>(base.daysTo(QDate::currentDate())));
        }
        if (name == "NOW") {
            const QDate base(1899, 12, 30);
            const QDateTime now = QDateTime::currentDateTime();
            const double days = static_cast<double>(base.daysTo(now.date()));
            const double frac = now.time().msecsSinceStartOfDay() / 86400000.0;
            return EvalResult::num(days + frac);
        }
        if (name == "VLOOKUP") {
            if (args.size() < 3 || !args[1].isRange) return EvalResult::err("#VALUE!");
            const EvalResult key = resolveArg(args[0]);
            const auto &tbl = args[1];
            const auto n = tbl.range.normalized();
            bool ok = false;
            const int colIdx = static_cast<int>(toNumber(resolveArg(args[2]), ok));
            if (!ok || colIdx < 1 || n.c1 + colIdx - 1 > n.c2) return EvalResult::err("#REF!");
            const QString keyStr = toString(key);
            for (int r = n.r1; r <= n.r2; ++r) {
                const EvalResult cellVal = evalCell(tbl.rangeSheet, r, n.c1);
                if (toString(cellVal).compare(keyStr, Qt::CaseInsensitive) == 0)
                    return evalCell(tbl.rangeSheet, r, n.c1 + colIdx - 1);
            }
            return EvalResult::err("#N/A");
        }
        return EvalResult::err(QStringLiteral("#NAME?"));
    }
};

} // namespace

void recalculateSheet(QList<Sheet> &sheets, int sheetIndex) {
    if (sheetIndex < 0 || sheetIndex >= sheets.size()) return;
    QSet<CellKey> visiting;
    Evaluator eval(sheets, visiting);
    const auto keys = sheets[sheetIndex].cells.keys();
    for (const auto &k : keys) {
        eval.evalCell(sheetIndex, k.row, k.col);
    }
}

void recalculateWorkbook(QList<Sheet> &sheets) {
    for (int i = 0; i < sheets.size(); ++i) recalculateSheet(sheets, i);
}

QString shiftFormulaReferences(const QString &formula, int dr, int dc) {
    if (!formula.startsWith(QLatin1Char('='))) return formula;
    static const QRegularExpression refRe(QStringLiteral("(\\$?)([A-Za-z]+)(\\$?)(\\d+)(?!\\()"));
    QString out;
    int last = 0;
    bool inStr = false;
    for (int i = 0; i < formula.size(); ++i) {
        if (formula[i] == '"') inStr = !inStr;
        if (!inStr && (formula[i].isLetter() || formula[i] == '$')) {
            const auto m = refRe.match(formula, i, QRegularExpression::NormalMatch, QRegularExpression::AnchorAtOffsetMatchOption);
            if (m.hasMatch()) {
                // Skip if preceded by identifier char
                if (i > 0 && (formula[i - 1].isLetterOrNumber() || formula[i - 1] == '_')) continue;
                const bool absC = !m.captured(1).isEmpty();
                const bool absR = !m.captured(3).isEmpty();
                int c = nameToCol(m.captured(2));
                int r = m.captured(4).toInt() - 1;
                if (c >= 0 && r >= 0 && c < kMaxCols && r < kMaxRows) {
                    out += formula.mid(last, i - last);
                    const int nc = absC ? c : std::max(0, c + dc);
                    const int nr = absR ? r : std::max(0, r + dr);
                    out += cellAddress(nr, nc, absR, absC);
                    i += m.capturedLength() - 1;
                    last = i + 1;
                }
            }
        }
    }
    out += formula.mid(last);
    return out;
}

} // namespace Simhi::Excel
