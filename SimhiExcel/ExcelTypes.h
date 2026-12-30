#pragma once
#include <QColor>
#include <QHash>
#include <QList>
#include <QMap>
#include <QPair>
#include <QString>
#include <QVariant>
#include <algorithm>

namespace Simhi::Excel {

constexpr int kDefaultRows = 100;
constexpr int kDefaultCols = 26;
constexpr int kMaxRows = 10000;
constexpr int kMaxCols = 256;
constexpr int kDefaultColWidth = 100;
constexpr int kDefaultRowHeight = 24;

enum class NumberFormat {
    General,
    Number,
    Currency,
    Percentage,
    Date,
    Text
};

enum class HAlign { General, Left, Center, Right };
enum class VAlign { Top, Middle, Bottom };

struct CellBorders {
    bool top = false;
    bool bottom = false;
    bool left = false;
    bool right = false;
    QColor color{QStringLiteral("#000000")};
    int width = 1; // 1 = thin, 2 = thick
    bool any() const { return top || bottom || left || right; }
    bool operator==(const CellBorders &o) const = default;
};

struct CellFormat {
    QString fontFamily;
    int fontSize = 10; // points
    bool bold = false;
    bool italic = false;
    bool underline = false;
    bool strikethrough = false;
    QColor textColor;       // invalid = default theme text
    QColor bgColor;         // invalid = default transparent
    HAlign hAlign = HAlign::General;
    VAlign vAlign = VAlign::Middle;
    bool wrapText = false;
    NumberFormat numFormat = NumberFormat::General;
    int decimals = 2;
    bool useThousands = true;
    QString currencySymbol = QStringLiteral("₫");
    CellBorders borders;

    bool isDefault() const {
        return fontFamily.isEmpty() && fontSize == 10 && !bold && !italic && !underline && !strikethrough &&
               !textColor.isValid() && !bgColor.isValid() && hAlign == HAlign::General && vAlign == VAlign::Middle &&
               !wrapText && numFormat == NumberFormat::General && decimals == 2 && useThousands && !borders.any();
    }
};

struct CellPos {
    int row = 0;
    int col = 0;
    bool operator==(const CellPos &o) const = default;
};

inline size_t qHash(const CellPos &p, size_t seed = 0) {
    return ::qHash(p.row, seed) ^ (::qHash(p.col, seed) << 1);
}

struct CellRange {
    int r1 = 0, c1 = 0;
    int r2 = 0, c2 = 0;
    CellRange normalized() const {
        return {std::min(r1, r2), std::min(c1, c2), std::max(r1, r2), std::max(c1, c2)};
    }
    bool contains(int r, int c) const {
        const auto n = normalized();
        return r >= n.r1 && r <= n.r2 && c >= n.c1 && c <= n.c2;
    }
    bool intersects(const CellRange &other) const {
        const auto a = normalized();
        const auto b = other.normalized();
        return !(a.r2 < b.r1 || b.r2 < a.r1 || a.c2 < b.c1 || b.c2 < a.c1);
    }
    bool operator==(const CellRange &o) const = default;
};

struct Cell {
    QString raw;            // Raw user text or formula starting with '='
    QVariant value;         // Computed value (double, QString, bool, or invalid)
    QString error;          // e.g. "#DIV/0!", empty if ok
    QString comment;        // Optional cell note/comment
    CellFormat format;

    bool isFormula() const { return raw.startsWith(QLatin1Char('=')); }
    bool isEmpty() const { return raw.isEmpty() && comment.isEmpty() && format.isDefault(); }
};

struct SheetPageSettings {
    QString paperSize = QStringLiteral("A4"); // A4, A3, Letter, Legal
    bool landscape = false;
    int marginMm = 12;
    bool showGridlinesOnPrint = true;
};

struct Sheet {
    QString name;
    QHash<CellPos, Cell> cells;
    QList<CellRange> merges;
    QMap<int, int> colWidths;
    QMap<int, int> rowHeights;
    int rowCount = kDefaultRows;
    int colCount = kDefaultCols;
    int freezeRows = 0;
    int freezeCols = 0;
    bool showGridlines = true;
    bool showHeadings = true;
    QColor tabColor;
    SheetPageSettings pageSettings;

    Cell *findCell(int r, int c) {
        auto it = cells.find({r, c});
        return it == cells.end() ? nullptr : &it.value();
    }
    const Cell *findCell(int r, int c) const {
        auto it = cells.constFind({r, c});
        return it == cells.cend() ? nullptr : &it.value();
    }
    Cell &ensureCell(int r, int c) { return cells[{r, c}]; }
    void pruneCell(int r, int c) {
        auto it = cells.find({r, c});
        if (it != cells.end() && it->isEmpty()) cells.erase(it);
    }
};

// Address conversion helpers
QString colToName(int col);
int nameToCol(const QString &name);
QString cellAddress(int row, int col, bool absRow = false, bool absCol = false);
bool parseAddress(const QString &addr, int &row, int &col);
QString rangeAddress(const CellRange &range);
bool parseRange(const QString &text, CellRange &range);

// Formatting a computed cell value for display
QString formatCellValue(const Cell &cell);
// Parse raw input (number, bool, date, text) into QVariant
QVariant parseLiteralValue(const QString &raw);

} // namespace Simhi::Excel
