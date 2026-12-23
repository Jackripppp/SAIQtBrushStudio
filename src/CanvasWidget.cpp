#include "CanvasWidget.h"
#include <QPainter>
#include <QMouseEvent>
#include <QTabletEvent>
#include <QDateTime>
#include <QLineF>
#include <QFileInfo>
#include <QTimer>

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
void CanvasWidget::addPoint(const QPointF& pos,float pressure,qint64 time)
{
    StrokePoint p; p.position=pos; p.pressure=qBound(0.01f,pressure,1.0f); p.timestampMs=time;
    if(!m_points.isEmpty() && QLineF(m_points.back().position,p.position).length()<0.25)
        m_points.back()=p;
    else
        m_points.push_back(p);
    redrawCurrentStroke();
}
void CanvasWidget::renderCurrentStroke()
{
    if (m_strokeBase.isNull() || m_points.isEmpty()) return;
    m_image=m_strokeBase;
    BrushEngine::renderStroke(m_image,m_points,m_preset,m_options,m_mask,m_texture);
    update();
}
void CanvasWidget::redrawCurrentStroke()
{
    // Coalesce high-frequency tablet events instead of replaying the entire
    // stroke for every packet. The final point is rendered synchronously on release.
    if (m_redrawPending) return;
    m_redrawPending=true;
    QTimer::singleShot(16,this,[this]() {
        m_redrawPending=false;
        if (m_drawing) renderCurrentStroke();
    });
}
void CanvasWidget::mousePressEvent(QMouseEvent* e)
{
    if (m_tabletActive || e->source()!=Qt::MouseEventNotSynthesized) { e->ignore(); return; }
    if(e->button()!=Qt::LeftButton) return;
    m_drawing=true; m_points.clear(); m_strokeBase=m_image;
    addPoint(canvasPoint(e->position()),1.0f,QDateTime::currentMSecsSinceEpoch());
}
void CanvasWidget::mouseMoveEvent(QMouseEvent* e)
{
    if (m_tabletActive || e->source()!=Qt::MouseEventNotSynthesized) { e->ignore(); return; }
    if(m_drawing && (e->buttons()&Qt::LeftButton))
        addPoint(canvasPoint(e->position()),1.0f,QDateTime::currentMSecsSinceEpoch());
}
void CanvasWidget::mouseReleaseEvent(QMouseEvent* e)
{
    if (m_tabletActive || e->source()!=Qt::MouseEventNotSynthesized) { e->ignore(); return; }
    if(!m_drawing || e->button()!=Qt::LeftButton) return;
    addPoint(canvasPoint(e->position()),1.0f,QDateTime::currentMSecsSinceEpoch());
    renderCurrentStroke();
    m_redrawPending=false;
    m_drawing=false; pushUndoState(m_strokeBase); m_strokeBase=QImage(); emit strokeChanged();
}
void CanvasWidget::tabletEvent(QTabletEvent* e)
{
    const float pressure=e->pressure()>0?float(e->pressure()):0.01f;
    if(e->type()==QEvent::TabletPress) {
        m_tabletActive=true;
        m_drawing=true; m_points.clear(); m_strokeBase=m_image;
        addPoint(canvasPoint(e->position()),pressure,e->timestamp()); e->accept(); return;
    }
    if(e->type()==QEvent::TabletMove && m_drawing) {
        addPoint(canvasPoint(e->position()),pressure,e->timestamp()); e->accept(); return;
    }
    if(e->type()==QEvent::TabletRelease && m_drawing) {
        addPoint(canvasPoint(e->position()),pressure,e->timestamp());
        renderCurrentStroke();
        m_redrawPending=false;
        m_drawing=false; m_tabletActive=false; pushUndoState(m_strokeBase); m_strokeBase=QImage(); emit strokeChanged(); e->accept(); return;
    }
    if (e->type()==QEvent::TabletRelease) m_tabletActive=false;
    e->ignore();
}
bool CanvasWidget::openImage(const QString& path)
{
    QImage loaded(path); if(loaded.isNull()) return false;
    pushUndoState(m_image);
    m_redoStack.clear();
    m_image=loaded.convertToFormat(QImage::Format_ARGB32); m_image=m_image.copy(); update(); return true;
}
bool CanvasWidget::saveImage(const QString& path) const { return m_image.save(path); }
void CanvasWidget::pushUndoState(const QImage& image)
{
    if (image.isNull()) return;
    m_undoStack.push_back(image.copy());
    if (m_undoStack.size()>HistoryLimit) m_undoStack.remove(0,m_undoStack.size()-HistoryLimit);
    m_redoStack.clear();
}

void CanvasWidget::undo()
{
    if (m_drawing || m_undoStack.isEmpty()) return;
    m_redoStack.push_back(m_image.copy());
    if (m_redoStack.size()>HistoryLimit) m_redoStack.remove(0,m_redoStack.size()-HistoryLimit);
    m_image=m_undoStack.takeLast();
    update(); emit strokeChanged();
}

void CanvasWidget::redo()
{
    if (m_drawing || m_redoStack.isEmpty()) return;
    m_undoStack.push_back(m_image.copy());
    if (m_undoStack.size()>HistoryLimit) m_undoStack.remove(0,m_undoStack.size()-HistoryLimit);
    m_image=m_redoStack.takeLast();
    update(); emit strokeChanged();
}

void CanvasWidget::clearCanvas()
{
    if (m_drawing) return;
    pushUndoState(m_image);
    m_image.fill(Qt::white);
    update(); emit strokeChanged();
}
