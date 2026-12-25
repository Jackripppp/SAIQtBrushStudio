#include "MainWindow.h"
#include "CanvasWidget.h"
#include <QComboBox>
#include <QSlider>
#include <QLabel>
#include <QPushButton>
#include <QToolBar>
#include <QMenuBar>
#include <QDockWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QColorDialog>
#include <QMessageBox>
#include <QDir>
#include <QFileInfo>
#include <QStatusBar>
#include <QAction>
#include <QCoreApplication>
#include <QSignalBlocker>
#include <QListWidget>
#include <QListWidgetItem>
#include <QAbstractItemModel>
#include <QTimer>
#include <QEventLoop>
#include <QElapsedTimer>
#include <QThread>
#include <QStyle>
#include <QSize>
#include <QSettings>
#include <QClipboard>
#include <QGuiApplication>
#include <QInputDialog>
#include <QMenu>
#include <QStandardPaths>
#include <QProgressBar>
#include <QTimer>
#include <QCoreApplication>
#ifdef Q_OS_WIN
#include <windows.h>
#include <psapi.h>
#pragma comment(lib, "Psapi.lib")
#endif

MainWindow::MainWindow(QWidget* parent):QMainWindow(parent)
{
    m_appDir=QCoreApplication::applicationDirPath();
    setWindowTitle("SAI Qt Brush Studio — Development Build");
    resize(1280,850);
    m_canvas=new CanvasWidget(this); setCentralWidget(m_canvas);
    createActions();
    auto* dock=new QDockWidget("Brush Properties",this);
    auto* panel=new QWidget(dock); auto* layout=new QVBoxLayout(panel);
    m_presets=new QComboBox(panel); layout->addWidget(new QLabel("Preset")); layout->addWidget(m_presets);
    m_size=new QSlider(Qt::Horizontal,panel); m_size->setRange(1,500); m_size->setValue(12);
    layout->addWidget(new QLabel("Size")); layout->addWidget(m_size);
    m_opacity=new QSlider(Qt::Horizontal,panel); m_opacity->setRange(1,100); m_opacity->setValue(100);
    layout->addWidget(new QLabel("Opacity")); layout->addWidget(m_opacity);
    m_pressureSensitivityLabel=new QLabel("Pen Pressure Sensitivity: 100%",panel);
    layout->addWidget(m_pressureSensitivityLabel);
    m_pressureSensitivity=new QSlider(Qt::Horizontal,panel);
    m_pressureSensitivity->setRange(0,200);
    m_pressureSensitivity->setValue(100);
    m_pressureSensitivity->setToolTip("Adjust how strongly pen pressure affects brush size and opacity. 100% is neutral.");
    layout->addWidget(m_pressureSensitivity);
    auto* colorButton=new QPushButton("Choose color",panel); layout->addWidget(colorButton);
    m_colorPreview=new QLabel("Current color: black",panel); layout->addWidget(m_colorPreview);
    auto* maskButton=new QPushButton("Load brush mask…",panel); layout->addWidget(maskButton);
    auto* texButton=new QPushButton("Load texture…",panel); layout->addWidget(texButton);
    layout->addStretch(1); panel->setLayout(layout); dock->setWidget(panel);
    addDockWidget(Qt::RightDockWidgetArea,dock);

    auto* layersDock=new QDockWidget("Layers",this);
    auto* layersPanel=new QWidget(layersDock); auto* layersLayout=new QVBoxLayout(layersPanel);
    m_layerList=new QListWidget(layersPanel);
    m_layerList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_layerList->setDragEnabled(true);
    m_layerList->setAcceptDrops(true);
    m_layerList->setDropIndicatorShown(true);
    m_layerList->setDragDropMode(QAbstractItemView::InternalMove);
    m_layerList->setDefaultDropAction(Qt::MoveAction);
    layersLayout->addWidget(m_layerList);
    auto* layerButtons=new QHBoxLayout();
    auto addButton=[&](const QString& text,auto slot) { auto* button=new QPushButton(text,layersPanel); layerButtons->addWidget(button); connect(button,&QPushButton::clicked,this,slot); };
    addButton("+",&MainWindow::addLayer);
    addButton("-",&MainWindow::deleteLayer);
    addButton("Up",&MainWindow::moveLayerUp);
    addButton("Down",&MainWindow::moveLayerDown);
    layersLayout->addLayout(layerButtons);
    auto* mergeButton=new QPushButton("Merge Down",layersPanel); layersLayout->addWidget(mergeButton);
    connect(mergeButton,&QPushButton::clicked,this,&MainWindow::mergeLayerDown);
    layersLayout->addWidget(new QLabel("Layer opacity",layersPanel));
    m_layerOpacity=new QSlider(Qt::Horizontal,layersPanel); m_layerOpacity->setRange(0,100); m_layerOpacity->setValue(100);
    layersLayout->addWidget(m_layerOpacity);
    layersLayout->addWidget(new QLabel("Layer blend mode",layersPanel));
    m_layerBlendMode=new QComboBox(layersPanel);
    m_layerBlendMode->addItems({"Normal","Multiply","Screen","Overlay","Darken","Lighten","Difference","Addition"});
    layersLayout->addWidget(m_layerBlendMode);
    layersDock->setWidget(layersPanel); addDockWidget(Qt::RightDockWidgetArea,layersDock);
    tabifyDockWidget(dock,layersDock); layersDock->raise();

    connect(m_presets,&QComboBox::currentIndexChanged,this,&MainWindow::loadPreset);
    connect(m_size,&QSlider::valueChanged,this,&MainWindow::updateSize);
    connect(m_opacity,&QSlider::valueChanged,this,&MainWindow::updateOpacity);
    connect(m_pressureSensitivity,&QSlider::valueChanged,this,[this](int value) {
        m_pressureSensitivityLabel->setText(QString("Pen Pressure Sensitivity: %1%").arg(value));
        m_canvas->setPressureSensitivity(value);
    });
    connect(colorButton,&QPushButton::clicked,this,&MainWindow::chooseColor);
    connect(maskButton,&QPushButton::clicked,this,&MainWindow::chooseBrushMask);
    connect(texButton,&QPushButton::clicked,this,&MainWindow::chooseTexture);
    connect(m_layerList,&QListWidget::currentRowChanged,this,&MainWindow::layerSelectionChanged);
    connect(m_layerList,&QListWidget::itemChanged,this,&MainWindow::layerItemChanged);
    connect(m_layerList->model(),&QAbstractItemModel::rowsMoved,this,
        [this](const QModelIndex&,int sourceStart,int sourceEnd,const QModelIndex&,int destinationRow) {
            if(sourceStart!=sourceEnd || m_refreshingLayers) return;
            const int targetRow=destinationRow>sourceStart?destinationRow-1:destinationRow;
            const int count=m_canvas->layerCount();
            const int fromIndex=count-1-sourceStart;
            const int toIndex=count-1-targetRow;
            if(targetRow>=0 && targetRow<count) m_canvas->reorderLayer(fromIndex,toIndex);
        });
    connect(m_layerOpacity,&QSlider::valueChanged,this,&MainWindow::updateLayerOpacity);
    connect(m_layerBlendMode,&QComboBox::currentTextChanged,this,[this](const QString& mode){ if(!m_refreshingLayers) m_canvas->setLayerBlendMode(m_canvas->activeLayerIndex(),mode); });
    connect(m_canvas,&CanvasWidget::layersChanged,this,&MainWindow::refreshLayers);
    loadPresetList(); refreshLayers();
    QTimer::singleShot(0,m_canvas,&CanvasWidget::fitCanvas);
    // Thin SAI-style status lines at the bottom edge of the window.
    m_saveIndicator=new QProgressBar(this);
    m_saveIndicator->setRange(0,0); // Busy state: QImage/PSD writers do not expose byte-level progress.
    m_saveIndicator->setTextVisible(false);
    m_saveIndicator->setFixedSize(180,3);
    m_saveIndicator->setStyleSheet("QProgressBar{border:0;background:transparent;} QProgressBar::chunk{background:#e04444;}");
    m_saveIndicator->hide();
    m_memoryIndicator=new QProgressBar(this);
    m_memoryIndicator->setRange(0,100);
    m_memoryIndicator->setValue(0);
    m_memoryIndicator->setTextVisible(false);
    m_memoryIndicator->setFixedSize(460,3);
    m_memoryIndicator->setStyleSheet("QProgressBar{border:0;background:#d7d7d7;} QProgressBar::chunk{background:#168fe5;}");
    statusBar()->addPermanentWidget(m_saveIndicator);
    statusBar()->addPermanentWidget(m_memoryIndicator);
    m_memoryTimer=new QTimer(this);
    connect(m_memoryTimer,&QTimer::timeout,this,&MainWindow::updateMemoryIndicator);
    m_memoryTimer->start(1000);
    updateMemoryIndicator();
    statusBar()->showMessage("Ready — layers supported; tablet pressure depends on device/Qt driver.");
}
void MainWindow::createActions()
{
    auto* edit=menuBar()->addMenu("&Edit");
    QAction* undoAction=edit->addAction("&Undo");
    undoAction->setShortcut(QKeySequence::Undo);
    undoAction->setIcon(style()->standardIcon(QStyle::SP_ArrowBack));
    undoAction->setToolTip("Undo (Ctrl+Z)");
    connect(undoAction,&QAction::triggered,m_canvas,&CanvasWidget::undo);

    QAction* redoAction=edit->addAction("&Redo");
    redoAction->setShortcut(QKeySequence("Ctrl+X"));
    redoAction->setIcon(style()->standardIcon(QStyle::SP_ArrowForward));
    redoAction->setToolTip("Redo (Ctrl+X)");
    connect(redoAction,&QAction::triggered,m_canvas,&CanvasWidget::redo);

    auto* view=menuBar()->addMenu("&View");
    QAction* fitAction=view->addAction("Fit Canvas");
    fitAction->setShortcut(QKeySequence("Ctrl+0"));
    fitAction->setIcon(style()->standardIcon(QStyle::SP_DialogResetButton));
    fitAction->setToolTip("Fit Canvas (Ctrl+0)");
    connect(fitAction,&QAction::triggered,m_canvas,&CanvasWidget::fitCanvas);

    QAction* actualAction=view->addAction("Actual Size (100%)");
    actualAction->setShortcut(QKeySequence("Ctrl+1"));
    connect(actualAction,&QAction::triggered,m_canvas,&CanvasWidget::actualSize);

    // Compact top toolbar, following the original SAI command strip.
    auto* toolbar=addToolBar("Canvas");
    toolbar->setMovable(false);
    toolbar->setFloatable(false);
    toolbar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    toolbar->setIconSize(QSize(16,16));
    toolbar->addAction(undoAction);
    toolbar->addAction(redoAction);
    toolbar->addSeparator();
    toolbar->addAction(fitAction);
    toolbar->addSeparator();
    QAction* selectionAction=toolbar->addAction("Rectangular Selection");
    selectionAction->setCheckable(true);
    selectionAction->setShortcut(QKeySequence("M"));
    selectionAction->setToolTip("Rectangular Selection (M); Escape or Ctrl+D to deselect");
    QAction* moveSelectionAction=toolbar->addAction("Move Selection");
    moveSelectionAction->setCheckable(true);
    moveSelectionAction->setShortcut(QKeySequence("V"));
    moveSelectionAction->setToolTip("Move selected pixels (V) — drag inside the selection");
    auto* eraserAction=toolbar->addAction(style()->standardIcon(QStyle::SP_DialogDiscardButton),"Eraser");
    eraserAction->setCheckable(true);
    eraserAction->setShortcut(QKeySequence("E"));
    eraserAction->setToolTip("Eraser (E) — uses the current brush preset and pressure");
    connect(selectionAction,&QAction::toggled,this,[this,eraserAction,moveSelectionAction](bool enabled) {
        if(enabled) { eraserAction->setChecked(false); moveSelectionAction->setChecked(false); }
        m_canvas->setSelectionMode(enabled);
    });
    connect(moveSelectionAction,&QAction::toggled,this,[this,selectionAction,eraserAction](bool enabled) {
        if(enabled) { selectionAction->setChecked(false); eraserAction->setChecked(false); }
        m_canvas->setSelectionMoveMode(enabled);
    });
    connect(eraserAction,&QAction::toggled,this,[this,selectionAction,moveSelectionAction](bool enabled) {
        if(enabled) { selectionAction->setChecked(false); moveSelectionAction->setChecked(false); }
        m_canvas->setEraserMode(enabled);
    });
    QAction* brushAction=toolbar->addAction("Brush");
    brushAction->setShortcut(QKeySequence("B"));
    brushAction->setToolTip("Brush (B) — return to painting mode");
    connect(brushAction,&QAction::triggered,this,[selectionAction,moveSelectionAction,eraserAction]() {
        selectionAction->setChecked(false);
        moveSelectionAction->setChecked(false);
        eraserAction->setChecked(false);
    });

    auto* file=menuBar()->addMenu("&File");
    auto add=[&](const QString& text,const QKeySequence& key,auto slot){ QAction* a=file->addAction(text); a->setShortcut(key); connect(a,&QAction::triggered,this,slot); };
    add("New (N)…",QKeySequence("Ctrl+N"),&MainWindow::newDocument);
    add("Open (O)…",QKeySequence::Open,&MainWindow::openImage);
    add("Create from Clipboard (B)",QKeySequence("Ctrl+B"),&MainWindow::createFromClipboard);
    auto* recentMenu=file->addMenu("Open Recent (R)");
    connect(recentMenu,&QMenu::aboutToShow,this,&MainWindow::updateRecentFiles);
    file->addSeparator();
    add("Save (S)",QKeySequence::Save,&MainWindow::saveImage);
    add("Save as (A)…",QKeySequence("Shift+Ctrl+S"),&MainWindow::saveAs);
    auto* exportMenu=file->addMenu("Export as (E)");
    QAction* exportPngAction=exportMenu->addAction("PNG…");
    connect(exportPngAction,&QAction::triggered,this,&MainWindow::exportAs);
    QAction* exportJpegAction=exportMenu->addAction("JPEG…");
    connect(exportJpegAction,&QAction::triggered,this,[this](){ exportAs(); });
    QAction* exportBmpAction=exportMenu->addAction("BMP…");
    connect(exportBmpAction,&QAction::triggered,this,[this](){ exportAs(); });
    file->addSeparator();
    QAction* clear=file->addAction("Clear active layer"); connect(clear,&QAction::triggered,m_canvas,&CanvasWidget::clearCanvas);
}
void MainWindow::loadPresetList()
{
    const QStringList paths=QDir(m_appDir+"/presets").entryList({"*.ini"},QDir::Files,QDir::Name);
    for(const QString& p:paths) {
        const QString full=m_appDir+"/presets/"+p;
        BrushPreset preset=BrushPreset::fromSimpleIni(full);
        m_loadedPresets.push_back(preset); m_presets->addItem(preset.name);
    }
    if(m_loadedPresets.isEmpty()) { m_loadedPresets.push_back(BrushPreset{}); m_presets->addItem("Basic Pen"); }
    loadPreset();
}
void MainWindow::loadPreset()
{
    const int i=m_presets->currentIndex(); if(i<0||i>=m_loadedPresets.size()) return;
    const BrushPreset& preset=m_loadedPresets[i]; m_canvas->setPreset(preset);
    const QSignalBlocker sizeBlocker(m_size); const QSignalBlocker opacityBlocker(m_opacity);
    m_size->setValue(qBound(1,qRound(preset.baseSize),500));
    m_opacity->setValue(qBound(1,qRound(preset.depth),100));
}
void MainWindow::updateSize(int value)
{
    if(m_presets->currentIndex()<0) return;
    m_loadedPresets[m_presets->currentIndex()].baseSize=float(value);
    m_canvas->setPreset(m_loadedPresets[m_presets->currentIndex()]);
}
void MainWindow::updateOpacity(int value)
{
    if(m_presets->currentIndex()<0) return;
    BrushPreset& preset=m_loadedPresets[m_presets->currentIndex()]; preset.depth=float(value);
    m_canvas->setPreset(preset);
}
void MainWindow::chooseColor()
{
    const QColor c=QColorDialog::getColor(m_canvas->color(),this,"Brush color");
    if(!c.isValid()) return; m_canvas->setColor(c); m_colorPreview->setText("Current color: "+c.name());
}
void MainWindow::chooseBrushMask()
{
    const QString path=QFileDialog::getOpenFileName(this,"Choose brush mask",m_appDir+"/resources/brushforms","Images (*.bmp *.png *.jpg *.jpeg)");
    if(path.isEmpty()) return; QImage img(path); if(img.isNull()) QMessageBox::warning(this,"Load mask","Could not load image.");
    else m_canvas->setBrushMask(img);
}
void MainWindow::chooseTexture()
{
    const QString path=QFileDialog::getOpenFileName(this,"Choose texture",m_appDir+"/resources/textures","Images (*.bmp *.png *.jpg *.jpeg)");
    if(path.isEmpty()) return; QImage img(path); if(img.isNull()) QMessageBox::warning(this,"Load texture","Could not load image.");
    else m_canvas->setTexture(img);
}
void MainWindow::newDocument()
{
    bool ok=false;
    const int width=QInputDialog::getInt(this,"New document","Width (pixels):",1200,1,20000,1,&ok);
    if(!ok) return;
    const int height=QInputDialog::getInt(this,"New document","Height (pixels):",800,1,20000,1,&ok);
    if(!ok) return;
    m_canvas->newDocument(QSize(width,height));
    m_currentFilePath.clear();
    setWindowTitle("Untitled — SAI Qt Brush Studio");
}
void MainWindow::openImage()
{
    const QString p=QFileDialog::getOpenFileName(this,"Open image or PSD",QString(),
        "Images and Photoshop documents (*.png *.jpg *.jpeg *.bmp *.tif *.tiff *.psd);;All files (*.*)");
    if(p.isEmpty()) return;
    const bool isPsd=QFileInfo(p).suffix().compare("psd",Qt::CaseInsensitive)==0;
    const bool opened=isPsd?m_canvas->openPsd(p):m_canvas->openImage(p);
    if(!opened) { QMessageBox::warning(this,"Open image","The image or PSD could not be opened."); return; }
    setCurrentFile(p);
}
void MainWindow::createFromClipboard()
{
    const QImage image=QGuiApplication::clipboard()->image();
    if(image.isNull()) { QMessageBox::information(this,"Clipboard","There is no image in the clipboard."); return; }
    m_canvas->openImage(image,"Clipboard");
    m_currentFilePath.clear();
    setWindowTitle("Clipboard — SAI Qt Brush Studio");
}
void MainWindow::openRecentFile()
{
    auto* action=qobject_cast<QAction*>(sender());
    if(!action) return;
    const QString p=action->data().toString();
    if(p.isEmpty()) return;
    const bool isPsd=QFileInfo(p).suffix().compare("psd",Qt::CaseInsensitive)==0;
    const bool opened=isPsd?m_canvas->openPsd(p):m_canvas->openImage(p);
    if(!opened) { QMessageBox::warning(this,"Open Recent","The file could not be opened."); return; }
    setCurrentFile(p);
}
void MainWindow::setCurrentFile(const QString& path)
{
    m_currentFilePath=QFileInfo(path).absoluteFilePath();
    QSettings settings("Jackripppp","SAIQtBrushStudio");
    QStringList recent=settings.value("recentFiles").toStringList();
    recent.removeAll(m_currentFilePath); recent.prepend(m_currentFilePath);
    while(recent.size()>10) recent.removeLast();
    settings.setValue("recentFiles",recent);
    setWindowTitle(QFileInfo(path).fileName()+" — SAI Qt Brush Studio");
}
void MainWindow::updateRecentFiles()
{
    auto* menu=qobject_cast<QMenu*>(sender());
    if(!menu) return;
    menu->clear();
    QSettings settings("Jackripppp","SAIQtBrushStudio");
    const QStringList recent=settings.value("recentFiles").toStringList();
    for(const QString& path:recent) {
        if(!QFileInfo::exists(path)) continue;
        QAction* action=menu->addAction(QFileInfo(path).fileName());
        action->setToolTip(path); action->setData(path);
        connect(action,&QAction::triggered,this,&MainWindow::openRecentFile);
    }
    if(menu->actions().isEmpty()) { QAction* empty=menu->addAction("No recent files"); empty->setEnabled(false); }
}
void MainWindow::saveImage()
{
    if(m_currentFilePath.isEmpty()) { saveAs(); return; }
    beginSaveIndicator();
    const bool isPsd=QFileInfo(m_currentFilePath).suffix().compare("psd",Qt::CaseInsensitive)==0;
    const bool saved=isPsd?m_canvas->savePsd(m_currentFilePath):m_canvas->saveImage(m_currentFilePath);
    endSaveIndicator();
    if(!saved) QMessageBox::warning(this,"Save","Could not save the current document.");
}
void MainWindow::saveAs()
{
    QString p=QFileDialog::getSaveFileName(this,"Save document as",m_currentFilePath,
        "Layered Photoshop PSD (*.psd);;PNG (*.png);;JPEG (*.jpg *.jpeg);;BMP (*.bmp)");
    if(p.isEmpty()) return;
    if(QFileInfo(p).suffix().isEmpty()) p+=".psd";
    beginSaveIndicator();
    const bool isPsd=QFileInfo(p).suffix().compare("psd",Qt::CaseInsensitive)==0;
    const bool saved=isPsd?m_canvas->savePsd(p):m_canvas->saveImage(p);
    endSaveIndicator();
    if(!saved) { QMessageBox::warning(this,"Save As","Could not save the document."); return; }
    setCurrentFile(p);
}
void MainWindow::exportAs()
{
    QString p=QFileDialog::getSaveFileName(this,"Export image",QString(),
        "PNG (*.png);;JPEG (*.jpg *.jpeg);;BMP (*.bmp)");
    if(p.isEmpty()) return;
    if(QFileInfo(p).suffix().isEmpty()) p+=".png";
    beginSaveIndicator();
    const bool saved=m_canvas->saveImage(p);
    endSaveIndicator();
    if(!saved) QMessageBox::warning(this,"Export","Could not export the image.");
}
void MainWindow::refreshLayers()
{
    if(!m_layerList) return;
    m_refreshingLayers=true; const auto layers=m_canvas->layerInfo(); const int active=m_canvas->activeLayerIndex();
    m_layerList->clear();
    for(int row=layers.size()-1;row>=0;--row) {
        const LayerInfo& info=layers[row]; auto* item=new QListWidgetItem(info.name,m_layerList);
        item->setFlags(item->flags()|Qt::ItemIsEditable|Qt::ItemIsUserCheckable|Qt::ItemIsSelectable|Qt::ItemIsEnabled);
        item->setCheckState(info.visible?Qt::Checked:Qt::Unchecked); item->setData(Qt::UserRole,row);
    }
    const int selectedRow=layers.size()-1-active;
    if(selectedRow>=0) m_layerList->setCurrentRow(selectedRow);
    const QSignalBlocker blocker(m_layerOpacity);
    const QSignalBlocker blendBlocker(m_layerBlendMode);
    if(active>=0 && active<layers.size()) { m_layerOpacity->setValue(layers[active].opacity); m_layerBlendMode->setCurrentText(layers[active].blendMode); }
    m_refreshingLayers=false;
}
void MainWindow::layerSelectionChanged(int row)
{
    if(m_refreshingLayers || row<0) return;
    const auto layers=m_canvas->layerInfo(); const int index=layers.size()-1-row;
    m_canvas->setActiveLayer(index);
    if(index>=0 && index<layers.size()) { const QSignalBlocker blocker(m_layerOpacity); const QSignalBlocker blendBlocker(m_layerBlendMode); m_layerOpacity->setValue(layers[index].opacity); m_layerBlendMode->setCurrentText(layers[index].blendMode); }
}
void MainWindow::layerItemChanged(QListWidgetItem* item)
{
    if(m_refreshingLayers || !item) return;
    const int index=item->data(Qt::UserRole).toInt();
    m_canvas->renameLayer(index,item->text());
    m_canvas->setLayerVisible(index,item->checkState()==Qt::Checked);
}
void MainWindow::updateLayerOpacity(int value)
{
    if(m_refreshingLayers) return;
    m_canvas->setLayerOpacity(m_canvas->activeLayerIndex(),value);
}
void MainWindow::addLayer() { m_canvas->addLayer(); }
void MainWindow::deleteLayer() { m_canvas->deleteActiveLayer(); }
void MainWindow::moveLayerUp() { m_canvas->moveLayer(m_canvas->activeLayerIndex(),1); }
void MainWindow::moveLayerDown() { m_canvas->moveLayer(m_canvas->activeLayerIndex(),-1); }
void MainWindow::mergeLayerDown() { m_canvas->mergeLayerDown(m_canvas->activeLayerIndex()); }

