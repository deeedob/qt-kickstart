#include "StrokeItem.hpp"

#include <QtCore/QLineF>
#include <QtGui/QEventPoint>
#include <QtGui/QMouseEvent>
#include <QtGui/QTouchEvent>
#include <QtQuick/QSGFlatColorMaterial>
#include <QtQuick/QSGGeometryNode>

#include <algorithm>
#include <cmath>
#include <ranges>
#include <span>

namespace App::Canvas {

namespace {

    constexpr double MiterLimit = 2.0;
    constexpr double MinPointDistance = 1.5;

    QPointF unit(QPointF vector)
    {
        const double length = std::hypot(vector.x(), vector.y());
        return length > 0.0 ? vector / length : QPointF{};
    }

    QPointF normal(QPointF direction)
    {
        return { -direction.y(), direction.x() };
    }

    // Two vertices per point, offset along the miter of the adjoining segments, so corners stay sharp.
    QSGGeometryNode *createStrokeNode(std::span<const QPointF> points, const QColor &color,
        double width)
    {
        const double half = width / 2.0;
        // A single point, from a click, becomes a dot.
        std::vector<QPointF> dot;
        if (points.size() == 1) {
            dot = {
                { points[0].x() - half, points[0].y() },
                { points[0].x() + half, points[0].y() }
            };
            points = dot;
        }

        const auto count = points.size();
        auto *geometry = new QSGGeometry(QSGGeometry::defaultAttributes_Point2D(),
            static_cast<int>(count * 2));
        geometry->setDrawingMode(QSGGeometry::DrawTriangleStrip);
        const std::span vertices(geometry->vertexDataAsPoint2D(), count * 2);
        const bool closed = count > 2 && points.front() == points.back();
        for (std::size_t i = 0; i < count; ++i) {
            // A closed stroke wraps around; an open one has no segment before its start.
            const auto previous = i > 0 ? points[i - 1] : closed ? points[count - 2] : points[i];
            const auto next = i + 1 < count ? points[i + 1] : closed ? points[1] : points[i];
            const auto point = points[i];
            auto in = unit(point - previous);
            auto out = unit(next - point);
            if (in.isNull())
                in = out;
            if (out.isNull())
                out = in;
            auto tangent = unit(in + out);
            if (tangent.isNull()) // the stroke turns back on itself
                tangent = in;
            const auto miter = normal(tangent);
            const double cosine = QPointF::dotProduct(miter, normal(in));
            const double length = std::min(half / std::max(cosine, 1e-6), half * MiterLimit);
            const auto left = point + (miter * length);
            const auto right = point - (miter * length);
            vertices[2 * i].set(static_cast<float>(left.x()), static_cast<float>(left.y()));
            vertices[(2 * i) + 1].set(static_cast<float>(right.x()), static_cast<float>(right.y()));
        }

        auto *node = new QSGGeometryNode;
        node->setGeometry(geometry);
        node->setFlag(QSGNode::OwnsGeometry);
        auto *material = new QSGFlatColorMaterial;
        material->setColor(color);
        node->setMaterial(material);
        node->setFlag(QSGNode::OwnsMaterial);
        return node;
    }

} // namespace

StrokeItem::StrokeItem(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    setAcceptedMouseButtons(Qt::LeftButton);
    setAcceptTouchEvents(true);
}

CanvasStore *StrokeItem::store() const
{
    return m_store;
}

void StrokeItem::setStore(CanvasStore *store)
{
    if (store == m_store)
        return;
    if (m_store)
        disconnect(m_store, nullptr, this, nullptr);
    m_store = store;
    if (m_store)
        connect(m_store, &CanvasStore::changed, this, &QQuickItem::update);
    Q_EMIT storeChanged();
    update();
}

QColor StrokeItem::penColor() const
{
    return m_penColor;
}

void StrokeItem::setPenColor(const QColor &color)
{
    if (color == m_penColor)
        return;
    m_penColor = color;
    Q_EMIT penColorChanged();
}

double StrokeItem::penWidth() const
{
    return m_penWidth;
}

void StrokeItem::setPenWidth(double width)
{
    if (qFuzzyCompare(width, m_penWidth))
        return;
    m_penWidth = width;
    Q_EMIT penWidthChanged();
    update();
}

void StrokeItem::mousePressEvent(QMouseEvent *event)
{
    forceActiveFocus(Qt::MouseFocusReason);
    // A drag draws: a surrounding Flickable must not take it over to scroll.
    setKeepMouseGrab(true);
    begin(event->position());
}

void StrokeItem::mouseMoveEvent(QMouseEvent *event)
{
    extend(event->position());
}

void StrokeItem::mouseReleaseEvent(QMouseEvent *)
{
    finish();
}

void StrokeItem::mouseUngrabEvent()
{
    cancel();
}

// Handled here rather than as synthesized mouse events, so a second finger can end drawing.
// One finger draws; from a second finger until the last one lifts, the gesture is a pinch.
void StrokeItem::touchEvent(QTouchEvent *event)
{
    const auto &points = event->points();
    if (m_pinching || points.size() != 1) {
        event->ignore();
        return;
    }
    const auto &point = points.constFirst();
    switch (point.state()) {
    case QEventPoint::Pressed:
        forceActiveFocus(Qt::OtherFocusReason);
        m_touchId = point.id();
        setKeepTouchGrab(true);
        begin(point.position());
        break;
    case QEventPoint::Updated:
        extend(point.position());
        break;
    case QEventPoint::Released:
        finish();
        break;
    default:
        break;
    }
}

void StrokeItem::touchUngrabEvent()
{
    cancel();
}

void StrokeItem::itemChange(ItemChange change, const ItemChangeData &value)
{
    if (change == ItemSceneChange) {
        if (m_window)
            m_window->removeEventFilter(this);
        m_window = window();
        if (m_window)
            m_window->installEventFilter(this);
    }
    QQuickItem::itemChange(change, value);
}

// An item receives only the touch points on it, so a second finger beside the paper would go
// unnoticed; the window's events show every finger. Before the window delivers a second finger,
// drop the stroke and let go of the first one: the pinch handler takes points no item holds.
bool StrokeItem::eventFilter(QObject *watched, QEvent *event)
{
    if (watched != m_window)
        return false;
    switch (event->type()) {
    case QEvent::TouchBegin:
    case QEvent::TouchUpdate:
        if (!m_pinching && static_cast<QTouchEvent *>(event)->points().size() > 1) {
            m_pinching = true;
            if (m_touchId >= 0) {
                ungrabTouchPoints();
                cancel();
            }
        }
        break;
    case QEvent::TouchEnd:
    case QEvent::TouchCancel:
        m_pinching = false;
        break;
    default:
        break;
    }
    return false;
}

void StrokeItem::begin(QPointF position)
{
    m_live = { position };
    update();
}

void StrokeItem::extend(QPointF position)
{
    if (m_live.empty() || QLineF(m_live.back(), position).length() < MinPointDistance)
        return;
    m_live.push_back(position);
    update();
}

void StrokeItem::finish()
{
    if (m_live.empty())
        return;
    QList<QPointF> points;
    points.reserve(static_cast<qsizetype>(m_live.size()));
    for (const auto point : m_live)
        points.append(point);
    m_live.clear();
    m_touchId = -1;
    setKeepTouchGrab(false);
    update();
    Q_EMIT strokeFinished(points);
}

// Another handler took over, for example a two-finger pinch: drop the unfinished stroke.
void StrokeItem::cancel()
{
    m_live.clear();
    m_touchId = -1;
    setKeepTouchGrab(false);
    update();
}

QSGNode *StrokeItem::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    // Runs on the render thread while the GUI thread waits, so reading the store is safe here.
    auto *root = oldNode;
    if (!root) {
        root = new QSGNode;
        m_rendered.strokes.clear();
    }
    static const Sketch none;
    const Sketch &strokes = m_store ? m_store->sketch() : none;

    // A stroke never changes, so its node stays valid while the same stroke is in its place.
    const auto keep = static_cast<int>(
        std::ranges::mismatch(m_rendered.strokes, strokes.strokes).in1
        - m_rendered.strokes.begin());
    while (root->childCount() > keep) {
        auto *node = root->lastChild();
        root->removeChildNode(node);
        delete node;
    }
    for (const auto &stroke : strokes.strokes | std::views::drop(keep))
        root->appendChildNode(createStrokeNode(stroke->points, QColor::fromString(stroke->color),
            stroke->width));
    m_rendered = strokes;

    // The stroke being drawn is rebuilt on every update and removed on the next one.
    if (!m_live.empty())
        root->appendChildNode(createStrokeNode(m_live, m_penColor, m_penWidth));
    return root;
}

} // namespace App::Canvas
