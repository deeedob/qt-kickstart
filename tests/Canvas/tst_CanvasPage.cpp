#include <Canvas/CanvasStore.hpp>

#include <QtCore/QCoreApplication>
#include <QtGui/QFont>
#include <QtGui/QFontDatabase>
#include <QtGui/QGuiApplication>
#include <QtGui/QNativeGestureEvent>
#include <QtGui/QPointingDevice>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickView>
#include <QtTest/QTest>

#include <memory>
#include <optional>

using namespace Qt::StringLiterals;
using App::Canvas::CanvasStore;

// Drives CanvasPage with trackpad pinches the way macOS delivers them: as native gestures.
class tst_CanvasPage : public QObject
{
    Q_OBJECT

private:
    struct Page
    {
        CanvasStore store;
        QQuickView view;
        QQuickItem *root = nullptr;
        QQuickItem *viewport = nullptr;
        QQuickItem *paper = nullptr;

        [[nodiscard]] double zoom() const { return root->property("zoom").toDouble(); }
        [[nodiscard]] QPointF scroll() const
        {
            return { viewport->property("contentX").toDouble(),
                viewport->property("contentY").toDouble() };
        }
        // The paper coordinate under a point of the viewport.
        [[nodiscard]] QPointF paperAt(QPointF position) const
        {
            return viewport->mapToItem(paper, position);
        }
    };

    static qsizetype descendants(QQuickItem *item)
    {
        qsizetype count = 0;
        QList<QQuickItem *> pending = item->childItems();
        while (!pending.isEmpty()) {
            ++count;
            pending.append(pending.takeLast()->childItems());
        }
        return count;
    }

    std::unique_ptr<QPointingDevice> m_touchpad{
        QTest::createTouchDevice(QInputDevice::DeviceType::TouchPad)
    };
    ulong m_timestamp = 0;

    static bool load(Page &page)
    {
        page.view.setResizeMode(QQuickView::SizeRootObjectToView);
        page.view.setInitialProperties({
            { u"store"_s, QVariant::fromValue(&page.store) }
        });
        page.view.loadFromModule("App.Canvas", "CanvasPage");
        page.view.resize(800, 600);
        page.view.show();
        if (!QTest::qWaitForWindowExposed(&page.view))
            return false;
        page.root = page.view.rootObject();
        for (auto *item : page.root->findChildren<QQuickItem *>())
            if (item->inherits("QQuickFlickable"))
                page.viewport = item;
        page.paper = page.root->findChild<QQuickItem *>(u"paper"_s);
        return page.viewport != nullptr && page.paper != nullptr;
    }

    void gesture(Page &page, Qt::NativeGestureType type, QPointF inViewport, double value = 0)
    {
        const auto inWindow = page.viewport->mapToScene(inViewport);
        const auto global = page.view.mapToGlobal(inWindow);
        QNativeGestureEvent event(type, m_touchpad.get(), 2, inWindow, inWindow, global, value, {});
        event.setTimestamp(m_timestamp++);
        QCoreApplication::sendEvent(&page.view, &event);
    }

    // Checks after every step that the view stays on the paper and, when anchored, that the
    // paper under the fingers stays put. Together that is what makes a pinch feel smooth.
    void pinch(Page &page, QPointF at, double perStep, int steps, bool anchored)
    {
        const auto start = page.paperAt(at);
        gesture(page, Qt::BeginNativeGesture, at);
        for (int step = 0; step < steps; ++step) {
            const auto before = page.paperAt(at);
            gesture(page, Qt::ZoomNativeGesture, at, perStep);
            const auto scroll = page.scroll();
            QVERIFY2(scroll.x() >= 0 && scroll.y() >= 0,
                qPrintable(u"step %1 scrolled off the paper to (%2, %3)"_s.arg(step)
                        .arg(scroll.x())
                        .arg(scroll.y())));
            const double moved = QLineF(before, page.paperAt(at)).length() * page.zoom();
            QVERIFY2(!anchored || moved < 1.0,
                qPrintable(u"step %1 moved the paper under the fingers by %2 pixels"_s.arg(step)
                        .arg(moved)));
        }
        gesture(page, Qt::EndNativeGesture, at);
        const double drift = QLineF(start, page.paperAt(at)).length() * page.zoom();
        QVERIFY2(!anchored || drift < 3.0,
            qPrintable(u"the pinch moved the paper under the fingers by %1 pixels"_s.arg(drift)));
    }

private Q_SLOTS:
    void initTestCase()
    {
        const int fontId = QFontDatabase::addApplicationFont(
            u":/qt/qml/App/Controls/fonts/InterVariable.ttf"_s);
        QVERIFY(fontId >= 0);
        QGuiApplication::setFont(
            QFont(QFontDatabase::applicationFontFamilies(fontId).constFirst()));
    }

