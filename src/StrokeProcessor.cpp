#include "StrokeProcessor.h"
#include <QtMath>
#include <QLineF>
#include <cmath>

QVector<StrokePoint> StrokeProcessor::stabilize(const QVector<StrokePoint>& raw, float amount)
{
    if (raw.size() < 2 || amount <= 0.001f) return raw;
    amount = qBound(0.0f, amount, 0.95f);
    QVector<StrokePoint> out; out.reserve(raw.size());
    StrokePoint filtered = raw.front(); out.push_back(filtered);
    for (int i = 1; i < raw.size(); ++i) {
        const float p = 1.0f - amount;
        filtered.position = filtered.position * amount + raw[i].position * p;
        filtered.pressure = filtered.pressure * amount + raw[i].pressure * p;
        filtered.timestampMs = raw[i].timestampMs;
        out.push_back(filtered);
    }
    // Anchor the endpoint so the stroke reaches the actual pointer-up position.
    out.back() = raw.back();
    return out;
}

QVector<StrokePoint> StrokeProcessor::resample(const QVector<StrokePoint>& input, float spacing)
{
    if (input.size() < 2 || spacing <= 0.1f) return input;
    QVector<StrokePoint> out; out.reserve(input.size() * 2); out.push_back(input.front());
    QPointF last = input.front().position;
    float carry = 0.0f;
    for (int i = 1; i < input.size(); ++i) {
        const StrokePoint a = input[i - 1], b = input[i];
        const QPointF d = b.position - a.position;
        const float len = float(std::hypot(d.x(), d.y()));
        if (len < 0.0001f) continue;
        float travelled = spacing - carry;
        while (travelled <= len) {
            const float t = travelled / len;
            StrokePoint q;
            q.position = a.position + d * t;
            q.pressure = a.pressure + (b.pressure - a.pressure) * t;
            q.timestampMs = a.timestampMs + qint64((b.timestampMs - a.timestampMs) * t);
            out.push_back(q);
            last = q.position;
            travelled += spacing;
        }
        carry = len - (travelled - spacing);
    }
    if (out.isEmpty() || QLineF(out.back().position, input.back().position).length() > 0.01)
        out.push_back(input.back());
    Q_UNUSED(last);
    return out;
}
