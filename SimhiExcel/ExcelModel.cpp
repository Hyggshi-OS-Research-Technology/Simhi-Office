#include "SimhiExcel/ExcelModel.h"
#include "SimhiExcel/ExcelFormula.h"
#include <QFont>
#include <QPainter>
#include <QPen>
#include <QPolygonF>

using namespace Simhi::Excel;

ExcelTableModel::ExcelTableModel(QList<Sheet> *sheets, QObject *parent)
    : QAbstractTableModel(parent), sheets_(sheets) {}

Sheet *ExcelTableModel::activeSheet() const {
    if (!sheets_ || activeSheet_ < 0 || activeSheet_ >= sheets_->size()) return nullptr;
    return &(*sheets_)[activeSheet_];
}

void ExcelTableModel::setActiveSheet(int index) {
    if (!sheets_ || index < 0 || index >= sheets_->size()) return;
    beginResetModel();
    activeSheet_ = index;
    endResetModel();
}

void ExcelTableModel::setShowFormulas(bool on) {
    if (showFormulas_ == on) return;
    showFormulas_ = on;
    refreshAll();
}

void ExcelTableModel::setDarkMode(bool on) {
    if (darkMode_ == on) return;
    darkMode_ = on;
    refreshAll();
}

int ExcelTableModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) return 0;
    const Sheet *s = activeSheet();
    return s ? s->rowCount : kDefaultRows;
}

int ExcelTableModel::columnCount(const QModelIndex &parent) const {
    if (parent.isValid()) return 0;
    const Sheet *s = activeSheet();
    return s ? s->colCount : kDefaultCols;
}

QVariant ExcelTableModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid()) return {};
    const Sheet *s = activeSheet();
    if (!s) return {};
    const Cell *cell = s->findCell(index.row(), index.column());

    if (role == Qt::DisplayRole) {
        if (!cell) return {};
        if (showFormulas_ && cell->isFormula()) return cell->raw;
        return formatCellValue(*cell);
    }
    if (role == Qt::EditRole) {
        return cell ? cell->raw : QString();
    }
    if (role == Qt::ToolTipRole) {
        if (!cell) return {};
        if (!cell->comment.isEmpty()) return cell->comment;
        if (!cell->error.isEmpty()) return QStringLiteral("Lỗi: ") + cell->error;
        return {};
    }
    if (role == Qt::FontRole) {
        if (!cell) return {};
        const auto &f = cell->format;
        QFont font;
        if (!f.fontFamily.isEmpty()) font.setFamily(f.fontFamily);
        font.setPointSize(f.fontSize);
        font.setBold(f.bold);
        font.setItalic(f.italic);
        font.setUnderline(f.underline);
        font.setStrikeOut(f.strikethrough);
        return font;
    }
    if (role == Qt::BackgroundRole) {
        if (cell && cell->format.bgColor.isValid()) return cell->format.bgColor;
        return {};
    }
    if (role == Qt::ForegroundRole) {
        if (cell) {
            if (!cell->error.isEmpty()) return QColor(QStringLiteral("#c4314b"));
            if (cell->format.textColor.isValid()) return cell->format.textColor;
        }
        return darkMode_ ? QColor(QStringLiteral("#e6e6e6")) : QColor(QStringLiteral("#1f1f1f"));
    }
    if (role == Qt::TextAlignmentRole) {
        Qt::Alignment h = Qt::AlignLeft;
        Qt::Alignment v = Qt::AlignVCenter;
        if (cell) {
            const auto &f = cell->format;
            if (f.hAlign == HAlign::Left) h = Qt::AlignLeft;
            else if (f.hAlign == HAlign::Center) h = Qt::AlignHCenter;
            else if (f.hAlign == HAlign::Right) h = Qt::AlignRight;
            else {
                // General: numbers right-aligned, booleans/errors centered, text left-aligned
                const auto vt = cell->value.metaType().id();
                if (!cell->error.isEmpty() || vt == QMetaType::Bool) h = Qt::AlignHCenter;
                else if (vt == QMetaType::Double || vt == QMetaType::Int) h = Qt::AlignRight;
                else h = Qt::AlignLeft;
            }
            if (f.vAlign == VAlign::Top) v = Qt::AlignTop;
            else if (f.vAlign == VAlign::Bottom) v = Qt::AlignBottom;
            else v = Qt::AlignVCenter;
        }
        return int(h | v);
    }
    return {};
}

