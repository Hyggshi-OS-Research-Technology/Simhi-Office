#include "SimhiPowerPoint/PptDocument.h"
#include "SimhiPowerPoint/PptTypes.h"
#include "SimhiPowerPoint/SlideWindow.h"
#include <QtTest/QtTest>

using namespace Simhi::Ppt;

class PptTests : public QObject {
    Q_OBJECT
private slots:
    void roundTripV2() {
        Presentation pres;
        pres.themeId = QStringLiteral("dark-slate");
        pres.widescreen = true;
        Slide s1 = makeSlideWithLayout(SlideLayout::TitleSlide, findTheme(pres.themeId));
        s1.notes = QStringLiteral("Lời mở đầu");
        s1.transition = TransitionType::Fade;
        pres.slides.append(s1);
        pres.slides.append(makeSlideWithLayout(SlideLayout::TwoColumn, findTheme(pres.themeId)));

        QByteArray data;
        QString err;
        QVERIFY(encodePresentation(pres, data, err));

        Presentation loaded;
        QVERIFY(decodePresentation(data, loaded, err));
        QCOMPARE(loaded.themeId, QStringLiteral("dark-slate"));
        QCOMPARE(loaded.slides.size(), 2);
        QCOMPARE(loaded.slides[0].notes, QStringLiteral("Lời mở đầu"));
        QCOMPARE(loaded.slides[0].transition, TransitionType::Fade);
        QVERIFY(loaded.slides[1].elements.size() >= 3);
    }

    void backwardCompatV1() {
        const QByteArray v1 = R"({"format":"simhi-slides","version":1,"slides":["Tiêu đề cũ\nNội dung dòng 2"]})";
        Presentation loaded;
        QString err;
        QVERIFY(decodePresentation(v1, loaded, err));
        QCOMPARE(loaded.slides.size(), 1);
        QCOMPARE(loaded.slides[0].elements[0].text, QStringLiteral("Tiêu đề cũ"));
        QCOMPARE(loaded.slides[0].elements[1].text, QStringLiteral("Nội dung dòng 2"));
    }

    void exportPptxSmoke() {
        Presentation pres;
        pres.slides.append(makeSlideWithLayout(SlideLayout::TitleAndContent, findTheme(pres.themeId)));
        QByteArray pptx, odp;
        QString err;
        QVERIFY(exportPptx(pres, pptx, err));
        QVERIFY(pptx.size() > 100);
        QVERIFY(pptx.startsWith("PK"));

        QVERIFY(exportOdp(pres, odp, err));
        QVERIFY(odp.size() > 100);
        QVERIFY(odp.startsWith("PK"));
    }

    void windowSmokeTest() {
        SlideWindow win([](const QString &) {});
        QCOMPARE(win.slideCount(), 1);
        win.addSlideWithLayout(SlideLayout::TitleAndContent);
        QCOMPARE(win.slideCount(), 2);
        QCOMPARE(win.currentSlideIndex(), 1);
    }
};

QTEST_MAIN(PptTests)
#include "PptTests.moc"
