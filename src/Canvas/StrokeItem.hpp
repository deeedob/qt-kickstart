#pragma once

#include "CanvasStore.hpp"

#include <QtCore/QPointF>
#include <QtCore/QPointer>
#include <QtGui/QColor>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>

namespace App::Canvas {

// Draws the store's strokes with the scene graph. A drawn stroke is a signal; QML makes it an action.
class StrokeItem : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    // Fully qualified: moc records the type as written, and QML tooling looks up the full name.
    Q_PROPERTY(App::Canvas::CanvasStore *store READ store WRITE setStore NOTIFY storeChanged FINAL)
    Q_PROPERTY(QColor penColor READ penColor WRITE setPenColor NOTIFY penColorChanged FINAL)
    Q_PROPERTY(double penWidth READ penWidth WRITE setPenWidth NOTIFY penWidthChanged FINAL)

public:
    explicit StrokeItem(QQuickItem *parent = nullptr);

    [[nodiscard]] CanvasStore *store() const;
    void setStore(CanvasStore *store);
    [[nodiscard]] QColor penColor() const;
    void setPenColor(const QColor &color);
    [[nodiscard]] double penWidth() const;
    void setPenWidth(double width);
    bool eventFilter(QObject *watched, QEvent *event) override;

Q_SIGNALS:
    void storeChanged();
    void penColorChanged();
    void penWidthChanged();
    void strokeFinished(const QList<QPointF> &points);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseUngrabEvent() override;
    void touchEvent(QTouchEvent *event) override;
    void touchUngrabEvent() override;
    void itemChange(ItemChange change, const ItemChangeData &value) override;
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *data) override;

private:
    void begin(QPointF position);
    void extend(QPointF position);
    void finish();
    void cancel();

    QPointer<CanvasStore> m_store;
    QColor m_penColor = Qt::black;
    double m_penWidth = 4.0;
    std::vector<QPointF> m_live;
    // The touch point that draws, or -1 when no finger is drawing.
    int m_touchId = -1;
    // Watched for every finger of a gesture, see eventFilter().
    QPointer<QQuickWindow> m_window;
    bool m_pinching = false;
    // Kept alive so a freed stroke's address cannot be reused and fool updatePaintNode()'s check.
    Sketch m_rendered;
};

} // namespace App::Canvas