void MainWindow::beginSaveIndicator()
{
    if(!m_saveIndicator) return;
    m_saveIndicator->setRange(0,100);
    m_saveIndicator->setValue(100);
    m_saveIndicator->show();
    m_saveIndicator->repaint();
    QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
}

void MainWindow::endSaveIndicator()
{
    if(!m_saveIndicator) return;
    QElapsedTimer elapsed;
    elapsed.start();
    while(elapsed.elapsed()<140) {
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        QThread::msleep(5);
    }
    m_saveIndicator->hide();
    statusBar()->update();
}
void MainWindow::updateMemoryIndicator()
{
#ifdef Q_OS_WIN
    MEMORYSTATUSEX memory;
    memory.dwLength=sizeof(memory);
    PROCESS_MEMORY_COUNTERS_EX process;
    if(GlobalMemoryStatusEx(&memory) &&
       GetProcessMemoryInfo(GetCurrentProcess(),
           reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&process),sizeof(process)) &&
       memory.ullTotalPhys>0) {
        const double ratio=double(process.WorkingSetSize)/double(memory.ullTotalPhys);
        m_memoryIndicator->setValue(qBound(0,qRound(ratio*100.0),100));
        m_memoryIndicator->setToolTip(QString("SAI Qt Brush Studio memory: %1 MB")
            .arg(double(process.WorkingSetSize)/(1024.0*1024.0),0,'f',1));
    }
#else
    m_memoryIndicator->setToolTip("Memory indicator is available on Windows.");
#endif
}
