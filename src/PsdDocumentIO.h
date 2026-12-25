#pragma once

#include <QImage>
#include <QSize>
#include <QString>
#include <QVector>

struct PsdLayerData {
    QString name;
    QImage image;
    bool visible = true;
    int opacity = 100;
    QString blendMode = "Normal";
};

class PsdDocumentIO {
public:
    static bool load(const QString& path, QSize& canvasSize,
                     QVector<PsdLayerData>& layers, QString& error);
    static bool save(const QString& path, const QSize& canvasSize,
                     const QVector<PsdLayerData>& layers,
                     const QImage& mergedImage, QString& error);
};