    void init() { QTest::failOnWarning(); }

    void canvasSettingsMaintainAspectRatio()
    {
        Page page;
        QVERIFY(load(page));
        auto *settings = page.root->findChild<QQuickItem *>(u"paperSettingsButton"_s);
        QVERIFY(settings);
        const QPointF settingsCenter(settings->width() / 2, settings->height() / 2);
        const QPoint settingsPoint = settings->mapToScene(settingsCenter).toPoint();
        QTest::mouseClick(&page.view, Qt::LeftButton, Qt::NoModifier, settingsPoint);
        auto *width = page.root->findChild<QObject *>(u"pageWidth"_s);
        auto *height = page.root->findChild<QObject *>(u"pageHeight"_s);
        auto *link = page.root->findChild<QQuickItem *>(u"aspectLink"_s);
        QVERIFY(width);
        QVERIFY(height);
        QVERIFY(link);
        const QPointF linkCenter(link->width() / 2, link->height() / 2);
        const QPoint linkPoint = link->mapToScene(linkCenter).toPoint();
        QTest::mouseClick(&page.view, Qt::LeftButton, Qt::NoModifier, linkPoint);
        QVERIFY(link->property("checked").toBool());
        auto *input = width->property("contentItem").value<QQuickItem *>();
        QVERIFY(input);
        input->forceActiveFocus();
        QTRY_VERIFY(height->property("linkedFocus").toBool());
        QCOMPARE(width->property("displayText").toString(), u"1600"_s);
        QCOMPARE(width->property("suffix").toString(), u"px"_s);
        QVERIFY(QMetaObject::invokeMethod(input, "selectAll"));
        QTest::keyClick(&page.view, Qt::Key_1);
        QTest::keyClick(&page.view, Qt::Key_2);
        QTest::keyClick(&page.view, Qt::Key_0);
        QTest::keyClick(&page.view, Qt::Key_0);
        QTest::keyClick(&page.view, Qt::Key_Return);
        QCOMPARE(page.store.pageWidth(), 1200);
        QCOMPARE(page.store.pageHeight(), 900);
    }

    void canvasFitsOnOpening()
    {
        Page page;
        QVERIFY(load(page));

        QTRY_COMPARE(page.zoom(), page.root->property("fitZoom").toDouble());
        QVERIFY(page.viewport->property("contentWidth").toDouble() <= page.viewport->width());
        QVERIFY(page.viewport->property("contentHeight").toDouble() <= page.viewport->height());
        page.view.resize(1000, 800);
        QTRY_COMPARE(page.root->width(), 1000.0);
        QTRY_COMPARE(page.zoom(), page.root->property("fitZoom").toDouble());
    }

    void paperIsCenteredWhenItFits()
    {
        Page page;
        QVERIFY(load(page));
        QTRY_COMPARE(page.zoom(), page.root->property("fitZoom").toDouble());

        const auto center = page.paper->mapToItem(page.viewport,
            QPointF(page.paper->width() / 2, page.paper->height() / 2));

        QCOMPARE_LT(std::abs(center.x() - (page.viewport->width() / 2)), 1.0);
        QCOMPARE_LT(std::abs(center.y() - (page.viewport->height() / 2)), 1.0);
    }

    // A dense pattern used to be thousands of items, which made opening and zooming slow.
    void thePatternIsNotAnItemPerDot()
    {
        Page page;
        QVERIFY(load(page));
        const auto before = descendants(page.paper);

        page.store.setPattern(8, 2);
        page.store.setBackground(App::Canvas::Background::Dots);
        QCoreApplication::processEvents();

        QCOMPARE_LE(descendants(page.paper), before);
    }

