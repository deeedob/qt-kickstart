#include <Canvas/StrokeGeometry.hpp>

#include <QtCore/QLineF>
#include <QtTest/QTest>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

using App::Canvas::smoothPath;
using App::Canvas::StrokeStyle;
using App::Canvas::tessellateStroke;

namespace {

using Triangles = std::vector<QPointF>;

double cross(QPointF a, QPointF b, QPointF p)
{
    return ((b.x() - a.x()) * (p.y() - a.y())) - ((b.y() - a.y()) * (p.x() - a.x()));
}

// Edges count as inside, with a little slack: a point on the edge two triangles share must not
// fall between them through rounding.
bool covers(const Triangles &triangles, QPointF point)
{
    constexpr double Slack = 1e-9;
    for (std::size_t i = 0; i + 2 < triangles.size(); i += 3) {
        const double d1 = cross(triangles[i], triangles[i + 1], point);
        const double d2 = cross(triangles[i + 1], triangles[i + 2], point);
        const double d3 = cross(triangles[i + 2], triangles[i], point);
        const bool negative = d1 < -Slack || d2 < -Slack || d3 < -Slack;
        const bool positive = d1 > Slack || d2 > Slack || d3 > Slack;
        if (!(negative && positive))
            return true;
    }
    return false;
}

// How far the filled area reaches from `center` along `direction`, in 0.05 px steps.
double reach(const Triangles &triangles, QPointF center, QPointF direction)
{
    double distance = 0;
    while (distance < 200 && covers(triangles, center + (direction * (distance + 0.05))))
        distance += 0.05;
    return distance;
}

double thicknessAt(const Triangles &triangles, double x)
{
    return reach(triangles, { x, 0 }, { 0, -1 }) + reach(triangles, { x, 0 }, { 0, 1 });
}

std::vector<QPointF> horizontalLine(int length, int spacing)
{
    std::vector<QPointF> points;
    for (int x = 0; x <= length; x += spacing)
        points.emplace_back(x, 0);
    return points;
}

} // namespace

