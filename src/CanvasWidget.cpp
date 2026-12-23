#include "CanvasWidget.h"
#include <QPainter>
#include <QMouseEvent>
#include <QTabletEvent>
#include <QDateTime>
#include <QLineF>
#include <QFileInfo>
#include <QTimer>
#include <QFileInfo>

CanvasWidget::CanvasWidget(QWidget* parent):QWidget(parent)
{
    setAttribute(Qt::WA_TabletTracking);
    setMouseTracking(true);
    setMinimumSize(640,420);
    Layer base;
    base.name="Background";
    base.image=QImage(m_canvasSize,QImage::Format_ARGB32);
    base.image.fill(Qt::white);
    m_layers.push_back(base);
    m_options.color=Qt::black;
}
QPointF CanvasWidget::canvasPoint(const QPointF& p) const
{
    const QPointF offset((width()-m_canvasSize.width())*.5,(height()-m_canvasSize.height())*.5);
    return p-offset;
}
QImage CanvasWidget::compositeImage() const
{
    QImage result(m_canvasSize,QImage::Format_ARGB32);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    for(const Layer& layer:m_layers) {
        if(!layer.visible || layer.image.isNull() || layer.opacity<=0) continue;
        painter.setOpacity(qBound(0,layer.opacity,100)/100.0);
        painter.drawImage(0,0,layer.image);
    }
    painter.end();
    return result;
}
QVector<LayerInfo> CanvasWidget::layerInfo() const
{
    QVector<LayerInfo> result;
    result.reserve(m_layers.size());
    for(const Layer& layer:m_layers) result.push_back({layer.name,layer.visible,layer.opacity});
    return result;
}
void CanvasWidget::paintEvent(QPaintEvent*)
{
    QPainter painter(this); painter.fillRect(rect(),QColor(65,67,72));
    const QPoint topLeft((width()-m_canvasSize.width())/2,(height()-m_canvasSize.height())/2);
    painter.fillRect(QRect(topLeft,m_canvasSize),Qt::white);
    painter.drawImage(topLeft,compositeImage());
    painter.setPen(QPen(QColor(25,25,25),1)); painter.drawRect(QRect(topLeft,m_canvasSize).adjusted(0,0,-1,-1));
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
    if(m_strokeBase.isNull() || m_points.isEmpty() || m_activeLayer<0 || m_activeLayer>=m_layers.size()) return;
    m_layers[m_activeLayer].image=m_strokeBase;
    BrushEngine::renderStroke(m_layers[m_activeLayer].image,m_points,m_preset,m_options,m_mask,m_texture);
    update();
}
void CanvasWidget::redrawCurrentStroke()
{
    if(m_redrawPending) return;
    m_redrawPending=true;
    QTimer::singleShot(16,this,[this]() {
        m_redrawPending=false;
        if(m_drawing) renderCurrentStroke();
    });
}
void CanvasWidget::mousePressEvent(QMouseEvent* e)
{
    if(m_tabletActive || e->source()!=Qt::MouseEventNotSynthesized) { e->ignore(); return; }
    if(e->button()!=Qt::LeftButton || m_activeLayer<0 || m_activeLayer>=m_layers.size()) return;
    m_drawing=true; m_points.clear(); m_strokeBase=m_layers[m_activeLayer].image;
    addPoint(canvasPoint(e->position()),1.0f,QDateTime::currentMSecsSinceEpoch());
}
void CanvasWidget::mouseMoveEvent(QMouseEvent* e)
{
    if(m_tabletActive || e->source()!=Qt::MouseEventNotSynthesized) { e->ignore(); return; }
    if(m_drawing && (e->buttons()&Qt::LeftButton))
        addPoint(canvasPoint(e->position()),1.0f,QDateTime::currentMSecsSinceEpoch());
}
void CanvasWidget::mouseReleaseEvent(QMouseEvent* e)
{
    if(m_tabletActive || e->source()!=Qt::MouseEventNotSynthesized) { e->ignore(); return; }
    if(!m_drawing || e->button()!=Qt::LeftButton) return;
    addPoint(canvasPoint(e->position()),1.0f,QDateTime::currentMSecsSinceEpoch());
    renderCurrentStroke(); m_redrawPending=false; m_drawing=false;
    pushUndoState(captureState(true)); m_strokeBase=QImage(); emit strokeChanged();
}
void CanvasWidget::tabletEvent(QTabletEvent* e)
{
    const float pressure=e->pressure()>0?float(e->pressure()):0.01f;
    if(e->type()==QEvent::TabletPress) {
        if(m_activeLayer<0 || m_activeLayer>=m_layers.size()) { e->ignore(); return; }
        m_tabletActive=true; m_drawing=true; m_points.clear(); m_strokeBase=m_layers[m_activeLayer].image;
        addPoint(canvasPoint(e->position()),pressure,e->timestamp()); e->accept(); return;
    }
    if(e->type()==QEvent::TabletMove && m_drawing) {
        addPoint(canvasPoint(e->position()),pressure,e->timestamp()); e->accept(); return;
    }
    if(e->type()==QEvent::TabletRelease && m_drawing) {
        addPoint(canvasPoint(e->position()),pressure,e->timestamp());
        renderCurrentStroke(); m_redrawPending=false; m_drawing=false; m_tabletActive=false;
        pushUndoState(captureState(true)); m_strokeBase=QImage(); emit strokeChanged(); e->accept(); return;
    }
    if(e->type()==QEvent::TabletRelease) m_tabletActive=false;
    e->ignore();
}
CanvasWidget::DocumentState CanvasWidget::captureState(bool restoreStrokeBase) const
{
    DocumentState state; state.layers=m_layers; state.activeLayer=m_activeLayer;
    if(restoreStrokeBase && !m_strokeBase.isNull() && m_activeLayer>=0 && m_activeLayer<state.layers.size())
        state.layers[m_activeLayer].image=m_strokeBase;
    return state;
}
void CanvasWidget::pushUndoState(const DocumentState& state)
{
    if(state.layers.isEmpty()) return;
    m_undoStack.push_back(state);
    if(m_undoStack.size()>HistoryLimit) m_undoStack.remove(0,m_undoStack.size()-HistoryLimit);
    m_redoStack.clear();
}
bool CanvasWidget::openImage(const QString& path)
{
    if(m_drawing) return false;
    QImage loaded(path); if(loaded.isNull()) return false;
    pushUndoState(captureState());
    Layer layer; layer.name=QFileInfo(path).completeBaseName(); if(layer.name.isEmpty()) layer.name="Layer 1";
    layer.image=loaded.convertToFormat(QImage::Format_ARGB32).copy();
    m_canvasSize=layer.image.size(); m_layers.clear(); m_layers.push_back(layer); m_activeLayer=0;
    update(); emit layersChanged(); return true;
}
bool CanvasWidget::saveImage(const QString& path) const { return compositeImage().save(path); }
void CanvasWidget::undo()
{
    if(m_drawing || m_undoStack.isEmpty()) return;
    m_redoStack.push_back(captureState());
    if(m_redoStack.size()>HistoryLimit) m_redoStack.remove(0,m_redoStack.size()-HistoryLimit);
    const DocumentState state=m_undoStack.takeLast();
    m_layers=state.layers; m_activeLayer=qBound(0,state.activeLayer,m_layers.size()-1);
    if(!m_layers.isEmpty()) m_canvasSize=m_layers.first().image.size();
    update(); emit layersChanged(); emit strokeChanged();
}
void CanvasWidget::redo()
{
    if(m_drawing || m_redoStack.isEmpty()) return;
    m_undoStack.push_back(captureState());
    if(m_undoStack.size()>HistoryLimit) m_undoStack.remove(0,m_undoStack.size()-HistoryLimit);
    const DocumentState state=m_redoStack.takeLast();
    m_layers=state.layers; m_activeLayer=qBound(0,state.activeLayer,m_layers.size()-1);
    if(!m_layers.isEmpty()) m_canvasSize=m_layers.first().image.size();
    update(); emit layersChanged(); emit strokeChanged();
}
void CanvasWidget::clearCanvas()
{
    if(m_drawing || m_activeLayer<0 || m_activeLayer>=m_layers.size()) return;
    pushUndoState(captureState());
    m_layers[m_activeLayer].image.fill(Qt::transparent);
    if(m_layers.size()==1) m_layers[m_activeLayer].image.fill(Qt::white);
    update(); emit strokeChanged();
}
void CanvasWidget::setActiveLayer(int index)
{
    if(m_drawing || index<0 || index>=m_layers.size() || index==m_activeLayer) return;
    m_activeLayer=index; emit layersChanged();
}
void CanvasWidget::addLayer()
{
    if(m_drawing) return;
    pushUndoState(captureState());
    Layer layer; layer.name=QString("Layer %1").arg(m_layers.size()+1);
    layer.image=QImage(m_canvasSize,QImage::Format_ARGB32); layer.image.fill(Qt::transparent);
    m_layers.push_back(layer); m_activeLayer=m_layers.size()-1;
    update(); emit layersChanged();
}
void CanvasWidget::deleteActiveLayer()
{
    if(m_drawing || m_layers.size()<=1 || m_activeLayer<0 || m_activeLayer>=m_layers.size()) return;
    pushUndoState(captureState());
    m_layers.removeAt(m_activeLayer); m_activeLayer=qBound(0,m_activeLayer,m_layers.size()-1);
    update(); emit layersChanged();
}
void CanvasWidget::renameLayer(int index,const QString& name)
{
    if(m_drawing || index<0 || index>=m_layers.size() || name.trimmed().isEmpty() || m_layers[index].name==name.trimmed()) return;
    pushUndoState(captureState()); m_layers[index].name=name.trimmed(); emit layersChanged();
}
void CanvasWidget::setLayerVisible(int index,bool visible)
{
    if(m_drawing || index<0 || index>=m_layers.size() || m_layers[index].visible==visible) return;
    pushUndoState(captureState()); m_layers[index].visible=visible; update(); emit layersChanged();
}
void CanvasWidget::setLayerOpacity(int index,int opacity)
{
    if(m_drawing || index<0 || index>=m_layers.size()) return;
    opacity=qBound(0,opacity,100); if(m_layers[index].opacity==opacity) return;
    pushUndoState(captureState()); m_layers[index].opacity=opacity; update(); emit layersChanged();
}
void CanvasWidget::moveLayer(int index,int direction)
{
    if(m_drawing || index<0 || index>=m_layers.size()) return;
    const int target=index+(direction>0?1:-1); if(target<0 || target>=m_layers.size()) return;
    pushUndoState(captureState()); m_layers.swapItemsAt(index,target);
    if(m_activeLayer==index) m_activeLayer=target; else if(m_activeLayer==target) m_activeLayer=index;
    update(); emit layersChanged();
}
void CanvasWidget::mergeLayerDown(int index)
{
    if(m_drawing || index<=0 || index>=m_layers.size()) return;
    pushUndoState(captureState());
    Layer& below=m_layers[index-1]; const Layer& above=m_layers[index];
    if(above.visible && above.opacity>0) {
        QPainter painter(&below.image); painter.setOpacity(above.opacity/100.0); painter.drawImage(0,0,above.image);
    }
    m_layers.removeAt(index); m_activeLayer=qMax(0,index-1);
    update(); emit layersChanged();
}
