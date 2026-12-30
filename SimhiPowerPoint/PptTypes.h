#pragma once
#include <QColor>
#include <QImage>
#include <QList>
#include <QRectF>
#include <QString>

namespace Simhi::Ppt {

enum class SlideLayout {
    TitleSlide,
    TitleAndContent,
    TwoColumn,
    SectionHeader,
    Blank
};

enum class TransitionType {
    None,
    Fade,
    SlideLeft,
    Zoom
};

enum class AnimationType {
    None,
    FadeIn,
    FlyIn,
    Zoom
};

enum class ChartKind {
    Bar,
    Line,
    Pie,
    Area
};

enum class ElementKind {
    TextBox,
    Rect,
    RoundedRect,
    Ellipse,
    Triangle,
    Arrow,
    Line,
    Table,
    Chart,
    Image
};

struct SlideElement {
    ElementKind kind = ElementKind::TextBox;
    // Normalized coordinates in [0.0, 1.0] relative to slide width/height
    QRectF rect{0.1, 0.1, 0.35, 0.2};
    QString text;
    QString altText; // Accessibility alt text
    QString fontFamily = QStringLiteral("Noto Sans");
    int fontSize = 20; // logical points at 960x540
    bool bold = false;
    bool italic = false;
    bool underline = false;
    QColor textColor{QStringLiteral("#1f2937")};
    QColor fillColor{Qt::transparent};
    QColor strokeColor{Qt::transparent};
    int strokeWidth = 2;
    Qt::Alignment align = Qt::AlignLeft | Qt::AlignTop;
    AnimationType animation = AnimationType::None;
    int animDelayMs = 0;
    int animDurationMs = 500;
    int tableRows = 3;
    int tableCols = 3;
    ChartKind chartKind = ChartKind::Bar;
    QImage image; // used when kind == Image
};

struct SlideTheme {
    QString id;
    QString name;
    QColor background;
    QColor titleColor;
    QColor bodyColor;
    QColor accent;
};

struct Slide {
    SlideLayout layout = SlideLayout::TitleAndContent;
    QColor customBg; // invalid = use presentation theme
    bool useGradientBg = false;
    TransitionType transition = TransitionType::None;
    int transitionDurationMs = 450;
    QString notes;
    QStringList comments;
    QList<SlideElement> elements;

    QString summaryTitle() const {
        for (const auto &el : elements) {
            if (el.kind == ElementKind::TextBox) {
                const QString first = el.text.section(QLatin1Char('\n'), 0, 0).trimmed();
                if (!first.isEmpty()) return first.left(48);
            }
        }
        return {};
    }
};

struct Presentation {
    QString themeId = QStringLiteral("office-light");
    bool widescreen = true; // true = 16:9 (960x540), false = 4:3 (800x600)
    QList<Slide> slides;

    QSizeF logicalSize() const {
        return widescreen ? QSizeF(960, 540) : QSizeF(800, 600);
    }
};

const QList<SlideTheme> &builtinThemes();
SlideTheme findTheme(const QString &id);
Slide makeSlideWithLayout(SlideLayout layout, const SlideTheme &theme);

} // namespace Simhi::Ppt
