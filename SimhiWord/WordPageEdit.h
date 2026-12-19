#pragma once
#include <QColor>
#include <QImage>
#include <QTextEdit>

// A QTextEdit that lays its document out on real pages, like Word's Print Layout: the document
// is paginated at the page height (honouring page-break paragraphs), the top/bottom page margins
// are applied on every page, and the pages are drawn separated by a grey gap with header, footer
// and page number. Zoom is real: the layout runs at `baseDpi * zoom`, so fonts, margins, images
// and tables all scale together and the pagination never changes with the zoom level.
class WordPageEdit : public QTextEdit {
public:
    struct Geometry {
        double pageWidth = 794, pageHeight = 1123;       // pixels at 100%
        double top = 96, bottom = 96, left = 96, right = 96; // margins, pixels at 100%
        double zoom = 1.0;
        double baseDpi = 96.0;
    };
    explicit WordPageEdit(QWidget *parent = nullptr);
    ~WordPageEdit() override;
    void setPageGeometry(const Geometry &geometry);
    void setDecor(const QString &header, const QString &footer, bool pageNumbers);
    void setColors(const QColor &desk, const QColor &edge, const QColor &ink);
    int pages() const;                // pages the text occupies (at least 1)
    double pageHeightPx() const;      // height of one page on screen
    double pageWidthPx() const;
protected:
    void resizeEvent(QResizeEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
private:
    void applyLayout();
    Geometry g_;
    QImage dpiDevice_{1, 1, QImage::Format_ARGB32};
    QString header_, footer_;
    bool pageNumbers_ = true, applying_ = false;
    QColor desk_{0xe6, 0xe6, 0xe6}, edge_{0xc8, 0xc6, 0xc4}, ink_{0x6b, 0x6b, 0x6b};
};
