#include "CanvasStore.hpp"

#include <QtCore/QLoggingCategory>

#include <algorithm>
#include <memory>
#include <variant>

Q_STATIC_LOGGING_CATEGORY(lcCanvas, "app.canvas")

namespace App::Canvas {

namespace {

    constexpr std::size_t MaxHistory = 100;

    namespace Actions {
        struct AddStroke
        {
            StrokePtr stroke;
        };
        struct Clear
        {
        };
        struct SetPage
        {
            Page page;
        };
    } // namespace Actions

    using Action = std::variant<Actions::AddStroke, Actions::Clear, Actions::SetPage>;

    template <typename... Fs>
    struct Overloaded : Fs...
    {
        using Fs::operator()...;
    };

    [[nodiscard]] Sketch reduce(Sketch sketch, const Action &action)
    {
        std::visit(
            Overloaded{
                [&](const Actions::AddStroke &add) { sketch.strokes.push_back(add.stroke); },
                [&](Actions::Clear) { sketch.strokes.clear(); },
                [&](const Actions::SetPage &set) { sketch.page = set.page; },
            },
            action);
        return sketch;
    }

} // namespace

CanvasStore::CanvasStore(QObject *parent)
    : QObject(parent)
{
}

const Sketch &CanvasStore::sketch() const
{
    return m_history.at(m_current);
}

void CanvasStore::load(Sketch sketch)
{
    m_history = { std::move(sketch) };
    m_current = 0;
    Q_EMIT changed();
}

bool CanvasStore::canUndo() const
{
    return m_current > 0;
}

bool CanvasStore::canRedo() const
{
    return m_current + 1 < m_history.size();
}

bool CanvasStore::isEmpty() const
{
    return sketch().empty();
}

int CanvasStore::strokeCount() const
{
    return static_cast<int>(sketch().strokes.size());
}

int CanvasStore::pointCount() const
{
    std::size_t count = 0;
    for (const auto &stroke : sketch().strokes)
        count += stroke->points.size();
    return static_cast<int>(count);
}

int CanvasStore::pageWidth() const
{
    return sketch().page.width;
}

int CanvasStore::pageHeight() const
{
    return sketch().page.height;
}

Background CanvasStore::background() const
{
    return sketch().page.background;
}

int CanvasStore::spacing() const
{
    return sketch().page.spacing;
}

int CanvasStore::thickness() const
{
    return sketch().page.thickness;
}

void CanvasStore::addStroke(const QList<QPointF> &points, const QColor &color, double width,
    StrokeStyle style)
{
    if (points.isEmpty() || style < StrokeStyle::Pen || style > StrokeStyle::Calligraphy)
        return;
    auto stroke = std::make_shared<const Stroke>(Stroke{
        .points = { points.cbegin(), points.cend() },
        .color = color.name().toStdString(),
        .width = std::clamp(width, minimumPenWidth(), maximumPenWidth()),
        .style = style,
    });
    dispatch(reduce(sketch(), Actions::AddStroke{ stroke }));
}

void CanvasStore::clear()
{
    dispatch(reduce(sketch(), Actions::Clear{}));
}

void CanvasStore::setPageSize(int width, int height)
{
    if (width <= 0 || height <= 0)
        return;
    auto page = sketch().page;
    page.width = width;
    page.height = height;
    dispatch(reduce(sketch(), Actions::SetPage{ page }));
}

void CanvasStore::setBackground(Background background)
{
    if (background < Background::Plain || background > Background::Ruled)
        return;
    auto page = sketch().page;
    page.background = background;
    dispatch(reduce(sketch(), Actions::SetPage{ page }));
}

void CanvasStore::setPattern(int spacing, int thickness)
{
    auto page = sketch().page;
    page.spacing = std::clamp(spacing, 8, 128);
    page.thickness = std::clamp(thickness, 1, 8);
    dispatch(reduce(sketch(), Actions::SetPage{ page }));
}

void CanvasStore::undo()
{
    if (canUndo()) {
        moveTo(m_current - 1);
        qCDebug(lcCanvas) << "Undo, history position" << m_current;
        Q_EMIT historyMoved(false);
    }
}

void CanvasStore::redo()
{
    if (canRedo()) {
        moveTo(m_current + 1);
        qCDebug(lcCanvas) << "Redo, history position" << m_current;
        Q_EMIT historyMoved(true);
    }
}

void CanvasStore::dispatch(Sketch next)
{
    if (next == sketch())
        return;
    // A new edit makes the undone steps unreachable.
    m_history.resize(m_current + 1);
    m_history.push_back(std::move(next));
    if (m_history.size() > MaxHistory)
        m_history.erase(m_history.begin());
    moveTo(m_history.size() - 1);
}

void CanvasStore::moveTo(std::size_t index)
{
    m_current = index;
    Q_EMIT changed();
    Q_EMIT edited();
}

} // namespace App::Canvas
