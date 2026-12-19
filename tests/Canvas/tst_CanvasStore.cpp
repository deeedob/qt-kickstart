#include <Canvas/CanvasStore.hpp>

#include <QtCore/QMetaProperty>

#include <QtCore/QRegularExpression>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>

using namespace Qt::StringLiterals;
using App::Canvas::Background;
using App::Canvas::CanvasStore;
using App::Canvas::Stroke;
using App::Canvas::StrokeStyle;

namespace {

QList<QPointF> zigzag()
{
    return {
        { 0,  0  },
        { 20, 80 },
        { 40, 0  },
        { 60, 80 },
        { 80, 0  }
    };
}

} // namespace

class tst_CanvasStore : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init() { QTest::failOnWarning(); }

    void addStrokeRecordsAnEdit()
    {
        CanvasStore store;
        QSignalSpy edited(&store, &CanvasStore::edited);

        store.addStroke(
            {
                { 1, 2 },
                { 3, 4 }
        },
            Qt::red);

        QCOMPARE(store.sketch().strokes.size(), 1);
        QCOMPARE(store.sketch().strokes.front()->color, "#ff0000");
        QCOMPARE(store.sketch().strokes.front()->points.back(), QPointF(3, 4));
        QVERIFY(store.canUndo());
        QCOMPARE(edited.count(), 1);
    }

    void addStrokeRecordsTheStyle()
    {
        CanvasStore store;

        store.addStroke(zigzag(), Qt::black, 6.0, StrokeStyle::Calligraphy);

        QCOMPARE(store.sketch().strokes.front()->style, StrokeStyle::Calligraphy);
    }

    // QML passes enums as numbers, so any number can arrive.
    void addStrokeIgnoresAnUnknownStyle()
    {
        CanvasStore store;

        store.addStroke(zigzag(), Qt::black, 6.0, static_cast<StrokeStyle>(7));

        QVERIFY(store.isEmpty());
        QVERIFY(!store.canUndo());
    }

    void undoAndRedoWalkTheHistory()
    {
        CanvasStore store;
        store.addStroke(zigzag(), Qt::black);
        store.addStroke(zigzag(), Qt::blue);

        store.undo();
        QCOMPARE(store.sketch().strokes.size(), 1);
        QVERIFY(store.canRedo());
        store.redo();
        QCOMPARE(store.sketch().strokes.size(), 2);
        QVERIFY(!store.canRedo());
    }

    void aNewEditDiscardsTheRedoSteps()
    {
        CanvasStore store;
        store.addStroke(zigzag(), Qt::black);
        store.undo();

        store.addStroke(zigzag(), Qt::blue);

        QVERIFY(!store.canRedo());
        QCOMPARE(store.sketch().strokes.front()->color, "#0000ff");
    }

    void clearIsUndoable()
    {
        CanvasStore store;
        QSignalSpy edited(&store, &CanvasStore::edited);
        store.clear();
        QCOMPARE(edited.count(), 0); // nothing to clear, nothing to undo

        store.addStroke(zigzag(), Qt::black);
        store.clear();
        QVERIFY(store.isEmpty());
        store.undo();
        QCOMPARE(store.sketch().strokes.size(), 1);
    }

    void loadStartsANewHistory()
    {
        CanvasStore store;
        store.addStroke(zigzag(), Qt::black);
        QSignalSpy edited(&store, &CanvasStore::edited);
        QSignalSpy changed(&store, &CanvasStore::changed);

        store.load({
            .strokes = { std::make_shared<const Stroke>(), std::make_shared<const Stroke>() },
            .page = {},
        });

        QCOMPARE(store.sketch().strokes.size(), 2);
        QVERIFY(!store.canUndo());
        QCOMPARE(changed.count(), 1);
        QCOMPARE(edited.count(), 0);
    }

    void strokesAreKeptAsDrawn()
    {
        CanvasStore store;
        store.addStroke(zigzag(), Qt::black);
        QCOMPARE(store.sketch().strokes.front()->points.size(), zigzag().size());
    }

    void historyLogTransitions()
    {
        CanvasStore store;
        store.addStroke(zigzag(), Qt::black);
        QTest::ignoreMessage(QtDebugMsg, QRegularExpression(u"Undo.*"_s));
        store.undo();
        QTest::ignoreMessage(QtDebugMsg, QRegularExpression(u"Redo.*"_s));
        store.redo();
    }

    void emptyStrokesAreIgnored()
    {
        CanvasStore store;
        store.addStroke({}, Qt::black);
        QVERIFY(!store.canUndo());
    }

    void strokesKeepTheirWidth()
    {
        CanvasStore store;
        store.addStroke(zigzag(), Qt::black, 9.0);

        QCOMPARE(store.sketch().strokes.front()->width, 9.0);
    }

    // The pen size picker offers up to the store's maximum; a stroke must keep that width.
    void strokesKeepTheWidestPenWidth()
    {
        CanvasStore store;

        store.addStroke(zigzag(), Qt::black, 72.0);
        store.addStroke(zigzag(), Qt::black, 500.0);

        QCOMPARE(store.maximumPenWidth(), 72.0);
        QCOMPARE(store.sketch().strokes.front()->width, 72.0);
        QCOMPARE(store.sketch().strokes.back()->width, store.maximumPenWidth());
    }

    void wideStrokesAndPointCountsFollowHistory()
    {
        CanvasStore store;
        store.addStroke(zigzag(), Qt::black, 36.0);
        QCOMPARE(store.sketch().strokes.front()->width, 36.0);
        QCOMPARE(store.pointCount(), 5);
        store.undo();
        QCOMPARE(store.pointCount(), 0);
        store.redo();
        QCOMPARE(store.pointCount(), 5);
    }

    void patternChangesAreUndoable()
    {
        CanvasStore store;
        store.setPattern(24, 3);
        QCOMPARE(store.spacing(), 24);
        QCOMPARE(store.thickness(), 3);
        store.undo();
        QCOMPARE(store.spacing(), 32);
        QCOMPARE(store.thickness(), 1);
        store.redo();
        QCOMPARE(store.spacing(), 24);
    }

    void pageChangesAreUndoable()
    {
        CanvasStore store;

        store.setPageSize(1200, 1600);
        store.setBackground(Background::Dots);

        QCOMPARE(store.sketch().page.width, 1200);
        QCOMPARE(store.sketch().page.height, 1600);
        QCOMPARE(store.sketch().page.background, Background::Dots);
        store.undo();
        QCOMPARE(store.sketch().page.background, Background::Plain);
        store.undo();
        QCOMPARE(store.sketch().page.width, 1600);
        QCOMPARE(store.sketch().page.height, 1200);
    }

    void resizingKeepsStrokeCoordinates()
    {
        CanvasStore store;
        store.addStroke(zigzag(), Qt::black);
        const auto points = store.sketch().strokes.front()->points;
        store.setPageSize(800, 600);
        QVERIFY(store.sketch().strokes.front()->points == points);
        store.undo();
        QCOMPARE(store.pageWidth(), 1600);
        QVERIFY(store.sketch().strokes.front()->points == points);
    }

    void backgroundIsAnEnumProperty()
    {
        const auto &meta = CanvasStore::staticMetaObject;
        const auto property = meta.property(meta.indexOfProperty("background"));
        QVERIFY(property.isEnumType());
    }

    void historyIsBounded()
    {
        CanvasStore store;
        for (int i = 0; i < 150; ++i)
            store.addStroke(zigzag(), Qt::black);
        while (store.canUndo())
            store.undo();
        QCOMPARE_GT(store.sketch().strokes.size(), 0);
    }
};

QTEST_GUILESS_MAIN(tst_CanvasStore)
#include "tst_CanvasStore.moc"
