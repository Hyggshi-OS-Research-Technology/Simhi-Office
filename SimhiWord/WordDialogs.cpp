#include "SimhiWord/WordDialogs.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextFragment>
#include <QTextTable>
#include <QVBoxLayout>

namespace Simhi::Word {

void showFindReplaceDialog(QWidget *parent, QTextEdit *editor) {
    QDialog dialog(parent);
    dialog.setObjectName("findReplaceDialog");
    dialog.setWindowTitle(QObject::tr("Tìm và thay thế"));

    auto layout = new QVBoxLayout(&dialog);
    auto form = new QFormLayout;
    auto query = new QLineEdit(&dialog);
    query->setObjectName("findQuery");
    auto replacement = new QLineEdit(&dialog);
    replacement->setObjectName("replaceText");
    form->addRow(QObject::tr("Tìm:"), query);
    form->addRow(QObject::tr("Thay bằng:"), replacement);
    layout->addLayout(form);

    auto optionsRow = new QHBoxLayout;
    auto matchCase = new QCheckBox(QObject::tr("Phân biệt hoa/thường"), &dialog);
    matchCase->setObjectName("findMatchCase");
    auto wholeWord = new QCheckBox(QObject::tr("Nguyên từ"), &dialog);
    wholeWord->setObjectName("findWholeWord");
    optionsRow->addWidget(matchCase);
    optionsRow->addWidget(wholeWord);
    optionsRow->addStretch();
    layout->addLayout(optionsRow);

    auto message = new QLabel(&dialog);
    layout->addWidget(message);

    auto buttons = new QHBoxLayout;
    auto next = new QPushButton(QObject::tr("Tìm tiếp"), &dialog);
    auto replace = new QPushButton(QObject::tr("Thay"), &dialog);
    auto all = new QPushButton(QObject::tr("Thay tất cả"), &dialog);
    all->setObjectName("replaceAll");
    auto close = new QPushButton(QObject::tr("Đóng"), &dialog);
    buttons->addWidget(next);
    buttons->addWidget(replace);
    buttons->addWidget(all);
    buttons->addWidget(close);
    layout->addLayout(buttons);

    auto buildFlags = [matchCase, wholeWord]() {
        QTextDocument::FindFlags flags;
        if (matchCase->isChecked()) flags |= QTextDocument::FindCaseSensitively;
        if (wholeWord->isChecked()) flags |= QTextDocument::FindWholeWords;
        return flags;
    };

    const auto findNext = [editor, query, message, buildFlags] {
        const QString text = query->text();
        if (text.isEmpty()) {
            message->setText(QObject::tr("Nhập nội dung cần tìm."));
            return;
        }
        const auto flags = buildFlags();
        if (!editor->find(text, flags)) {
            auto c = editor->textCursor();
            c.movePosition(QTextCursor::Start);
            editor->setTextCursor(c);
            if (!editor->find(text, flags)) {
                message->setText(QObject::tr("Không tìm thấy."));
                return;
            }
        }
        message->setText(QObject::tr("Đã tìm thấy."));
    };

    QObject::connect(next, &QPushButton::clicked, &dialog, findNext);
    QObject::connect(replace, &QPushButton::clicked, &dialog, [editor, query, replacement, matchCase, findNext] {
        if (query->text().isEmpty()) {
            findNext();
            return;
        }
        auto cursor = editor->textCursor();
        const Qt::CaseSensitivity cs = matchCase->isChecked() ? Qt::CaseSensitive : Qt::CaseInsensitive;
        if (cursor.hasSelection() && cursor.selectedText().compare(query->text(), cs) == 0) {
            cursor.insertText(replacement->text());
            editor->setTextCursor(cursor);
        }
        findNext();
    });
    QObject::connect(all, &QPushButton::clicked, &dialog, [editor, query, replacement, message, buildFlags] {
        const QString text = query->text();
        if (text.isEmpty()) {
            message->setText(QObject::tr("Nhập nội dung cần tìm."));
            return;
        }
        const auto flags = buildFlags();
        QTextCursor transaction(editor->document());
        transaction.beginEditBlock();
        QTextCursor position(editor->document());
        int count = 0;
        while (true) {
            QTextCursor found = editor->document()->find(text, position, flags);
            if (found.isNull()) break;
            found.insertText(replacement->text());
            position = found;
            ++count;
        }
        transaction.endEditBlock();
        message->setText(QObject::tr("Đã thay %1 kết quả.").arg(count));
    });
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}

bool showPageSetupDialog(QWidget *parent, PageSetup &setup) {
    QDialog dialog(parent);
    dialog.setObjectName("pageSetupDialog");
    dialog.setWindowTitle(QObject::tr("Thiết lập trang"));

    auto layout = new QVBoxLayout(&dialog);
    auto form = new QFormLayout;

    auto sizeCombo = new QComboBox(&dialog);
    sizeCombo->addItem(QObject::tr("A4 (210 × 297 mm)"), static_cast<int>(QPageSize::A4));
    sizeCombo->addItem(QObject::tr("Letter (216 × 279 mm)"), static_cast<int>(QPageSize::Letter));
    sizeCombo->addItem(QObject::tr("A5 (148 × 210 mm)"), static_cast<int>(QPageSize::A5));
    const int sizeIdx = sizeCombo->findData(static_cast<int>(setup.pageSize));
    if (sizeIdx >= 0) sizeCombo->setCurrentIndex(sizeIdx);

    auto orientCombo = new QComboBox(&dialog);
    orientCombo->addItem(QObject::tr("Dọc (Portrait)"), static_cast<int>(QPageLayout::Portrait));
    orientCombo->addItem(QObject::tr("Ngang (Landscape)"), static_cast<int>(QPageLayout::Landscape));
    const int orientIdx = orientCombo->findData(static_cast<int>(setup.orientation));
    if (orientIdx >= 0) orientCombo->setCurrentIndex(orientIdx);

    auto makeMarginSpin = [&dialog](double val) {
        auto spin = new QDoubleSpinBox(&dialog);
        spin->setRange(5.0, 80.0);
        spin->setDecimals(1);
        spin->setSuffix(QObject::tr(" mm"));
        spin->setValue(val);
        return spin;
    };
    auto topSpin = makeMarginSpin(setup.marginTopMm);
    auto bottomSpin = makeMarginSpin(setup.marginBottomMm);
    auto leftSpin = makeMarginSpin(setup.marginLeftMm);
    auto rightSpin = makeMarginSpin(setup.marginRightMm);

    form->addRow(QObject::tr("Khổ giấy:"), sizeCombo);
    form->addRow(QObject::tr("Hướng giấy:"), orientCombo);
    form->addRow(QObject::tr("Lề trên:"), topSpin);
    form->addRow(QObject::tr("Lề dưới:"), bottomSpin);
    form->addRow(QObject::tr("Lề trái:"), leftSpin);
    form->addRow(QObject::tr("Lề phải:"), rightSpin);
    layout->addLayout(form);

    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    if (dialog.exec() != QDialog::Accepted) return false;
    setup.pageSize = static_cast<QPageSize::PageSizeId>(sizeCombo->currentData().toInt());
    setup.orientation = static_cast<QPageLayout::Orientation>(orientCombo->currentData().toInt());
    setup.marginTopMm = topSpin->value();
    setup.marginBottomMm = bottomSpin->value();
    setup.marginLeftMm = leftSpin->value();
    setup.marginRightMm = rightSpin->value();
    return true;
}

void showDocumentStatsDialog(QWidget *parent, const QTextDocument *doc) {
    QDialog dialog(parent);
    dialog.setObjectName("documentStatsDialog");
    dialog.setWindowTitle(QObject::tr("Thống kê tài liệu"));

    const QString text = doc ? doc->toPlainText() : QString();
    auto matches = QRegularExpression(QStringLiteral("[\\p{L}\\p{N}]+(?:['’][\\p{L}\\p{N}]+)*"),
                                      QRegularExpression::UseUnicodePropertiesOption)
                       .globalMatch(text);
    int words = 0;
    while (matches.hasNext()) {
        matches.next();
        ++words;
    }
    const int charsWithSpaces = text.size();
    QString noSpaces = text;
    noSpaces.remove(QRegularExpression(QStringLiteral("\\s+")));
    const int charsNoSpaces = noSpaces.size();
    const int paragraphs = doc ? doc->blockCount() : 0;
    const int lines = doc ? qMax(1, doc->lineCount()) : 0;

    int images = 0;
    QSet<QTextTable *> tables;
    if (doc) {
        for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
            QTextCursor c(block);
            if (auto *t = c.currentTable()) tables.insert(t);
            for (auto it = block.begin(); !it.atEnd(); ++it) {
                if (it.fragment().isValid() && it.fragment().charFormat().isImageFormat()) ++images;
            }
        }
    }
    const int readMinutes = qMax(1, (words + 199) / 200);

