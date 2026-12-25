#include "CanvasWidget.h"
#include "PsdDocumentIO.h"
#include <QPainter>
#include <QMouseEvent>
#include <QTabletEvent>
#include <QDateTime>
#include <QLineF>
#include <QFileInfo>
#include <QTimer>
#include <QWheelEvent>
#include <QKeyEvent>
#include <cmath>

CanvasWidget::CanvasWidget(QWidget* parent):QWidget(parent)
{
    setAttribute(Qt::WA_TabletTracking);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(640,420);
    Layer base;
    base.name="Background";
    base.image=QImage(m_canvasSize,QImage::Format_ARGB32);
    base.image.fill(Qt::white);
    m_layers.push_back(base);
    m_options.color=Qt::black;
}
QRectF CanvasWidget::canvasRect() const
{
    const QSizeF scaledSize(m_canvasSize.width()*m_zoom,m_canvasSize.height()*m_zoom);
    const QPointF topLeft((width()-scaledSize.width())*.5+m_pan.x(),
                          (height()-scaledSize.height())*.5+m_pan.y());
    return QRectF(topLeft,scaledSize);
}
QPointF CanvasWidget::canvasPoint(const QPointF& p) const
{
    const QRectF rect=canvasRect();
    return (p-rect.topLeft())/m_zoom;
}
void CanvasWidget::fitCanvas()
{
    if(m_canvasSize.isEmpty()) return;
    const qreal availableWidth=qMax(1,width()-80);
    const qreal availableHeight=qMax(1,height()-80);
    m_zoom=qBound(0.05,qMin(availableWidth/m_canvasSize.width(),
                            availableHeight/m_canvasSize.height()),8.0);
    m_pan=QPointF();
    update();
}
void CanvasWidget::actualSize()
{
    m_zoom=1.0;
    m_pan=QPointF();
    update();
}
QImage CanvasWidget::compositeImage() const
{
    QImage result(m_canvasSize,QImage::Format_ARGB32);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    for(int i=0;i<m_layers.size();++i) {
        const Layer& layer=m_layers[i];
        if(!layer.visible || layer.image.isNull() || layer.opacity<=0) continue;
        painter.setOpacity(qBound(0,layer.opacity,100)/100.0);
        QPainter::CompositionMode mode=QPainter::CompositionMode_SourceOver;
        if(layer.blendMode=="Multiply") mode=QPainter::CompositionMode_Multiply;
        else if(layer.blendMode=="Screen") mode=QPainter::CompositionMode_Screen;
        else if(layer.blendMode=="Overlay") mode=QPainter::CompositionMode_Overlay;
        else if(layer.blendMode=="Darken") mode=QPainter::CompositionMode_Darken;
        else if(layer.blendMode=="Lighten") mode=QPainter::CompositionMode_Lighten;
        else if(layer.blendMode=="Difference") mode=QPainter::CompositionMode_Difference;
        else if(layer.blendMode=="Addition") mode=QPainter::CompositionMode_Plus;
        painter.setCompositionMode(mode);
        painter.drawImage(0,0,layer.image);
        if(m_movingSelection && i==m_activeLayer && !m_moveImage.isNull())
            painter.drawImage(m_moveOriginalRect.topLeft()+m_moveOffset,m_moveImage);
        painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    }
    painter.end();
    return result;
}
QVector<LayerInfo> CanvasWidget::layerInfo() const
{
    QVector<LayerInfo> result;
    result.reserve(m_layers.size());
    for(const Layer& layer:m_layers) result.push_back({layer.name,layer.visible,layer.opacity,layer.blendMode});
    return result;
}
void CanvasWidget::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(),QColor(65,67,72));
    const QRectF target=canvasRect();
    painter.fillRect(target,Qt::white);
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform,m_zoom<1.0);
    painter.drawImage(target,compositeImage());
    painter.restore();
    painter.setPen(QPen(QColor(25,25,25),1));
    painter.drawRect(target.adjusted(0,0,-1,-1));
    if(m_hasSelection) {
        const QRectF selection=QRectF(canvasRect().topLeft()+m_selectionRect.topLeft()*m_zoom,
                                      m_selectionRect.size()*m_zoom).normalized();
        painter.save();
        painter.setClipRect(target);
        painter.setPen(QPen(Qt::white,1,Qt::DashLine));
        painter.drawRect(selection);
        painter.setPen(QPen(Qt::black,1,Qt::DashLine));
        QPen blackPen= painter.pen(); blackPen.setDashOffset(4); painter.setPen(blackPen);
        painter.drawRect(selection.adjusted(1,1,-1,-1));
        painter.restore();
    }
}
void CanvasWidget::addPoint(const QPointF& pos,float pressure,qint64 time)
{
    StrokePoint p;
    p.position=pos;
    // 100 is neutral. Lower values make light pen pressure produce less
    // response; higher values make light pressure more responsive.
    const float sensitivityGamma=std::pow(2.0f,(100.0f-float(m_pressureSensitivity))/100.0f);
    p.pressure=qBound(0.01f,std::pow(qBound(0.01f,pressure,1.0f),sensitivityGamma),1.0f);
    p.timestampMs=time;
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
    BrushEngine::renderStroke(m_layers[m_activeLayer].image,m_points,m_preset,m_options,m_mask,m_texture,
                              m_hasSelection ? m_selectionRect.toAlignedRect() : QRect());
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
    if((m_spacePressed && e->button()==Qt::LeftButton) || e->button()==Qt::MiddleButton) {
        m_panning=true;
        m_lastPanPosition=e->position();
        setCursor(Qt::ClosedHandCursor);
        e->accept();
        return;
    }
    if(m_tabletActive || e->source()!=Qt::MouseEventNotSynthesized) { e->ignore(); return; }
    if(m_selectionMoveMode && e->button()==Qt::LeftButton) {
        beginSelectionMove(canvasPoint(e->position()));
        e->accept();
        return;
    }
    if(m_selectionMode && e->button()==Qt::LeftButton) {
        const QPointF p=canvasPoint(e->position());
        m_selectionAnchor=p;
        m_selectionRect=QRectF(p,p);
        m_selecting=true;
        m_hasSelection=true;
        update();
        e->accept();
        return;
    }
    if(e->button()!=Qt::LeftButton || m_activeLayer<0 || m_activeLayer>=m_layers.size()) return;
    setFocus(Qt::MouseFocusReason);
    m_drawing=true; m_points.clear(); m_strokeBase=m_layers[m_activeLayer].image;
    addPoint(canvasPoint(e->position()),1.0f,QDateTime::currentMSecsSinceEpoch());
}
void CanvasWidget::mouseMoveEvent(QMouseEvent* e)
{
    if(m_panning) {
        const QPointF delta=e->position()-m_lastPanPosition;
        m_pan+=delta;
        m_lastPanPosition=e->position();
        update();
        e->accept();
        return;
    }
    if(m_tabletActive || e->source()!=Qt::MouseEventNotSynthesized) { e->ignore(); return; }
    if(m_movingSelection && (e->buttons()&Qt::LeftButton)) {
        updateSelectionMove(canvasPoint(e->position()));
        e->accept();
        return;
    }
    if(m_selecting && (e->buttons()&Qt::LeftButton)) {
        m_selectionRect=QRectF(m_selectionAnchor,canvasPoint(e->position())).normalized();
        update();
        e->accept();
        return;
    }
    if(m_drawing && (e->buttons()&Qt::LeftButton))
        addPoint(canvasPoint(e->position()),1.0f,QDateTime::currentMSecsSinceEpoch());
}
void CanvasWidget::mouseReleaseEvent(QMouseEvent* e)
{
    if(m_panning && (e->button()==Qt::LeftButton || e->button()==Qt::MiddleButton)) {
        m_panning=false;
        setCursor(m_spacePressed?Qt::OpenHandCursor:Qt::ArrowCursor);
        e->accept();
        return;
    }
    if(m_tabletActive || e->source()!=Qt::MouseEventNotSynthesized) { e->ignore(); return; }
    if(m_movingSelection && e->button()==Qt::LeftButton) {
        finishSelectionMove();
        e->accept();
        return;
    }
    if(m_selectionMoveMode && e->button()==Qt::LeftButton) {
        e->accept();
        return;
    }
    if(m_selecting && e->button()==Qt::LeftButton) {
        m_selectionRect=QRectF(m_selectionAnchor,canvasPoint(e->position())).normalized();
        m_selecting=false;
        if(m_selectionRect.width()<1.0 || m_selectionRect.height()<1.0) clearSelection();
        else {
            m_selectionRect=m_selectionRect.intersected(QRectF(QPointF(0,0),QSizeF(m_canvasSize)));
            m_hasSelection=!m_selectionRect.isEmpty();
            update();
        }
        e->accept();
        return;
    }
    if(!m_drawing || e->button()!=Qt::LeftButton) return;
    addPoint(canvasPoint(e->position()),1.0f,QDateTime::currentMSecsSinceEpoch());
    renderCurrentStroke(); m_redrawPending=false; m_drawing=false;
    pushUndoState(captureState(true)); m_strokeBase=QImage(); emit strokeChanged();
}
void CanvasWidget::tabletEvent(QTabletEvent* e)
{
    const float pressure=e->pressure()>0?float(e->pressure()):0.01f;
    const QPointF position=canvasPoint(e->position());

    // VEIKK and other pen tablets deliver QTabletEvents rather than the
    // synthesized mouse events used by the marquee tool. Handle selection
    // here so pen input follows the same selection path as a mouse.
    if(e->type()==QEvent::TabletPress && m_selectionMoveMode) {
        setFocus(Qt::MouseFocusReason);
        m_tabletActive=true;
        beginSelectionMove(position);
        e->accept();
        return;
    }
    if(e->type()==QEvent::TabletMove && m_tabletActive && m_movingSelection && m_selectionMoveMode) {
        updateSelectionMove(position);
        e->accept();
        return;
    }
    if(e->type()==QEvent::TabletRelease && m_tabletActive && m_selectionMoveMode) {
        if(m_movingSelection) finishSelectionMove();
        m_tabletActive=false;
        e->accept();
        return;
    }

    if(e->type()==QEvent::TabletPress && m_selectionMode) {
        setFocus(Qt::MouseFocusReason);
        m_tabletActive=true;
        m_selecting=true;
        m_selectionAnchor=position;
        m_selectionRect=QRectF(position,position);
        m_hasSelection=true;
        update();
        e->accept();
        return;
    }
    if(e->type()==QEvent::TabletMove && m_tabletActive && m_selecting && m_selectionMode) {
        m_selectionRect=QRectF(m_selectionAnchor,position).normalized();
        update();
        e->accept();
        return;
    }
    if(e->type()==QEvent::TabletRelease && m_tabletActive && m_selecting) {
        m_selectionRect=QRectF(m_selectionAnchor,position).normalized();
        m_selecting=false;
        m_tabletActive=false;
        if(m_selectionRect.width()<1.0 || m_selectionRect.height()<1.0) {
            clearSelection();
        } else {
            m_selectionRect=m_selectionRect.intersected(QRectF(QPointF(0,0),QSizeF(m_canvasSize)));
            m_hasSelection=!m_selectionRect.isEmpty();
            update();
        }
        e->accept();
        return;
    }

    if(e->type()==QEvent::TabletPress) {
        if(m_activeLayer<0 || m_activeLayer>=m_layers.size()) { e->ignore(); return; }
        setFocus(Qt::MouseFocusReason);
        m_tabletActive=true; m_drawing=true; m_points.clear(); m_strokeBase=m_layers[m_activeLayer].image;
        addPoint(position,pressure,e->timestamp()); e->accept(); return;
    }
    if(e->type()==QEvent::TabletMove && m_drawing) {
        addPoint(position,pressure,e->timestamp()); e->accept(); return;
    }
    if(e->type()==QEvent::TabletRelease && m_drawing) {
        addPoint(position,pressure,e->timestamp());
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
    QImage loaded(path);
    if(loaded.isNull()) return false;
    return openImage(loaded,QFileInfo(path).completeBaseName());
}
bool CanvasWidget::openImage(const QImage& loaded,const QString& layerName)
{
    if(m_drawing || loaded.isNull()) return false;
    pushUndoState(captureState());
    Layer layer; layer.name=layerName.trimmed().isEmpty()?"Layer 1":layerName;
    layer.image=loaded.convertToFormat(QImage::Format_ARGB32).copy();
    m_canvasSize=layer.image.size(); m_layers.clear(); m_layers.push_back(layer); m_activeLayer=0;
    m_undoStack.clear(); m_redoStack.clear(); m_zoom=1.0; m_pan=QPointF();
    update(); emit layersChanged(); emit strokeChanged(); return true;
}
void CanvasWidget::newDocument(const QSize& size)
{
    if(m_drawing || size.isEmpty()) return;
    m_canvasSize=size;
    Layer layer; layer.name="Background"; layer.image=QImage(size,QImage::Format_ARGB32); layer.image.fill(Qt::white);
    m_layers={layer}; m_activeLayer=0; m_undoStack.clear(); m_redoStack.clear();
    m_zoom=1.0; m_pan=QPointF(); update(); emit layersChanged(); emit strokeChanged();
}
bool CanvasWidget::saveImage(const QString& path) const { return compositeImage().save(path); }
bool CanvasWidget::openPsd(const QString& path)
{
    if (m_drawing) return false;
    QSize size;
    QVector<PsdLayerData> imported;
    QString error;
    if (!PsdDocumentIO::load(path, size, imported, error) || imported.isEmpty()) return false;

    pushUndoState(captureState());
    m_canvasSize = size;
    m_layers.clear();
    for (const PsdLayerData& source : imported) {
        Layer layer;
        layer.name = source.name;
        layer.image = source.image.convertToFormat(QImage::Format_ARGB32);
        layer.visible = source.visible;
        layer.opacity = source.opacity;
        layer.blendMode = source.blendMode;
        m_layers.push_back(layer);
    }
    m_activeLayer = m_layers.size() - 1;
    m_zoom = 1.0;
    m_pan = QPointF();
    update();
    emit layersChanged();
    emit strokeChanged();
    return true;
}
bool CanvasWidget::savePsd(const QString& path) const
{
    QVector<PsdLayerData> layers;
    layers.reserve(m_layers.size());
    for (const Layer& source : m_layers) {
        PsdLayerData layer;
        layer.name = source.name;
        layer.image = source.image;
        layer.visible = source.visible;
        layer.opacity = source.opacity;
        layer.blendMode = source.blendMode;
        layers.push_back(layer);
    }
    QString error;
    return PsdDocumentIO::save(path, m_canvasSize, layers, compositeImage(), error);
}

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
void CanvasWidget::setLayerBlendMode(int index,const QString& mode)
{
    static const QStringList allowed={"Normal","Multiply","Screen","Overlay","Darken","Lighten","Difference","Addition"};
    if(m_drawing || index<0 || index>=m_layers.size() || !allowed.contains(mode) || m_layers[index].blendMode==mode) return;
    pushUndoState(captureState());
    m_layers[index].blendMode=mode;
    update();
    emit layersChanged();
}
void CanvasWidget::moveLayer(int index,int direction)
{
    if(m_drawing || index<0 || index>=m_layers.size()) return;
    const int target=index+(direction>0?1:-1); if(target<0 || target>=m_layers.size()) return;
    pushUndoState(captureState()); m_layers.swapItemsAt(index,target);
    if(m_activeLayer==index) m_activeLayer=target; else if(m_activeLayer==target) m_activeLayer=index;
    update(); emit layersChanged();
}
void CanvasWidget::reorderLayer(int fromIndex,int toIndex)
{
    if(m_drawing || fromIndex<0 || fromIndex>=m_layers.size() ||
       toIndex<0 || toIndex>=m_layers.size() || fromIndex==toIndex) return;
    pushUndoState(captureState());
    Layer moving=m_layers.takeAt(fromIndex);
    m_layers.insert(toIndex,moving);
    if(m_activeLayer==fromIndex) {
        m_activeLayer=toIndex;
    } else if(fromIndex<m_activeLayer && toIndex>=m_activeLayer) {
        --m_activeLayer;
    } else if(fromIndex>m_activeLayer && toIndex<=m_activeLayer) {
        ++m_activeLayer;
    }
    update();
    emit layersChanged();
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

void CanvasWidget::wheelEvent(QWheelEvent* e)
{
    if(m_drawing) { e->ignore(); return; }
    const QPointF cursor=e->position();
    const QPointF documentPoint=canvasPoint(cursor);
    const qreal factor=std::pow(1.0015,e->angleDelta().y());
    const qreal newZoom=qBound(0.05,m_zoom*factor,8.0);
    if(qFuzzyCompare(newZoom,m_zoom)) { e->accept(); return; }
    m_zoom=newZoom;
    const QSizeF scaledSize(m_canvasSize.width()*m_zoom,m_canvasSize.height()*m_zoom);
    m_pan=cursor-QPointF(width()*.5,height()*.5)-QPointF(documentPoint.x()*m_zoom-scaledSize.width()*.5,
                                                          documentPoint.y()*m_zoom-scaledSize.height()*.5);
    update();
    e->accept();
}
void CanvasWidget::setSelectionMode(bool enabled)
{
    m_selectionMode=enabled;
    if(!enabled) m_selecting=false;
    setCursor(enabled?Qt::CrossCursor:Qt::ArrowCursor);
    update();
}

void CanvasWidget::setSelectionMoveMode(bool enabled)
{
    if(!enabled && m_movingSelection) cancelSelectionMove();
    m_selectionMoveMode=enabled;
    setCursor(enabled?Qt::SizeAllCursor:Qt::ArrowCursor);
    update();
}

bool CanvasWidget::beginSelectionMove(const QPointF& position)
{
    if(m_movingSelection || !m_hasSelection || m_activeLayer<0 || m_activeLayer>=m_layers.size()) return false;
    const QRect selected=m_selectionRect.toAlignedRect().intersected(QRect(QPoint(0,0),m_canvasSize));
    if(selected.isEmpty() || !selected.contains(position.toPoint())) return false;
    m_moveBeforeState=captureState();
    m_moveOriginalRect=selected;
    m_moveImage=m_layers[m_activeLayer].image.copy(selected);
    if(m_moveImage.isNull()) return false;
    m_moveAnchor=position;
    m_moveOffset=QPoint();
    {
        QPainter painter(&m_layers[m_activeLayer].image);
        painter.setCompositionMode(QPainter::CompositionMode_Clear);
        painter.fillRect(selected,Qt::transparent);
    }
    m_selectionRect=QRectF(selected);
    m_movingSelection=true;
    update();
    return true;
}

void CanvasWidget::updateSelectionMove(const QPointF& position)
{
    if(!m_movingSelection) return;
    const QPoint delta(qRound(position.x()-m_moveAnchor.x()),qRound(position.y()-m_moveAnchor.y()));
    const int maxX=qMax(0,m_canvasSize.width()-m_moveOriginalRect.width());
    const int maxY=qMax(0,m_canvasSize.height()-m_moveOriginalRect.height());
    const QPoint target(qBound(0,m_moveOriginalRect.left()+delta.x(),maxX),
                        qBound(0,m_moveOriginalRect.top()+delta.y(),maxY));
    m_moveOffset=target-m_moveOriginalRect.topLeft();
    m_selectionRect=QRectF(m_moveOriginalRect.translated(m_moveOffset));
    update();
}

void CanvasWidget::finishSelectionMove()
{
    if(!m_movingSelection) return;
    if(m_moveOffset.isNull()) {
        m_layers=m_moveBeforeState.layers;
        m_activeLayer=m_moveBeforeState.activeLayer;
    } else {
        pushUndoState(m_moveBeforeState);
        if(m_activeLayer>=0 && m_activeLayer<m_layers.size()) {
            QPainter painter(&m_layers[m_activeLayer].image);
            painter.drawImage(m_moveOriginalRect.topLeft()+m_moveOffset,m_moveImage);
        }
    }
    m_selectionRect=QRectF(m_moveOriginalRect.translated(m_moveOffset));
    m_movingSelection=false;
    m_moveImage=QImage();
    m_moveOriginalRect=QRect();
    m_moveOffset=QPoint();
    m_moveBeforeState=DocumentState();
    update();
    emit strokeChanged();
}

void CanvasWidget::cancelSelectionMove()
{
    if(!m_movingSelection) return;
    m_layers=m_moveBeforeState.layers;
    m_activeLayer=m_moveBeforeState.activeLayer;
    m_selectionRect=QRectF(m_moveOriginalRect);
    m_movingSelection=false;
    m_moveImage=QImage();
    m_moveOriginalRect=QRect();
    m_moveOffset=QPoint();
    m_moveBeforeState=DocumentState();
    update();
}

void CanvasWidget::setEraserMode(bool enabled)
{
    m_eraserMode=enabled;
    m_options.erase=enabled;
    update();
}
void CanvasWidget::setPressureSensitivity(int value)
{
    m_pressureSensitivity=qBound(0,value,200);
}

void CanvasWidget::clearSelection()
{
    if(m_movingSelection) cancelSelectionMove();
    m_hasSelection=false;
    m_selecting=false;
    m_selectionRect=QRectF();
    update();
}

void CanvasWidget::keyPressEvent(QKeyEvent* e)
{
    if(e->key()==Qt::Key_Escape && m_movingSelection) {
        cancelSelectionMove();
        e->accept();
        return;
    }
    if(e->key()==Qt::Key_Escape && m_hasSelection) {
        clearSelection();
        e->accept();
        return;
    }
    if(e->key()==Qt::Key_D && (e->modifiers()&Qt::ControlModifier)) {
        clearSelection();
        e->accept();
        return;
    }
    if(e->key()==Qt::Key_Space && !e->isAutoRepeat()) {
        m_spacePressed=true;
        if(!m_panning) setCursor(Qt::OpenHandCursor);
        e->accept();
        return;
    }
    QWidget::keyPressEvent(e);
}
void CanvasWidget::keyReleaseEvent(QKeyEvent* e)
{
    if(e->key()==Qt::Key_Space && !e->isAutoRepeat()) {
        m_spacePressed=false;
        if(!m_panning) setCursor(Qt::ArrowCursor);
        e->accept();
        return;
    }
    QWidget::keyReleaseEvent(e);
}
