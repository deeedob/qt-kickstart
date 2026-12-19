#pragma once

#include "CanvasStore.hpp"

#include <QtCore/QPointF>
#include <QtCore/QPointer>
#include <QtGui/QColor>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>

namespace App::Canvas {

// Draws the store's page, its pattern and strokes, with the scene graph. A drawn stroke is a
// signal; QML makes it an action. As a preview it draws a sample of the pen and takes no input.
class StrokeItem : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    // Fully qualified: moc records the type as written, and QML tooling looks up the full name.
    Q_PROPERTY(App::Canvas::CanvasStore *store READ store WRITE setStore NOTIFY storeChanged FINAL)
    Q_PROPERTY(QColor penColor READ penColor WRITE setPenColor NOTIFY penColorChanged FINAL)
    Q_PROPERTY(double penWidth READ penWidth WRITE setPenWidth NOTIFY penWidthChanged FINAL)
    Q_PROPERTY(App::Canvas::StrokeStyle penStyle READ penStyle WRITE setPenStyle NOTIFY
            penStyleChanged FINAL)
    Q_PROPERTY(bool preview READ isPreview WRITE setPreview NOTIFY previewChanged FINAL)

public:
    explicit StrokeItem(QQuickItem *parent = nullptr);

    [[nodiscard]] CanvasStore *store() const;
    void setStore(CanvasStore *store);
    [[nodiscard]] QColor penColor() const;
    void setPenColor(const QColor &color);
    [[nodiscard]] double penWidth() const;
    void setPenWidth(double width);
    [[nodiscard]] StrokeStyle penStyle() const;
    void setPenStyle(StrokeStyle style);
    [[nodiscard]] bool isPreview() const;
    void setPreview(bool preview);
    bool eventFilter(QObject *watched, QEvent *event) override;

Q_SIGNALS:
    void storeChanged();
    void penColorChanged();
    void penWidthChanged();
    void penStyleChanged();
    void previewChanged();
    void strokeFinished(const QList<QPointF> &points);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseUngrabEvent() override;
    void touchEvent(QTouchEvent *event) override;
    void touchUngrabEvent() override;
    void itemChange(ItemChange change, const ItemChangeData &value) override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *data) override;

private:
    void begin(QPointF position);
    void extend(QPointF position);
    void finish();
    void cancel();

    QPointer<CanvasStore> m_store;
    QColor m_penColor = Qt::black;
    double m_penWidth = 4.0;
    StrokeStyle m_penStyle = StrokeStyle::Pen;
    bool m_preview = false;
    std::vector<QPointF> m_live;
    // The touch point that draws, or -1 when no finger is drawing.
    int m_touchId = -1;
    // Watched for every finger of a gesture, see eventFilter().
    QPointer<QQuickWindow> m_window;
    bool m_pinching = false;
    // Kept alive so a freed stroke's address cannot be reused and fool updatePaintNode()'s check.
    Sketch m_rendered;
    // The size the pattern was drawn for; empty forces a new one.
    QSizeF m_patternSize;
};

} // namespace App::Canvas