    auto layout = new QVBoxLayout(&dialog);
    auto form = new QFormLayout;
    form->addRow(QObject::tr("Số từ:"), new QLabel(QString::number(words), &dialog));
    form->addRow(QObject::tr("Ký tự (có khoảng trắng):"), new QLabel(QString::number(charsWithSpaces), &dialog));
    form->addRow(QObject::tr("Ký tự (không khoảng trắng):"), new QLabel(QString::number(charsNoSpaces), &dialog));
    form->addRow(QObject::tr("Đoạn văn:"), new QLabel(QString::number(paragraphs), &dialog));
    form->addRow(QObject::tr("Dòng:"), new QLabel(QString::number(lines), &dialog));
    form->addRow(QObject::tr("Bảng:"), new QLabel(QString::number(tables.size()), &dialog));
    form->addRow(QObject::tr("Hình ảnh:"), new QLabel(QString::number(images), &dialog));
    form->addRow(QObject::tr("Thời gian đọc ước tính:"), new QLabel(QObject::tr("~%1 phút").arg(words == 0 ? 0 : readMinutes), &dialog));
    layout->addLayout(form);

    auto close = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    QObject::connect(close, &QDialogButtonBox::rejected, &dialog, &QDialog::accept);
    layout->addWidget(close);
    dialog.exec();
}

