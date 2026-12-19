#pragma once

#include "CanvasTypes.hpp"

#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QPointF>
#include <QtCore/QString>
#include <QtGui/QColor>
#include <QtQmlIntegration/qqmlintegration.h>

namespace App::Canvas {

// Flux store: reduce() applies every action, and keeping each result makes undo and redo trivial.
class CanvasStore : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(CanvasStore)
    QML_UNCREATABLE("Created in main() and passed to Main.qml as a required property")
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed FINAL)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed FINAL)
    Q_PROPERTY(bool empty READ isEmpty NOTIFY changed FINAL)
    Q_PROPERTY(int strokeCount READ strokeCount NOTIFY changed FINAL)
    Q_PROPERTY(int pointCount READ pointCount NOTIFY changed FINAL)
    Q_PROPERTY(int pageWidth READ pageWidth NOTIFY changed FINAL)
    Q_PROPERTY(int pageHeight READ pageHeight NOTIFY changed FINAL)
    Q_PROPERTY(App::Canvas::Background background READ background NOTIFY changed FINAL)
    Q_PROPERTY(int spacing READ spacing NOTIFY changed FINAL)
    Q_PROPERTY(int thickness READ thickness NOTIFY changed FINAL)
    // The range addStroke() accepts; the pen size picker offers the same one.
    Q_PROPERTY(double minimumPenWidth READ minimumPenWidth CONSTANT FINAL)
    Q_PROPERTY(double maximumPenWidth READ maximumPenWidth CONSTANT FINAL)

public:
    explicit CanvasStore(QObject *parent = nullptr);

    [[nodiscard]] const Sketch &sketch() const;
    // Starts a new history: opening a sketch is not an edit and cannot be undone.
    void load(Sketch sketch);

    [[nodiscard]] bool canUndo() const;
    [[nodiscard]] bool canRedo() const;
    [[nodiscard]] bool isEmpty() const;
    [[nodiscard]] int strokeCount() const;
    [[nodiscard]] int pointCount() const;
    [[nodiscard]] int pageWidth() const;
    [[nodiscard]] int pageHeight() const;
    [[nodiscard]] Background background() const;
    [[nodiscard]] int spacing() const;
    [[nodiscard]] int thickness() const;
    [[nodiscard]] static constexpr double minimumPenWidth() { return 1.0; }
    [[nodiscard]] static constexpr double maximumPenWidth() { return 72.0; }

    Q_INVOKABLE void addStroke(const QList<QPointF> &points, const QColor &color,
        double width = 4.0, App::Canvas::StrokeStyle style = App::Canvas::StrokeStyle::Pen);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void setPageSize(int width, int height);
    Q_INVOKABLE void setBackground(Background background);
    Q_INVOKABLE void setPattern(int spacing, int thickness);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();

Q_SIGNALS:
    void changed();
    // User edits only, including undo and redo: what needs saving.
    void edited();
    void historyMoved(bool redo);

private:
    void dispatch(Sketch next);
    void moveTo(std::size_t index);

    std::vector<Sketch> m_history{ Sketch{} };
    std::size_t m_current = 0;
};

} // namespace App::Canvas