class tst_StrokeGeometry : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init() { QTest::failOnWarning(); }

    void noPointsMakeNothing()
    {
        QVERIFY(tessellateStroke({}, 4, StrokeStyle::Pen).empty());
        QVERIFY(smoothPath({}).empty());
    }

    void aSinglePointMakesARoundDot()
    {
        const std::vector<QPointF> point{
            { 10, 10 }
        };
        const auto dot = tessellateStroke(point, 8, StrokeStyle::Pen);

        for (int step = 0; step < 16; ++step) {
            const double angle = step * std::numbers::pi / 8;
            const QPointF direction(std::cos(angle), std::sin(angle));
            QVERIFY(covers(dot, QPointF(10, 10) + (direction * 3.8)));
            QVERIFY(!covers(dot, QPointF(10, 10) + (direction * 4.3)));
        }
    }

    void thePenKeepsItsWidthAndRoundsItsEnds()
    {
        const auto stroke = tessellateStroke(horizontalLine(100, 2), 10, StrokeStyle::Pen);

        QCOMPARE_GE(thicknessAt(stroke, 50), 9.6);
        QCOMPARE_LE(thicknessAt(stroke, 50), 10.4);
        QVERIFY(covers(stroke, { -4.7, 0 }));
        QVERIFY(!covers(stroke, { -5.4, 0 }));
        QVERIFY(covers(stroke, { 103.4, 3.4 }));
        QVERIFY(!covers(stroke, { 104, 4 }));
    }

    // A mouse or finger reports positions that wobble around the intended line.
    void inputJitterIsSmoothedAway()
    {
        std::vector<QPointF> points;
        for (int step = 0; step <= 50; ++step)
            points.emplace_back(step * 2.0, step % 2 ? 1.0 : -1.0);

        const auto stroke = tessellateStroke(points, 2, StrokeStyle::Pen);

        const auto widest = std::ranges::max(stroke, {}, [](QPointF p) {
            return p.x() > 6 && p.x() < 94 ? std::abs(p.y()) : 0.0;
        });
        QCOMPARE_LE(std::abs(widest.y()), 1.3);
    }

    // Fast movement leaves far apart points; the path between them must still be a curve.
    void sparsePointsBecomeASmoothCurve()
    {
        const std::vector<QPointF> points{
            { 0,   0  },
            { 60,  60 },
            { 120, 0  }
        };

        const auto path = smoothPath(points);

        QCOMPARE(path.front(), points.front());
        QCOMPARE(path.back(), points.back());
        QCOMPARE_GT(path.size(), 40);
        for (std::size_t i = 2; i < path.size(); ++i) {
            const double
                turn = QLineF(path[i - 2], path[i - 1]).angleTo(QLineF(path[i - 1], path[i]));
            QVERIFY2(std::min(turn, 360 - turn) < 12, qPrintable(QString::number(turn)));
        }
    }

    void inkTapersAtBothEndsOfAFinishedStroke()
    {
        const auto points = horizontalLine(200, 3);

        const auto finished = tessellateStroke(points, 12, StrokeStyle::Ink, true);
        const auto drawing = tessellateStroke(points, 12, StrokeStyle::Ink, false);

        const double middle = thicknessAt(finished, 100);
        QCOMPARE_GT(middle, 6);
        QCOMPARE_LE(middle, 12.1);
        QCOMPARE_LT(thicknessAt(finished, 2), middle / 2);
        QCOMPARE_LT(thicknessAt(finished, 198), middle / 2);
        QCOMPARE_GT(thicknessAt(drawing, 198), middle * 0.7);
    }

    void inkThinsWhenDrawnFast()
    {
        const auto slow = tessellateStroke(horizontalLine(300, 2), 12, StrokeStyle::Ink);
        const auto fast = tessellateStroke(horizontalLine(300, 24), 12, StrokeStyle::Ink);

        QCOMPARE_GT(thicknessAt(slow, 150), thicknessAt(fast, 150) * 1.3);
    }

    // A flat nib held at 45 degrees: broad when pulled across its edge, a hairline along it.
    void calligraphyFollowsTheNibAngle()
    {
        const std::vector<QPointF> downRight{
            { 0,   0   },
            { 25,  25  },
            { 50,  50  },
            { 75,  75  },
            { 100, 100 }
        };
        const std::vector<QPointF> upRight{
            { 0,   100 },
            { 25,  75  },
            { 50,  50  },
            { 75,  25  },
            { 100, 0   }
        };
        const QPointF across(-std::numbers::sqrt2 / 2, std::numbers::sqrt2 / 2);

        const auto broad = tessellateStroke(downRight, 12, StrokeStyle::Calligraphy);
        const auto hairline = tessellateStroke(upRight, 12, StrokeStyle::Calligraphy);

        QVERIFY(covers(broad, QPointF(50, 50) + (across * 5.5)));
        QVERIFY(covers(hairline, { 50, 50 }));
        QVERIFY(!covers(hairline, QPointF(50, 50) + (QPointF(1, 1) * 2.5)));
    }

    void repeatedPointsStayWellFormed_data()
    {
        QTest::addColumn<StrokeStyle>("style");
        QTest::newRow("pen") << StrokeStyle::Pen;
        QTest::newRow("ink") << StrokeStyle::Ink;
        QTest::newRow("calligraphy") << StrokeStyle::Calligraphy;
    }

    void repeatedPointsStayWellFormed()
    {
        QFETCH(StrokeStyle, style);
        const std::vector<QPointF> points{
            { 5, 5 },
            { 5, 5 },
            { 5, 5 },
            { 9, 5 },
            { 9, 5 }
        };

        const auto stroke = tessellateStroke(points, 6, style);

        QVERIFY(!stroke.empty());
        QCOMPARE(stroke.size() % 3, 0);
        QVERIFY(std::ranges::all_of(stroke, [](QPointF p) {
            return std::isfinite(p.x()) && std::isfinite(p.y());
        }));
        QVERIFY(covers(stroke, { 7, 5 }));
    }
};

QTEST_GUILESS_MAIN(tst_StrokeGeometry)
#include "tst_StrokeGeometry.moc"