bool ExcelTableModel::setData(const QModelIndex &index, const QVariant &value, int role) {
    if (!index.isValid() || role != Qt::EditRole) return false;
    Sheet *s = activeSheet();
    if (!s) return false;
    const QString newRaw = value.toString();
    const Cell *existing = s->findCell(index.row(), index.column());
    const QString oldRaw = existing ? existing->raw : QString();
    if (oldRaw == newRaw) return false;
    emit cellEdited(index.row(), index.column(), oldRaw, newRaw);
    return true;
}

QVariant ExcelTableModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (role == Qt::DisplayRole) {
        if (orientation == Qt::Horizontal) return colToName(section);
        return section + 1;
    }
    if (role == Qt::TextAlignmentRole) {
        return int(Qt::AlignCenter);
    }
    return {};
}

Qt::ItemFlags ExcelTableModel::flags(const QModelIndex &index) const {
    if (!index.isValid()) return Qt::NoItemFlags;
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable;
}

void ExcelTableModel::refreshAll() {
    beginResetModel();
    endResetModel();
}

void ExcelTableModel::refreshRange(const CellRange &range) {
    const auto n = range.normalized();
    emit dataChanged(index(n.r1, n.c1), index(n.r2, n.c2));
}

void ExcelTableModel::notifyCellChanged(int r, int c) {
    const auto idx = index(r, c);
    emit dataChanged(idx, idx);
}

ExcelItemDelegate::ExcelItemDelegate(ExcelTableModel *model, QObject *parent)
    : QStyledItemDelegate(parent), model_(model) {}

void ExcelItemDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const {
    const Sheet *s = model_ ? model_->activeSheet() : nullptr;
    const Cell *cell = s ? s->findCell(index.row(), index.column()) : nullptr;

    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);

    // Draw background (custom fill or default)
    painter->save();
    if (cell && cell->format.bgColor.isValid()) {
        painter->fillRect(opt.rect, cell->format.bgColor);
    } else {
        painter->fillRect(opt.rect, model_ && model_->darkMode() ? QColor("#1f2328") : QColor("#ffffff"));
    }

    // Selection overlay (soft Excel green tint)
    if (opt.state & QStyle::State_Selected) {
        QColor sel = model_ && model_->darkMode() ? QColor(33, 115, 70, 95) : QColor(33, 115, 70, 32);
        painter->fillRect(opt.rect, sel);
    }

    // Text
    const QString text = opt.text;
    if (!text.isEmpty()) {
        QFont font = opt.font;
        painter->setFont(font);
        QColor textColor = index.data(Qt::ForegroundRole).value<QColor>();
        painter->setPen(textColor);
        const int align = index.data(Qt::TextAlignmentRole).toInt();
        int flags = align;
        if (cell && cell->format.wrapText) flags |= Qt::TextWordWrap;
        painter->drawText(opt.rect.adjusted(4, 1, -4, -1), flags, text);
    }

    // Cell borders
    if (cell && cell->format.borders.any()) {
        const auto &b = cell->format.borders;
        const QColor bc = b.color.isValid() ? b.color : QColor(Qt::black);
        painter->setPen(QPen(bc, b.width));
        const QRect r = opt.rect;
        if (b.top)    painter->drawLine(r.topLeft(), r.topRight());
        if (b.bottom) painter->drawLine(r.bottomLeft(), r.bottomRight());
        if (b.left)   painter->drawLine(r.topLeft(), r.bottomLeft());
        if (b.right)  painter->drawLine(r.topRight(), r.bottomRight());
    }

    // Comment triangle indicator (top-right corner, red like MS Excel)
    if (cell && !cell->comment.isEmpty()) {
        const QRect r = opt.rect;
        QPolygonF tri;
        tri << QPointF(r.right() - 6, r.top())
            << QPointF(r.right() + 1, r.top())
            << QPointF(r.right() + 1, r.top() + 7);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(QStringLiteral("#c4314b")));
        painter->drawPolygon(tri);
    }

    // Active focus cell outline (crisp Excel green 2px border)
    if (opt.state & QStyle::State_HasFocus) {
        painter->setPen(QPen(QColor(model_ && model_->darkMode() ? "#4cc38a" : "#217346"), 2));
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(opt.rect.adjusted(1, 1, -1, -1));
    }

    painter->restore();
}
