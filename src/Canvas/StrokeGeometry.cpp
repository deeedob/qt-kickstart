#include "StrokeGeometry.hpp"

#include <QtQuick/QSGFlatColorMaterial>
#include <QtQuick/QSGGeometryNode>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace App::Canvas {

namespace {

    // Distance between the points of a smoothed path: dense enough to stay round when zoomed in.
    constexpr double SampleSpacing = 1.5;
    // Smoothing averages each point with its neighbours this often, which also evens out the
    // steps of positions rounded to whole pixels. It may move a point no farther than the
    // wobble of a mouse or finger, so deliberate corners keep their shape.
    constexpr int SmoothingPasses = 4;
    constexpr double MaxSmoothingShift = 1.0;
    // Turns sharper than 60 degrees get a round join; a miter would stick out.
    constexpr double SharpTurnCosine = 0.5;
    // Largest distance a circle's polygon may stray from the circle.
    constexpr double CircleTolerance = 0.1;
    constexpr double MinRadius = 0.25;

    // Ink simulates pen pressure from speed, after perfect-freehand by Steve Ruiz: the farther
    // apart two recorded points are, the faster the pen moved and the thinner the line.
    constexpr double InkFastestStep = 18.0;
    constexpr double InkThinnest = 0.35;
    // How quickly the simulated pressure follows the speed; lower is steadier.
    constexpr double InkResponse = 0.3;

    // Calligraphy sweeps a flat nib held at 45 degrees; along its edge it leaves a hairline as
    // thick as the nib.
    constexpr double NibAngle = -std::numbers::pi / 4;
    constexpr double HairlineRatio = 0.08;

    struct Sample
    {
        QPointF point;
        double radius;
    };

    double length(QPointF vector)
    {
        return std::hypot(vector.x(), vector.y());
    }

    QPointF unit(QPointF vector)
    {
        const double size = length(vector);
        return size > 0.0 ? vector / size : QPointF{};
    }

    QPointF normal(QPointF direction)
    {
        return { -direction.y(), direction.x() };
    }

    QPointF lerp(QPointF from, QPointF to, double t)
    {
        return from + ((to - from) * t);
    }

    std::vector<QPointF> withoutRepeats(std::span<const QPointF> points)
    {
        std::vector<QPointF> distinct;
        distinct.reserve(points.size());
        for (const auto point : points)
            if (distinct.empty() || length(point - distinct.back()) > 1e-6)
                distinct.push_back(point);
        return distinct;
    }

    std::vector<QPointF> denoise(std::span<const QPointF> points)
    {
        std::vector<QPointF> smooth(points.begin(), points.end());
        for (int pass = 0; pass < SmoothingPasses; ++pass) {
            const auto previous = smooth;
            for (std::size_t i = 1; i + 1 < smooth.size(); ++i)
                smooth[i] = (previous[i - 1] + (previous[i] * 2) + previous[i + 1]) / 4;
        }
        for (std::size_t i = 1; i + 1 < smooth.size(); ++i) {
            const auto shift = smooth[i] - points[i];
            if (length(shift) > MaxSmoothingShift)
                smooth[i] = points[i] + (unit(shift) * MaxSmoothingShift);
        }
        return smooth;
    }

    // Centripetal Catmull-Rom between b and c, with a and d their neighbours. Unlike the
    // uniform variant it neither overshoots nor loops at uneven spacing (Yuksel et al., 2011).
    QPointF catmullRom(QPointF a, QPointF b, QPointF c, QPointF d, double t)
    {
        const auto knot = [](QPointF from, QPointF to) {
            return std::max(std::sqrt(length(to - from)), 1e-4);
        };
        const double t1 = knot(a, b);
        const double t2 = t1 + knot(b, c);
        const double t3 = t2 + knot(c, d);
        const double u = t1 + ((t2 - t1) * t);
        const auto a1 = lerp(a, b, u / t1);
        const auto a2 = lerp(b, c, (u - t1) / (t2 - t1));
        const auto a3 = lerp(c, d, (u - t2) / (t3 - t2));
        const auto b1 = lerp(a1, a2, u / t2);
        const auto b2 = lerp(a2, a3, (u - t1) / (t3 - t1));
        return lerp(b1, b2, (u - t1) / (t2 - t1));
    }

