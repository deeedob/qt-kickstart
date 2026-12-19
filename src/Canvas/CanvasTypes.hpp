#pragma once

#include <QtCore/QObject>
#include <QtCore/QPointF>
#include <QtCore/QtTypes>
#include <QtQmlIntegration/qqmlintegration.h>

#include <memory>
#include <string>
#include <vector>

namespace App::Canvas {

Q_NAMESPACE
QML_NAMED_ELEMENT(Canvas)

enum class Background { Plain, Dots, Ruled };
Q_ENUM_NS(Background)

// How a pen lays down ink; StrokeGeometry turns each into its outline.
enum class StrokeStyle { Pen, Ink, Calligraphy };
Q_ENUM_NS(StrokeStyle)

struct Stroke
{
    std::vector<QPointF> points;
    std::string color;
    double width = 4.0;
    StrokeStyle style = StrokeStyle::Pen;
};

using StrokePtr = std::shared_ptr<const Stroke>;

struct Page
{
    int width = 1600;
    int height = 1200;
    Background background = Background::Plain;
    int spacing = 32;
    int thickness = 1;

    bool operator==(const Page &) const = default;
};

struct Sketch
{
    std::vector<StrokePtr> strokes;
    Page page;

    [[nodiscard]] bool empty() const { return strokes.empty(); }
    bool operator==(const Sketch &) const = default;
};

} // namespace App::Canvas
