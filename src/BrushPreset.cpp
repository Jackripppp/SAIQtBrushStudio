#include "BrushPreset.h"
#include <QSettings>
#include <QFileInfo>

BrushPreset BrushPreset::fromIniFile(const QString &path)
{
    QSettings s(path, QSettings::IniFormat);
    s.beginGroup("ToolParam");
    BrushPreset p;
    p.sourceFile = QFileInfo(path).fileName();
    p.name = s.value("name", QFileInfo(path).completeBaseName()).toString();
    auto num = [&s](const char *k, float d) {
        bool ok = false; const float v = s.value(k).toString().toFloat(&ok); return ok ? v : d;
    };
    auto flag = [&s](const char *k, bool d) {
        const QString v = s.value(k).toString().trimmed();
        if (v == "1" || v.compare("true", Qt::CaseInsensitive) == 0) return true;
        if (v == "0" || v.compare("false", Qt::CaseInsensitive) == 0) return false;
        return d;
    };
    p.baseSize = num("brsize", p.baseSize);
    p.depth = num("depth", p.depth);
    p.pressureAffectsOpacity = flag("f_prs2dp", p.pressureAffectsOpacity);
    p.pressureAffectsSize = flag("f_prs2sz", p.pressureAffectsSize);
    p.pressureAffectsBlend = flag("f_prs2bl", p.pressureAffectsBlend);
    p.pressureFeel = num("prsfeel", p.pressureFeel);
    p.minSize = num("szmin", p.minSize);
    p.minOpacity = num("dpmin", p.minOpacity);
    p.maxOpacity = num("dpmax", p.maxOpacity);
    p.brushFormAmount = num("bfval", p.brushFormAmount);
    p.textureAmount = num("txval", p.textureAmount);
    p.quality = int(num("quality", float(p.quality)));
    p.blend = num("blend", p.blend);
    p.water = num("water", p.water);
    p.stretch = num("stretch", p.stretch);
    p.smoothing = num("smooth", p.smoothing);
    p.edgeHardness = num("edgehdns", p.edgeHardness);
    p.preserveOpacity = flag("f_keepopac", p.preserveOpacity);
    p.brushFormResource = s.value("brfnam").toString();
    p.textureResource = s.value("texnam").toString();
    s.endGroup();
    return p;
}

BrushPreset BrushPreset::fromSimpleIni(const QString &path)
{
    QSettings s(path, QSettings::IniFormat);
    BrushPreset p;
    p.sourceFile = QFileInfo(path).fileName();
    p.name = s.value("Brush/name", QFileInfo(path).completeBaseName()).toString();
    p.baseSize = s.value("Brush/size", p.baseSize).toFloat();
    p.depth = s.value("Brush/opacity", p.depth).toFloat();
    p.spacing = s.value("Brush/spacing", p.spacing).toFloat();
    p.pressureGamma = s.value("Brush/pressureGamma", p.pressureGamma).toFloat();
    p.stabilization = s.value("Brush/stabilization", p.stabilization).toFloat();
    p.pressureAffectsSize = s.value("Brush/pressureSize", p.pressureAffectsSize).toBool();
    p.pressureAffectsOpacity = s.value("Brush/pressureOpacity", p.pressureAffectsOpacity).toBool();
    return p;
}
