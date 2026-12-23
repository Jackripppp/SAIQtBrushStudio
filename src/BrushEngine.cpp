#include "BrushEngine.h"
#include <QtMath>
#include <cmath>

namespace {
float c01(float v) { return qBound(0.0f, v, 1.0f); }
float luminance(const QColor& c) { return (0.2126f*c.redF()+0.7152f*c.greenF()+0.0722f*c.blueF()); }
float smoothStep(float a,float b,float x) {
    const float t=c01((x-a)/(b-a));
    return t*t*(3.0f-2.0f*t);
}
float sampleMask(const QImage& image, float u, float v) {
    if (image.isNull()) {
        const float dx=(u-.5f)*2.0f, dy=(v-.5f)*2.0f;
        const float r=std::sqrt(dx*dx+dy*dy);
        return 1.0f-smoothStep(0.70f,1.0f,r);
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
float pointPressure(const StrokePoint& p,const BrushPreset& preset) {
    return std::pow(c01(p.pressure),qBound(0.1f,preset.pressureGamma,4.0f));
}
float pointDiameter(const StrokePoint& p,const BrushPreset& preset) {
    const float nominal=qMax(0.5f,preset.baseSize);
    const float pressure=pointPressure(p,preset);
    const float factor=preset.pressureAffectsSize ? qMax(preset.minSize/nominal,pressure) : 1.0f;
    return qMax(0.5f,nominal*factor);
}
float pointOpacity(const StrokePoint& p,const BrushPreset& preset,const BrushRenderOptions& options) {
    const float pressure=pointPressure(p,preset);
    float alpha=preset.depth/100.0f;
    if (preset.pressureAffectsOpacity) alpha*=pressure;
    alpha=qBound(preset.minOpacity/100.0f,alpha,preset.maxOpacity/100.0f);
    return c01(alpha*options.opacity*options.color.alphaF());
}
}

void BrushEngine::renderSegment(QImage& target,const StrokePoint& from,const StrokePoint& to,
                                float& distanceSinceLastDab,bool firstPoint,bool finalPoint,
                                const BrushPreset& preset,const BrushRenderOptions& options,
                                const QImage& brushMask,const QImage& texture)
{
    if (target.isNull()) return;
    if (target.format()!=QImage::Format_ARGB32) target=target.convertToFormat(QImage::Format_ARGB32);
    const float spacing=qMax(0.5f,qMax(0.5f,preset.baseSize)*qBound(0.02f,preset.spacing,2.0f));

    if (firstPoint) {
        stamp(target,to.position,pointDiameter(to,preset),pointOpacity(to,preset,options),
              preset,options,brushMask,texture);
        distanceSinceLastDab=0.0f;
        return;
    }

    const QPointF delta=to.position-from.position;
    const float length=float(std::hypot(delta.x(),delta.y()));
    if (length<0.0001f) return;

    float travelled=spacing-distanceSinceLastDab;
    while (travelled<=length) {
        const float t=travelled/length;
        StrokePoint sample;
        sample.position=from.position+delta*t;
        sample.pressure=from.pressure+(to.pressure-from.pressure)*t;
        sample.timestampMs=from.timestampMs+qint64((to.timestampMs-from.timestampMs)*t);
        stamp(target,sample.position,pointDiameter(sample,preset),
              pointOpacity(sample,preset,options),preset,options,brushMask,texture);
        travelled+=spacing;
    }
    distanceSinceLastDab+=length;
    while (distanceSinceLastDab>=spacing) distanceSinceLastDab-=spacing;

    if (finalPoint && distanceSinceLastDab>spacing*0.25f) {
        stamp(target,to.position,pointDiameter(to,preset),pointOpacity(to,preset,options),
              preset,options,brushMask,texture);
        distanceSinceLastDab=0.0f;
    }
}

void BrushEngine::renderStroke(QImage& target,const QVector<StrokePoint>& points,
                               const BrushPreset& preset,const BrushRenderOptions& options,
                               const QImage& brushMask,const QImage& texture)
{
    if (points.isEmpty()) return;
    float carry=0.0f;
    for (int i=0;i<points.size();++i) {
        const StrokePoint& from=(i==0)?points[i]:points[i-1];
        renderSegment(target,from,points[i],carry,i==0,i==points.size()-1,
                      preset,options,brushMask,texture);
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
    const float base=c01(opacity);
    const float formMix=c01(preset.brushFormAmount/100.0f);
    const float texMix=c01(preset.textureAmount/100.0f);
    const int colorR=options.color.red(), colorG=options.color.green(), colorB=options.color.blue();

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

            const QRgb dst=row[x];
            const int dr=qRed(dst), dg=qGreen(dst), db=qBlue(dst), da=qAlpha(dst);
            if(preset.preserveOpacity) {
                if(da==0) continue;
                const float inv=1.0f-a;
                row[x]=qRgba(qBound(0,qRound(colorR*a+dr*inv),255),
                             qBound(0,qRound(colorG*a+dg*inv),255),
                             qBound(0,qRound(colorB*a+db*inv),255),da);
            } else {
                const float dstA=da/255.0f;
                const float outA=a+dstA*(1.0f-a);
                if(outA<=0.0001f) continue;
                const float dstWeight=dstA*(1.0f-a);
                row[x]=qRgba(qBound(0,qRound((colorR*a+dr*dstWeight)/outA),255),
                             qBound(0,qRound((colorG*a+dg*dstWeight)/outA),255),
                             qBound(0,qRound((colorB*a+db*dstWeight)/outA),255),
                             qBound(0,qRound(outA*255.0f),255));
            }
        }
    }
}