    // A smooth curve through the points, every SampleSpacing; each radius blends linearly.
    std::vector<Sample> resample(std::span<const QPointF> points, std::span<const double> radii)
    {
        const auto count = points.size();
        if (count == 1)
            return {
                { points[0], radii[0] }
            };
        std::vector<Sample> samples;
        for (std::size_t i = 0; i + 1 < count; ++i) {
            // The ends continue straight, mirrored, so the curve leaves them without a hook.
            const auto before = i > 0 ? points[i - 1] : (points[0] * 2) - points[1];
            const auto after = i + 2 < count
                ? points[i + 2]
                : (points[count - 1] * 2) - points[count - 2];
            const auto steps = std::max(1,
                static_cast<int>(std::ceil(length(points[i + 1] - points[i]) / SampleSpacing)));
            for (int step = 0; step < steps; ++step) {
                const double t = static_cast<double>(step) / steps;
                samples.push_back({ catmullRom(before, points[i], points[i + 1], after, t),
                    std::lerp(radii[i], radii[i + 1], t) });
            }
        }
        samples.push_back({ points.back(), radii.back() });
        return samples;
    }

    std::vector<double> inkRadii(std::span<const QPointF> points, double width)
    {
        const auto target = [](double step) {
            return 1.0 - std::min(1.0, step / InkFastestStep);
        };
        std::vector<double> radii;
        radii.reserve(points.size());
        double pressure = points.size() > 1 ? target(length(points[1] - points[0])) : 1.0;
        for (std::size_t i = 0; i < points.size(); ++i) {
            if (i > 0)
                pressure += (target(length(points[i] - points[i - 1])) - pressure) * InkResponse;
            radii.push_back(width / 2 * (InkThinnest + ((1.0 - InkThinnest) * pressure)));
        }
        return radii;
    }

    // Ink starts and, once lifted, ends with a point, as a pen touching down and lifting off.
    void taper(std::vector<Sample> &samples, double width, bool finished)
    {
        std::vector<double> distance(samples.size(), 0.0);
        for (std::size_t i = 1; i < samples.size(); ++i)
            distance[i] = distance[i - 1] + length(samples[i].point - samples[i - 1].point);
        const double total = distance.back();
        const double span = std::min(total / 2, std::max(width * 3, 8.0));
        if (span <= 0)
            return;
        for (std::size_t i = 0; i < samples.size(); ++i) {
            const double start = std::min(1.0, distance[i] / span);
            const double end = finished ? std::min(1.0, (total - distance[i]) / span) : 1.0;
            const double easeStart = start * (2 - start);
            const double easeEnd = 1 - std::pow(1 - end, 3);
            samples[i].radius = std::max(MinRadius,
                samples[i].radius * std::min(easeStart, easeEnd));
        }
    }

    void appendQuad(std::vector<QPointF> &triangles, QPointF fromLeft, QPointF fromRight,
        QPointF toLeft, QPointF toRight)
    {
        triangles.insert(triangles.end(),
            { fromLeft, fromRight, toLeft, fromRight, toRight, toLeft });
    }

    // A variable width stroke with round ends: a quad per step, mitred where the path bends
    // gently and joined by a disc where it turns sharply.
    void appendRoundStroke(std::vector<QPointF> &triangles, std::span<const Sample> samples)
    {
        appendDisc(triangles, samples.front().point, samples.front().radius);
        if (samples.size() == 1)
            return;
        appendDisc(triangles, samples.back().point, samples.back().radius);

        std::vector<QPointF> directions;
        directions.reserve(samples.size() - 1);
        for (std::size_t i = 0; i + 1 < samples.size(); ++i)
            directions.push_back(unit(samples[i + 1].point - samples[i].point));
        const auto sharp = [&](std::size_t i) {
            return QPointF::dotProduct(directions[i - 1], directions[i]) < SharpTurnCosine;
        };
        // The offset at sample i where segments i - 1 and i meet, scaled to keep the width.
        const auto miter = [&](std::size_t i) {
            const auto offset = unit(normal(directions[i - 1]) + normal(directions[i]));
            return offset / QPointF::dotProduct(offset, normal(directions[i]));
        };

        for (std::size_t i = 0; i < directions.size(); ++i) {
            const bool sharpStart = i == 0 || sharp(i);
            const bool sharpEnd = i + 1 == directions.size() || sharp(i + 1);
            const auto start = (sharpStart ? normal(directions[i]) : miter(i)) * samples[i].radius;
            const auto end = (sharpEnd ? normal(directions[i]) : miter(i + 1))
                * samples[i + 1].radius;
            const auto from = samples[i].point;
            const auto to = samples[i + 1].point;
            appendQuad(triangles, from + start, from - start, to + end, to - end);
            if (i > 0 && sharpStart)
                appendDisc(triangles, from, samples[i].radius);
        }
    }