void showSpecialCharDialog(QWidget *parent, QTextEdit *editor) {
    QDialog dialog(parent);
    dialog.setObjectName("specialCharDialog");
    dialog.setWindowTitle(QObject::tr("Chèn ký tự đặc biệt"));

    static const QStringList symbols = {
        QStringLiteral("©"), QStringLiteral("®"), QStringLiteral("™"), QStringLiteral("§"),
        QStringLiteral("¶"), QStringLiteral("•"), QStringLiteral("–"), QStringLiteral("—"),
        QStringLiteral("±"), QStringLiteral("×"), QStringLiteral("÷"), QStringLiteral("≈"),
        QStringLiteral("≠"), QStringLiteral("≤"), QStringLiteral("≥"), QStringLiteral("°"),
        QStringLiteral("€"), QStringLiteral("£"), QStringLiteral("¥"), QStringLiteral("₫"),
        QStringLiteral("→"), QStringLiteral("←"), QStringLiteral("↑"), QStringLiteral("↓"),
        QStringLiteral("✓"), QStringLiteral("✕"), QStringLiteral("★"), QStringLiteral("☆")
    };

    auto layout = new QVBoxLayout(&dialog);
    auto grid = new QGridLayout;
    const int cols = 7;
    for (int i = 0; i < symbols.size(); ++i) {
        const QString sym = symbols.at(i);
        auto btn = new QPushButton(sym, &dialog);
        btn->setFixedSize(40, 40);
        QObject::connect(btn, &QPushButton::clicked, &dialog, [editor, sym, &dialog] {
            editor->textCursor().insertText(sym);
            editor->setFocus();
            dialog.accept();
        });
        grid->addWidget(btn, i / cols, i % cols);
    }
    layout->addLayout(grid);

    auto close = new QDialogButtonBox(QDialogButtonBox::Cancel, &dialog);
    QObject::connect(close, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(close);
    dialog.exec();
}

} // namespace Simhi::Word
