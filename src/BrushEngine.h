#pragma once
#include "BrushPreset.h"
#include "StrokeProcessor.h"
#include <QImage>
#include <QRect>

struct BrushRenderOptions {
    QColor color = Qt::black;
    float opacity = 1.0f;
    bool erase = false;
};

class BrushEngine {
public:
    static void renderStroke(QImage& target, const QVector<StrokePoint>& points,
                             const BrushPreset& preset, const BrushRenderOptions& options,
                             const QImage& brushMask = QImage(),
                             const QImage& texture = QImage(),
                             const QRect& clipRect = QRect());
private:
    static void stamp(QImage& target, const QPointF& center, float diameter, float opacity,
                      const BrushPreset& preset, const BrushRenderOptions& options,
                      const QImage& mask, const QImage& texture);
};