    // The area a flat nib covers as it slides along the path: the nib, a thin rectangle, at
    // both ends, and the band each of its edges sweeps between consecutive samples.
    void appendNibStroke(std::vector<QPointF> &triangles, std::span<const Sample> samples,
        double width)
    {
        const QPointF edge(std::cos(NibAngle), std::sin(NibAngle));
        const auto half = edge * (width / 2);
        const auto thin = normal(edge) * std::max(MinRadius, width * HairlineRatio);
        const std::array corners{ half + thin, thin - half, -half - thin, half - thin };
        const auto appendNib = [&](QPointF at) {
            appendQuad(triangles, at + corners[0], at + corners[3], at + corners[1],
                at + corners[2]);
        };
        appendNib(samples.front().point);
        appendNib(samples.back().point);
        for (std::size_t i = 0; i + 1 < samples.size(); ++i) {
            const auto from = samples[i].point;
            const auto to = samples[i + 1].point;
            for (std::size_t k = 0; k < corners.size(); ++k) {
                const auto a = corners[k];
                const auto b = corners[(k + 1) % corners.size()];
                appendQuad(triangles, from + a, from + b, to + a, to + b);
            }
        }
    }

} // namespace

std::vector<QPointF> smoothPath(std::span<const QPointF> points)
{
    const auto distinct = withoutRepeats(points);
    if (distinct.empty())
        return {};
    const std::vector<double> radii(distinct.size(), 0.0);
    std::vector<QPointF> path;
    for (const auto &sample : resample(denoise(distinct), radii))
        path.push_back(sample.point);
    return path;
}

std::vector<QPointF> tessellateStroke(std::span<const QPointF> points, double width,
    StrokeStyle style, bool finished)
{
    const auto distinct = withoutRepeats(points);
    if (distinct.empty() || width <= 0)
        return {};
    std::vector<QPointF> triangles;
    switch (style) {
    case StrokeStyle::Pen: {
        const std::vector<double> radii(distinct.size(), std::max(MinRadius, width / 2));
        appendRoundStroke(triangles, resample(denoise(distinct), radii));
        break;
    }
    case StrokeStyle::Ink: {
        const auto radii = inkRadii(distinct, width);
        auto samples = resample(denoise(distinct), radii);
        taper(samples, width, finished);
        appendRoundStroke(triangles, samples);
        break;
    }
    case StrokeStyle::Calligraphy: {
        const std::vector<double> radii(distinct.size(), 0.0);
        appendNibStroke(triangles, resample(denoise(distinct), radii), width);
        break;
    }
    }
    return triangles;
}

void appendDisc(std::vector<QPointF> &triangles, QPointF center, double radius)
{
    const int segments = radius > CircleTolerance
        ? std::clamp(static_cast<int>(
                         std::ceil(std::numbers::pi / std::acos(1 - (CircleTolerance / radius)))),
              6, 64)
        : 6;
    const double step = 2 * std::numbers::pi / segments;
    QPointF previous = center + QPointF(radius, 0);
    for (int segment = 1; segment <= segments; ++segment) {
        const auto next = center
            + QPointF(radius * std::cos(segment * step), radius * std::sin(segment * step));
        triangles.insert(triangles.end(), { center, previous, next });
        previous = next;
    }
}

QSGGeometryNode *createTriangleNode(std::span<const QPointF> triangles, const QColor &color)
{
    auto *geometry = new QSGGeometry(QSGGeometry::defaultAttributes_Point2D(),
        static_cast<int>(triangles.size()));
    geometry->setDrawingMode(QSGGeometry::DrawTriangles);
    const std::span vertices(geometry->vertexDataAsPoint2D(), triangles.size());
    for (std::size_t i = 0; i < triangles.size(); ++i)
        vertices[i].set(static_cast<float>(triangles[i].x()), static_cast<float>(triangles[i].y()));

    auto *node = new QSGGeometryNode;
    node->setGeometry(geometry);
    node->setFlag(QSGNode::OwnsGeometry);
    auto *material = new QSGFlatColorMaterial;
    material->setColor(color);
    node->setMaterial(material);
    node->setFlag(QSGNode::OwnsMaterial);
    return node;
}

} // namespace App::Canvas
