#pragma once
#include <QWidget>
#include <QImage>
#include <QVector>
#include "BrushEngine.h"

class CanvasWidget : public QWidget {
    Q_OBJECT
public:
    explicit CanvasWidget(QWidget* parent=nullptr);
    void setPreset(const BrushPreset& preset) { m_preset=preset; }
    void setColor(const QColor& color) { m_options.color=color; }
    QColor color() const { return m_options.color; }
    void setBrushMask(const QImage& mask) { m_mask=mask; }
    void setTexture(const QImage& texture) { m_texture=texture; }
    bool openImage(const QString& path);
    bool saveImage(const QString& path) const;
    void clearCanvas();
    void undo();
    void redo();
    QSize imageSize() const { return m_image.size(); }
signals:
    void strokeChanged();
protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void tabletEvent(QTabletEvent*) override;
private:
    void pushUndoState(const QImage& image);
    QPointF canvasPoint(const QPointF& widgetPoint) const;
    void addPoint(const QPointF& pos,float pressure,qint64 time);
    void redrawCurrentStroke();
    void renderCurrentStroke();
    QImage m_image, m_strokeBase, m_mask, m_texture;
    QVector<StrokePoint> m_points;
    BrushPreset m_preset;
    BrushRenderOptions m_options;
    bool m_drawing=false;
    bool m_tabletActive=false;
    bool m_redrawPending=false;
    QVector<QImage> m_undoStack;
    QVector<QImage> m_redoStack;
    static constexpr int HistoryLimit=30;
};
