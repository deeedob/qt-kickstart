#include "StrokeItem.hpp"

#include "StrokeGeometry.hpp"

#include <QtCore/QLineF>
#include <QtCore/QRectF>
#include <QtGui/QEventPoint>
#include <QtGui/QMouseEvent>
#include <QtGui/QTouchEvent>
#include <QtQuick/QSGNode>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <ranges>

namespace App::Canvas {

namespace {

    constexpr double MinPointDistance = 1.5;

    // Each dot or line starts at a multiple of the spacing; one node draws them all, so a dense
    // pattern stays cheap and sharp at any zoom.
    QSGNode *createPatternNode(const Page &page, QSizeF size)
    {
        if (page.background == Background::Plain || page.spacing <= 0)
            return nullptr;
        std::vector<QPointF> triangles;
        const double thickness = page.thickness;
        const double spacing = page.spacing;
        const auto columns = static_cast<int>(std::ceil(size.width() / spacing));
        const auto rows = static_cast<int>(std::ceil(size.height() / spacing));
        for (int row = 0; row < rows; ++row) {
            const double y = row * spacing;
            if (page.background == Background::Ruled) {
                const QRectF line(0, y, size.width(), thickness);
                triangles.insert(triangles.end(),
                    { line.topLeft(), line.topRight(), line.bottomLeft(), line.topRight(),
                        line.bottomRight(), line.bottomLeft() });
                continue;
            }
            for (int column = 0; column < columns; ++column)
                appendDisc(triangles, { (column * spacing) + (thickness / 2), y + (thickness / 2) },
                    thickness / 2);
        }
        // Light like the paper, which stays light in dark mode.
        return createTriangleNode(triangles, QColor(0xd5, 0xd5, 0xdc));
    }

    // One wave across the middle, as wide as the pen but never wider than the item allows.
    QSGNode *createSampleNode(QSizeF size, double penWidth, StrokeStyle style, const QColor &color)
    {
        const double width = std::min(penWidth, size.height() / 3);
        const double span = size.width() - (2 * width);
        const int steps = std::max(1, static_cast<int>(span / 1.5));
        std::vector<QPointF> points;
        for (int step = 0; step <= steps; ++step) {
            const double t = static_cast<double>(step) / steps;
            points.emplace_back(width + (t * span),
                (size.height() / 2) - (std::sin(t * 2 * std::numbers::pi) * size.height() / 5));
        }
        const auto triangles = tessellateStroke(points, width, style);
        return triangles.empty() ? nullptr : createTriangleNode(triangles, color);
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
    update();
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

StrokeStyle StrokeItem::penStyle() const
{
    return m_penStyle;
}

void StrokeItem::setPenStyle(StrokeStyle style)
{
    if (style == m_penStyle)
        return;
    m_penStyle = style;
    update();
    Q_EMIT penStyleChanged();
}

bool StrokeItem::isPreview() const
{
    return m_preview;
}

void StrokeItem::setPreview(bool preview)
{
    if (preview == m_preview)
        return;
    m_preview = preview;
    setAcceptedMouseButtons(preview ? Qt::NoButton : Qt::LeftButton);
    setAcceptTouchEvents(!preview);
    update();
    Q_EMIT previewChanged();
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

void StrokeItem::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size())
        update();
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
    if (m_preview) {
        delete oldNode;
        return createSampleNode(size(), m_penWidth, m_penStyle, m_penColor);
    }

    // Runs on the render thread while the GUI thread waits, so reading the store is safe here.
    // The first child holds the pattern, every further child one stroke.
    auto *root = oldNode && oldNode->type() == QSGNode::BasicNodeType ? oldNode : nullptr;
    if (!root) {
        delete oldNode;
        root = new QSGNode;
        root->appendChildNode(new QSGNode);
        m_rendered = {};
        m_patternSize = {};
    }
    static const Sketch none;
    const Sketch &sketch = m_store ? m_store->sketch() : none;

    if (sketch.page != m_rendered.page || size() != m_patternSize) {
        auto *pattern = root->firstChild();
        delete pattern->firstChild();
        if (auto *node = createPatternNode(sketch.page, size()))
            pattern->appendChildNode(node);
        m_patternSize = size();
    }

    // A stroke never changes, so its node stays valid while the same stroke is in its place.
    const auto keep = static_cast<int>(std::ranges::mismatch(m_rendered.strokes, sketch.strokes).in1
        - m_rendered.strokes.begin());
    while (root->childCount() > keep + 1)
        delete root->lastChild();
    for (const auto &stroke : sketch.strokes | std::views::drop(keep))
        root->appendChildNode(
            createTriangleNode(tessellateStroke(stroke->points, stroke->width, stroke->style),
                QColor::fromString(stroke->color)));
    m_rendered = sketch;

    // The stroke being drawn is rebuilt on every update and removed on the next one.
    if (!m_live.empty())
        root->appendChildNode(createTriangleNode(
            tessellateStroke(m_live, m_penWidth, m_penStyle, false), m_penColor));
    return root;
}

} // namespace App::Canvas
