#include "CanvasWidget.h"
#include <QPainter>
#include <QMouseEvent>
#include <QTabletEvent>
#include <QDateTime>
#include <QLineF>
#include <QFileInfo>
#include <QtMath>
#include <cmath>

CanvasWidget::CanvasWidget(QWidget* parent):QWidget(parent),m_image(1200,800,QImage::Format_ARGB32)
{
    setAttribute(Qt::WA_TabletTracking);
    setMouseTracking(true);
    setMinimumSize(640,420);
    m_image.fill(Qt::white);
    m_options.color=Qt::black;
}
QPointF CanvasWidget::canvasPoint(const QPointF& p) const
{
    const QSizeF scaled=m_image.size();
    const QPointF offset((width()-scaled.width())*.5,(height()-scaled.height())*.5);
    return p-offset;
}
void CanvasWidget::paintEvent(QPaintEvent*)
{
    QPainter painter(this); painter.fillRect(rect(),QColor(65,67,72));
    const QPoint topLeft((width()-m_image.width())/2,(height()-m_image.height())/2);
    painter.fillRect(QRect(topLeft,m_image.size()),Qt::white);
    painter.drawImage(topLeft,m_image);
    painter.setPen(QPen(QColor(25,25,25),1)); painter.drawRect(QRect(topLeft,m_image.size()).adjusted(0,0,-1,-1));
}
void CanvasWidget::addPoint(const QPointF& pos,float pressure,qint64 time,bool finalPoint)
{
    StrokePoint point;
    point.position=pos;
    point.pressure=qBound(0.01f,pressure,1.0f);
    point.timestampMs=time;

    const bool firstPoint=m_points.isEmpty();
    if (!firstPoint && QLineF(m_points.back().position,point.position).length()<0.05) {
        if (!finalPoint) return;
        point.position=m_points.back().position;
    }

    const StrokePoint previous=firstPoint ? point : m_points.back();
    m_points.push_back(point);
    BrushEngine::renderSegment(m_image,previous,point,m_distanceSinceLastDab,
                               firstPoint,finalPoint,m_preset,m_options,m_mask,m_texture);

    const QPoint offset((width()-m_image.width())/2,(height()-m_image.height())/2);
    const float radius=qMax(2.0f,m_preset.baseSize*0.75f)+2.0f;
    const qreal left=qMin(previous.position.x(),point.position.x())-radius+offset.x();
    const qreal top=qMin(previous.position.y(),point.position.y())-radius+offset.y();
    const qreal right=qMax(previous.position.x(),point.position.x())+radius+offset.x();
    const qreal bottom=qMax(previous.position.y(),point.position.y())+radius+offset.y();
    update(QRect(int(std::floor(left)),int(std::floor(top)),
                 int(std::ceil(right-left))+1,int(std::ceil(bottom-top))+1));
}
void CanvasWidget::mousePressEvent(QMouseEvent* e)
{
    if (m_tabletActive || e->source() != Qt::MouseEventNotSynthesized) {
        e->ignore();
        return;
    }
    if(e->button()!=Qt::LeftButton) return;
    m_drawing=true;
    m_points.clear();
    m_distanceSinceLastDab=0.0f;
    addPoint(canvasPoint(e->position()),1.0f,QDateTime::currentMSecsSinceEpoch());
}
void CanvasWidget::mouseMoveEvent(QMouseEvent* e)
{
    if (m_tabletActive || e->source() != Qt::MouseEventNotSynthesized) {
        e->ignore();
        return;
    }
    if(m_drawing && (e->buttons()&Qt::LeftButton))
        addPoint(canvasPoint(e->position()),1.0f,QDateTime::currentMSecsSinceEpoch());
}
void CanvasWidget::mouseReleaseEvent(QMouseEvent* e)
{
    if (m_tabletActive || e->source() != Qt::MouseEventNotSynthesized) {
        e->ignore();
        return;
    }
    if(!m_drawing || e->button()!=Qt::LeftButton) return;
    addPoint(canvasPoint(e->position()),1.0f,QDateTime::currentMSecsSinceEpoch(),true);
    m_drawing=false;
    m_points.clear();
    emit strokeChanged();
}
void CanvasWidget::tabletEvent(QTabletEvent* e)
{
    const float pressure=e->pressure()>0?float(e->pressure()):0.01f;
    if(e->type()==QEvent::TabletPress) {
        m_tabletActive=true;
        m_drawing=true;
        m_points.clear();
        m_distanceSinceLastDab=0.0f;
        addPoint(canvasPoint(e->position()),pressure,e->timestamp());
        e->accept();
        return;
    }
    if(e->type()==QEvent::TabletMove && m_drawing) {
        addPoint(canvasPoint(e->position()),pressure,e->timestamp());
        e->accept();
        return;
    }
    if(e->type()==QEvent::TabletRelease && m_drawing) {
        addPoint(canvasPoint(e->position()),pressure,e->timestamp(),true);
        m_drawing=false;
        m_tabletActive=false;
        m_points.clear();
        emit strokeChanged();
        e->accept();
        return;
    }
    if (e->type() == QEvent::TabletRelease) m_tabletActive = false;
    e->ignore();
}
bool CanvasWidget::openImage(const QString& path)
{
    QImage loaded(path); if(loaded.isNull()) return false;
    m_image=loaded.convertToFormat(QImage::Format_ARGB32); m_image=m_image.copy(); update(); return true;
}
bool CanvasWidget::saveImage(const QString& path) const { return m_image.save(path); }
void CanvasWidget::clearCanvas() { m_image.fill(Qt::white); update(); emit strokeChanged(); }