    void strokesUseThePenStyle()
    {
        Page page;
        QVERIFY(load(page));
        QVERIFY(page.root->setProperty("penStyle",
            QVariant::fromValue(App::Canvas::StrokeStyle::Ink)));
        const auto start = page.paper->mapToScene({ 300, 300 }).toPoint();

        QTest::mousePress(&page.view, Qt::LeftButton, Qt::NoModifier, start);
        for (int step = 1; step <= 5; ++step)
            QTest::mouseMove(&page.view, start + QPoint(step * 10, step * 5));
        QTest::mouseRelease(&page.view, Qt::LeftButton, Qt::NoModifier, start + QPoint(50, 25));

        QCOMPARE(page.store.strokeCount(), 1);
        QCOMPARE(page.store.sketch().strokes.front()->style, App::Canvas::StrokeStyle::Ink);
    }

    void zoomControlStaysDiscoverable()
    {
        Page page;
        QVERIFY(load(page));
        auto *button = page.root->findChild<QQuickItem *>(u"zoomButton"_s);
        QVERIFY(button);
        QVERIFY(button->opacity() > 0);
        QVERIFY(button->property("text").toString().endsWith(u'%'));
        QVERIFY(page.root->setProperty("manualZoom", 2.0));
        const QPointF center(button->width() / 2, button->height() / 2);
        QTest::mouseClick(&page.view, Qt::LeftButton, Qt::NoModifier,
            button->mapToScene(center).toPoint());
        QTRY_COMPARE(page.zoom(), page.root->property("fitZoom").toDouble());
    }

    void pinchingInZoomsAroundTheFingers()
    {
        Page page;
        QVERIFY(load(page));

        QVERIFY(page.root->setProperty("manualZoom", 1.0));
        pinch(page, { 300, 200 }, 0.02, 20, true);
        if (QTest::currentTestFailed())
            return;

        QCOMPARE_GT(page.zoom(), 1.3);
    }

    void pinchingOutAtTheEdgeStaysOnThePaper()
    {
        Page page;
        QVERIFY(load(page));
        QVERIFY(page.root->setProperty("manualZoom", 1.0));
        pinch(page, { 300, 200 }, 0.05, 10, true);
        if (QTest::currentTestFailed())
            return;

        // Zooming out near the corner would pull the view past the paper's edge.
        pinch(page, { 20, 20 }, -0.05, 30, false);
        if (QTest::currentTestFailed())
            return;

        QCOMPARE_LT(page.zoom(), 1.0);
    }

    // The second finger lands beside the paper, where StrokeItem never sees it.
    void pinchStartingOffThePaperDoesNotDraw()
    {
        Page page;
        QVERIFY(load(page));
        QTRY_COMPARE(page.zoom(), page.root->property("fitZoom").toDouble());
        auto *paper = page.root->findChild<QQuickItem *>(u"paper"_s);
        QVERIFY(paper);
        const double paperRight = paper->mapToItem(page.viewport, { paper->width(), 0 }).x();
        QVERIFY2(paperRight + 40 < page.viewport->width(), "the test needs room beside the paper");
        const std::unique_ptr<QPointingDevice> touchscreen{ QTest::createTouchDevice() };

        QPoint onPaper = page.viewport->mapToScene({ paperRight - 120, 250 }).toPoint();
        QPoint offPaper = page.viewport->mapToScene({ paperRight + 30, 250 }).toPoint();
        QTest::touchEvent(&page.view, touchscreen.get()).press(0, onPaper);
        onPaper -= QPoint(10, 0);
        QTest::touchEvent(&page.view, touchscreen.get()).move(0, onPaper);
        QTest::touchEvent(&page.view, touchscreen.get()).stationary(0).press(1, offPaper);
        for (int step = 0; step < 15; ++step) {
            onPaper -= QPoint(8, 0);
            offPaper += QPoint(2, 0);
            QTest::touchEvent(&page.view, touchscreen.get()).move(0, onPaper).move(1, offPaper);
        }
        QTest::touchEvent(&page.view, touchscreen.get()).stationary(0).release(1, offPaper);
        // The finger left on the paper after the pinch must not start drawing either.
        for (int step = 0; step < 5; ++step) {
            onPaper += QPoint(0, 15);
            QTest::touchEvent(&page.view, touchscreen.get()).move(0, onPaper);
        }
        QTest::touchEvent(&page.view, touchscreen.get()).release(0, onPaper);

        QCOMPARE(page.store.strokeCount(), 0);
        QCOMPARE_GT(page.zoom(), page.root->property("fitZoom").toDouble() * 1.2);
    }

