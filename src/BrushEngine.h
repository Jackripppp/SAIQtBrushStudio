#pragma once
#include "BrushPreset.h"
#include "StrokeProcessor.h"
#include <QImage>

struct BrushRenderOptions {
    QColor color = Qt::black;
    float opacity = 1.0f;
};

class BrushEngine {
public:
    // Draw one input segment directly into the canvas. The retained distance
    // keeps dab spacing continuous between tablet events.
    static void renderSegment(QImage& target, const StrokePoint& from,
                              const StrokePoint& to, float& distanceSinceLastDab,
                              bool firstPoint, bool finalPoint,
                              const BrushPreset& preset, const BrushRenderOptions& options,
                              const QImage& brushMask = QImage(),
                              const QImage& texture = QImage());
    static void renderStroke(QImage& target, const QVector<StrokePoint>& points,
                             const BrushPreset& preset, const BrushRenderOptions& options,
                             const QImage& brushMask = QImage(),
                             const QImage& texture = QImage());
private:
    static void stamp(QImage& target, const QPointF& center, float diameter, float opacity,
                      const BrushPreset& preset, const BrushRenderOptions& options,
                      const QImage& mask, const QImage& texture);
};
