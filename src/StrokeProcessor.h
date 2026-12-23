#pragma once
#include "BrushPreset.h"
#include <QPointF>
#include <QVector>

struct StrokePoint {
    QPointF position;
    float pressure = 1.0f;
    qint64 timestampMs = 0;
};

class StrokeProcessor {
public:
    // Exponential position filter. Amount 0 means raw input; larger values
    // smooth more but add latency. This is our own adjustable stabilizer.
    static QVector<StrokePoint> stabilize(const QVector<StrokePoint>& raw, float amount);
    // Distance-based resampling makes dab spacing less dependent on event rate.
    static QVector<StrokePoint> resample(const QVector<StrokePoint>& input,
                                         float spacingPixels);
};