    void twoFingerDragOnTouchscreenScrolls()
    {
        Page page;
        QVERIFY(load(page));
        QVERIFY(page.root->setProperty("manualZoom", 2.0));
        const auto start = page.scroll();
        const std::unique_ptr<QPointingDevice> touchscreen{ QTest::createTouchDevice() };

        QPoint first = page.viewport->mapToScene({ 400, 400 }).toPoint();
        QPoint second = page.viewport->mapToScene({ 500, 400 }).toPoint();
        // Fingers land one after the other, as on a real touchscreen.
        QTest::touchEvent(&page.view, touchscreen.get()).press(0, first);
        QTest::touchEvent(&page.view, touchscreen.get()).stationary(0).press(1, second);
        for (int step = 0; step < 15; ++step) {
            first -= QPoint(10, 10);
            second -= QPoint(10, 10);
            QTest::touchEvent(&page.view, touchscreen.get()).move(0, first).move(1, second);
        }
        QTest::touchEvent(&page.view, touchscreen.get()).release(0, first).release(1, second);

        QCOMPARE_GT(page.scroll().x(), start.x() + 50);
        QCOMPARE_GT(page.scroll().y(), start.y() + 50);
    }

    void spreadingTwoFingersOnThePaperZooms()
    {
        Page page;
        QVERIFY(load(page));
        QVERIFY(page.root->setProperty("manualZoom", 1.0));
        const std::unique_ptr<QPointingDevice> touchscreen{ QTest::createTouchDevice() };

        QPoint first = page.viewport->mapToScene({ 300, 250 }).toPoint();
        QPoint second = page.viewport->mapToScene({ 340, 250 }).toPoint();
        const QPointF centroid(320, 250);
        QTest::touchEvent(&page.view, touchscreen.get()).press(0, first);
        QTest::touchEvent(&page.view, touchscreen.get()).stationary(0).press(1, second);
        std::optional<QPointF> anchor;
        for (int step = 0; step < 15; ++step) {
            first -= QPoint(8, 0);
            second += QPoint(8, 0);
            QTest::touchEvent(&page.view, touchscreen.get()).move(0, first).move(1, second);
            // Once zooming starts, the paper between the fingers must stay between them.
            if (!anchor && page.zoom() > 1.0)
                anchor = page.paperAt(centroid);
            if (anchor) {
                const double moved = QLineF(*anchor, page.paperAt(centroid)).length() * page.zoom();
                QVERIFY2(moved < 2.0,
                    qPrintable(u"step %1 moved the paper under the fingers by %2 pixels"_s.arg(step)
                            .arg(moved)));
            }
        }
        QTest::touchEvent(&page.view, touchscreen.get()).release(0, first).release(1, second);

        QCOMPARE_GT(page.zoom(), 1.5);
        QCOMPARE(page.store.strokeCount(), 0);
    }

    void penPickerOffersTheWidthsTheStoreKeeps()
    {
        Page page;
        QVERIFY(load(page));
        auto *picker = page.root->findChild<QQuickItem *>(u"penButton"_s);
        QVERIFY(picker);

        QCOMPARE(picker->property("minimum").toDouble(), CanvasStore::minimumPenWidth());
        QCOMPARE(picker->property("maximum").toDouble(), CanvasStore::maximumPenWidth());
    }

    void fitPageUsesTheReportedZoom()
    {
        Page page;
        QVERIFY(load(page));

        QVERIFY(QMetaObject::invokeMethod(page.root, "fitPage"));

        QCOMPARE(page.zoom(), page.root->property("fitZoom").toDouble());
    }
};

QTEST_MAIN(tst_CanvasPage)
#include "tst_CanvasPage.moc"
