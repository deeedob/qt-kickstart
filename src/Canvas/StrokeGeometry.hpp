#pragma once

#include "CanvasTypes.hpp"

#include <QtCore/QPointF>
#include <QtGui/QColor>

#include <span>
#include <vector>

QT_FORWARD_DECLARE_CLASS(QSGGeometryNode)

namespace App::Canvas {

// The curve a stroke follows: the recorded points without the jitter of the input device,
// refined so that fast, far apart points still join smoothly. It keeps both end points.
[[nodiscard]] std::vector<QPointF> smoothPath(std::span<const QPointF> points);

// The area a stroke covers, as triangles of three vertices each, in the points' coordinates.
// `width` is the widest the stroke gets. A stroke still being drawn keeps a round tip, so its
// end does not change shape when the next point arrives.
[[nodiscard]] std::vector<QPointF> tessellateStroke(std::span<const QPointF> points, double width,
    StrokeStyle style, bool finished = true);

// Appends a filled circle as triangles.
void appendDisc(std::vector<QPointF> &triangles, QPointF center, double radius);

// A scene graph node that fills the triangles with one color.
[[nodiscard]] QSGGeometryNode *createTriangleNode(std::span<const QPointF> triangles,
    const QColor &color);

} // namespace App::Canvas
