#include "BrushEngine.h"
#include <QtMath>
#include <cmath>

namespace {
float c01(float v) { return qBound(0.0f, v, 1.0f); }
float luminance(const QColor& c) { return (0.2126f*c.redF()+0.7152f*c.greenF()+0.0722f*c.blueF()); }
float sampleMask(const QImage& image, float u, float v) {
    if (image.isNull()) {
        const float dx=(u-.5f)*2.0f, dy=(v-.5f)*2.0f;
        const float r=std::sqrt(dx*dx+dy*dy);
        return c01((1.0f-r)*8.0f);
    }
    const int x=qBound(0,int(u*image.width()),image.width()-1);
    const int y=qBound(0,int(v*image.height()),image.height()-1);
    const QColor c=image.pixelColor(x,y);
    if (c.alpha()<255) return c.alphaF() * (luminance(c)>0.0001f ? luminance(c) : 1.0f);
    return luminance(c);
}
float sampleTexture(const QImage& image, float u, float v) {
    if (image.isNull()) return 1.0f;
    const int x=(int(u*image.width())%image.width()+image.width())%image.width();
    const int y=(int(v*image.height())%image.height()+image.height())%image.height();
    return luminance(image.pixelColor(x,y));
}
}

void BrushEngine::renderStroke(QImage& target, const QVector<StrokePoint>& points,
                               const BrushPreset& preset, const BrushRenderOptions& options,
                               const QImage& brushMask, const QImage& texture)
{
    if (target.isNull() || points.isEmpty()) return;
    if (target.format()!=QImage::Format_ARGB32) target=target.convertToFormat(QImage::Format_ARGB32);
    QVector<StrokePoint> processed=StrokeProcessor::stabilize(points,preset.stabilization);
    const float nominal=qMax(0.5f,preset.baseSize);
    const float spacing=qMax(0.5f,nominal*qBound(0.02f,preset.spacing,2.0f));
    processed=StrokeProcessor::resample(processed,spacing);
    for (const StrokePoint& pt : processed) {
        const float pressure=std::pow(c01(pt.pressure),qBound(0.1f,preset.pressureGamma,4.0f));
        const float sizeFactor=preset.pressureAffectsSize ? qMax(preset.minSize/nominal,pressure) : 1.0f;
        float alpha=preset.depth/100.0f;
        if (preset.pressureAffectsOpacity) alpha*=pressure;
        alpha=qBound(preset.minOpacity/100.0f,alpha,preset.maxOpacity/100.0f);
        stamp(target,pt.position,qMax(0.5f,nominal*sizeFactor),alpha,preset,options,brushMask,texture);
    }
}

void BrushEngine::stamp(QImage& target,const QPointF& center,float diameter,float opacity,
                        const BrushPreset& preset,const BrushRenderOptions& options,
                        const QImage& mask,const QImage& texture)
{
    const float r=qMax(.5f,diameter*.5f);
    const int l=qMax(0,int(std::floor(center.x()-r))), t=qMax(0,int(std::floor(center.y()-r)));
    const int rr=qMin(target.width()-1,int(std::ceil(center.x()+r)));
    const int bb=qMin(target.height()-1,int(std::ceil(center.y()+r)));
    if(l>rr||t>bb) return;
    const float base=c01(opacity*options.opacity*options.color.alphaF());
    const float formMix=c01(preset.brushFormAmount/100.0f);
    const float texMix=c01(preset.textureAmount/100.0f);
    for(int y=t;y<=bb;++y) {
        QRgb* row=reinterpret_cast<QRgb*>(target.scanLine(y));
        for(int x=l;x<=rr;++x) {
            const float u=(x+.5f-(center.x()-r))/(2*r), v=(y+.5f-(center.y()-r))/(2*r);
            const float circle=sampleMask(QImage(),u,v);
            const float form=sampleMask(mask,u,v);
            const float coverage=mask.isNull()?circle:circle*(1-formMix)+form*formMix;
            const float tex=sampleTexture(texture,u,v);
            const float a=c01(base*coverage*((1-texMix)+texMix*tex));
            if(a<=0.0001f) continue;
            const QColor dst=QColor::fromRgba(row[x]);
            if(preset.preserveOpacity) {
                if(dst.alphaF()<=0.0001f) continue;
                const float mix=a;
                row[x]=qRgba(qRound(options.color.redF()*mix*255+dst.redF()*(1-mix)*255),
                             qRound(options.color.greenF()*mix*255+dst.greenF()*(1-mix)*255),
                             qRound(options.color.blueF()*mix*255+dst.blueF()*(1-mix)*255),
                             dst.alpha());
            } else {
                const float outA=a+dst.alphaF()*(1-a);
                if(outA<=0.0001f) continue;
                const float dw=dst.alphaF()*(1-a);
                row[x]=qRgba(qBound(0,qRound((options.color.redF()*a+dst.redF()*dw)/outA*255),255),
                             qBound(0,qRound((options.color.greenF()*a+dst.greenF()*dw)/outA*255),255),
                             qBound(0,qRound((options.color.blueF()*a+dst.blueF()*dw)/outA*255),255),
                             qBound(0,qRound(outA*255),255));
            }
        }
    }
}
