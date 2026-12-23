#pragma once
#include <QString>
#include <QColor>

// Independent application model. SAI-named source fields are retained where
// observed in SAI 1.1.0 preset files; unknown rendering semantics stay explicit.
struct BrushPreset {
    QString name = "Basic Pen";
    QString sourceFile;
    float baseSize = 12.0f;
    float depth = 100.0f;
    bool pressureAffectsOpacity = true;
    bool pressureAffectsSize = true;
    bool pressureAffectsBlend = false;
    float pressureFeel = 100.0f;
    float minSize = 1.0f;
    float minOpacity = 0.0f;
    float maxOpacity = 100.0f;
    float brushFormAmount = 0.0f;
    float textureAmount = 0.0f;
    int quality = 1;
    float blend = 0.0f;
    float water = 0.0f;
    float stretch = 0.0f;
    float smoothing = 0.0f;
    float edgeHardness = 0.0f;
    bool preserveOpacity = false;
    QString brushFormResource;
    QString textureResource;

    // Studio controls; these are our own provisional controls, not SAI values.
    float spacing = 0.025f;
    float pressureGamma = 1.0f;
    float stabilization = 0.18f;

    static BrushPreset fromIniFile(const QString &path);
    static BrushPreset fromSimpleIni(const QString &path);
};
