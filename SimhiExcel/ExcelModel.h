#pragma once
#include "SimhiExcel/ExcelTypes.h"
#include <QAbstractTableModel>
#include <QList>
#include <QStyledItemDelegate>

class ExcelTableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    explicit ExcelTableModel(QList<Simhi::Excel::Sheet> *sheets, QObject *parent = nullptr);

    void setActiveSheet(int index);
    int activeSheetIndex() const { return activeSheet_; }
    Simhi::Excel::Sheet *activeSheet() const;

    void setShowFormulas(bool on);
    bool showFormulas() const { return showFormulas_; }
    void setDarkMode(bool on);
    bool darkMode() const { return darkMode_; }

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

    void refreshAll();
    void refreshRange(const Simhi::Excel::CellRange &range);
    void notifyCellChanged(int r, int c);

signals:
    void cellEdited(int row, int col, const QString &oldRaw, const QString &newRaw);
    void sheetMutated();

private:
    QList<Simhi::Excel::Sheet> *sheets_ = nullptr;
    int activeSheet_ = 0;
    bool showFormulas_ = false;
    bool darkMode_ = false;
};

class ExcelItemDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit ExcelItemDelegate(ExcelTableModel *model, QObject *parent = nullptr);
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
private:
    ExcelTableModel *model_ = nullptr;
};
