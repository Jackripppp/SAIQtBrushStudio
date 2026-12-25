#pragma once
#include <QWidget>
#include <QRectF>
class QWheelEvent;
class QKeyEvent;
#include <QImage>
#include <QVector>
#include <QString>
#include "BrushEngine.h"

struct LayerInfo {
    QString name;
    bool visible = true;
    int opacity = 100;
    QString blendMode = "Normal";
};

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
    bool openImage(const QImage& image, const QString& layerName);
    void newDocument(const QSize& size=QSize(1200,800));
    bool saveImage(const QString& path) const;
    bool openPsd(const QString& path);
    bool savePsd(const QString& path) const;
    void clearCanvas();
    void undo();
    void redo();
    QSize imageSize() const { return m_canvasSize; }
    void fitCanvas();
    void actualSize();
    void setSelectionMode(bool enabled);
    void setSelectionMoveMode(bool enabled);
    void setEraserMode(bool enabled);
    void setPressureSensitivity(int value);
    void clearSelection();
    bool selectionMode() const { return m_selectionMode; }

    int layerCount() const { return m_layers.size(); }
    int activeLayerIndex() const { return m_activeLayer; }
    QVector<LayerInfo> layerInfo() const;
    void setActiveLayer(int index);
    void addLayer();
    void deleteActiveLayer();
    void renameLayer(int index, const QString& name);
    void setLayerVisible(int index, bool visible);
    void setLayerOpacity(int index, int opacity);
    void setLayerBlendMode(int index, const QString& mode);
    void moveLayer(int index, int direction);
    void reorderLayer(int fromIndex, int toIndex);
    void mergeLayerDown(int index);
signals:
    void strokeChanged();
    void layersChanged();
protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void tabletEvent(QTabletEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void keyReleaseEvent(QKeyEvent*) override;
private:
    struct Layer {
        QString name;
        QImage image;
        bool visible=true;
        int opacity=100;
        QString blendMode="Normal";
    };
    struct DocumentState {
        QVector<Layer> layers;
        int activeLayer=0;
    };
    void pushUndoState(const DocumentState& state);
    DocumentState captureState(bool restoreStrokeBase=false) const;
    QImage compositeImage() const;
    QPointF canvasPoint(const QPointF& widgetPoint) const;
    QRectF canvasRect() const;
    void addPoint(const QPointF& pos,float pressure,qint64 time);
    bool beginSelectionMove(const QPointF& position);
    void updateSelectionMove(const QPointF& position);
    void finishSelectionMove();
    void cancelSelectionMove();
    void redrawCurrentStroke();
    void renderCurrentStroke();
    QVector<Layer> m_layers;
    QSize m_canvasSize=QSize(1200,800);
    QImage m_strokeBase, m_mask, m_texture;
    QVector<StrokePoint> m_points;
    BrushPreset m_preset;
    BrushRenderOptions m_options;
    bool m_drawing=false;
    bool m_selectionMode=false;
    bool m_selectionMoveMode=false;
    bool m_movingSelection=false;
    QPointF m_moveAnchor;
    QRect m_moveOriginalRect;
    QPoint m_moveOffset;
    QImage m_moveImage;
    DocumentState m_moveBeforeState;
    bool m_eraserMode=false;
    int m_pressureSensitivity=100;
    bool m_selecting=false;
    bool m_hasSelection=false;
    QRectF m_selectionRect;
    QPointF m_selectionAnchor;
    bool m_tabletActive=false;
    bool m_redrawPending=false;
    qreal m_zoom=1.0;
    QPointF m_pan;
    bool m_spacePressed=false;
    bool m_panning=false;
    QPointF m_lastPanPosition;
    int m_activeLayer=0;
    QVector<DocumentState> m_undoStack;
    QVector<DocumentState> m_redoStack;
    static constexpr int HistoryLimit=30;
};
