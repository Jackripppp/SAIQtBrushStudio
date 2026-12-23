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
    auto* colorButton=new QPushButton("Choose color",panel); layout->addWidget(colorButton);
    m_colorPreview=new QLabel("Current color: black",panel); layout->addWidget(m_colorPreview);
    auto* maskButton=new QPushButton("Load brush mask…",panel); layout->addWidget(maskButton);
    auto* texButton=new QPushButton("Load texture…",panel); layout->addWidget(texButton);
    layout->addStretch(1); panel->setLayout(layout); dock->setWidget(panel);
    addDockWidget(Qt::RightDockWidgetArea,dock);
    connect(m_presets,&QComboBox::currentIndexChanged,this,&MainWindow::loadPreset);
    connect(m_size,&QSlider::valueChanged,this,&MainWindow::updateSize);
    connect(m_opacity,&QSlider::valueChanged,this,&MainWindow::updateOpacity);
    connect(colorButton,&QPushButton::clicked,this,&MainWindow::chooseColor);
    connect(maskButton,&QPushButton::clicked,this,&MainWindow::chooseBrushMask);
    connect(texButton,&QPushButton::clicked,this,&MainWindow::chooseTexture);
    loadPresetList();
    statusBar()->showMessage("Ready — mouse input supported; tablet pressure depends on device/Qt driver.");
}
void MainWindow::createActions()
{
    auto* edit=menuBar()->addMenu("&Edit");
    QAction* undoAction=edit->addAction("&Undo");
    undoAction->setShortcut(QKeySequence::Undo);
    connect(undoAction,&QAction::triggered,m_canvas,&CanvasWidget::undo);
    QAction* redoAction=edit->addAction("&Redo");
    redoAction->setShortcut(QKeySequence("Ctrl+X"));
    connect(redoAction,&QAction::triggered,m_canvas,&CanvasWidget::redo);

    auto* file=menuBar()->addMenu("&File");
    auto add=[&](const QString& text,const QKeySequence& key,auto slot){ QAction* a=file->addAction(text); a->setShortcut(key); connect(a,&QAction::triggered,this,slot); };
    add("Open image…",QKeySequence::Open,&MainWindow::openImage);
    add("Save image…",QKeySequence::Save,&MainWindow::saveImage);
    add("Export PNG…",QKeySequence("Ctrl+Shift+E"),&MainWindow::exportPng);
    file->addSeparator();
    QAction* clear=file->addAction("Clear canvas"); connect(clear,&QAction::triggered,m_canvas,&CanvasWidget::clearCanvas);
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
    const BrushPreset& preset = m_loadedPresets[i];
    m_canvas->setPreset(preset);
    // Loading a preset must update the controls without firing their change
    // handlers and accidentally modifying the preset being loaded.
    const QSignalBlocker sizeBlocker(m_size);
    const QSignalBlocker opacityBlocker(m_opacity);
    m_size->setValue(qBound(1, qRound(preset.baseSize), 500));
    m_opacity->setValue(qBound(1, qRound(preset.depth), 100));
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
    BrushPreset& preset = m_loadedPresets[m_presets->currentIndex()];
    preset.depth = float(value);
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
void MainWindow::openImage()
{
    const QString p=QFileDialog::getOpenFileName(this,"Open image",QString(),"Images (*.png *.jpg *.jpeg *.bmp *.tif *.tiff)");
    if(!p.isEmpty()&&!m_canvas->openImage(p)) QMessageBox::warning(this,"Open image","The image could not be opened.");
}
void MainWindow::saveImage()
{
    const QString p=QFileDialog::getSaveFileName(this,"Save image",QString(),"PNG (*.png);;JPEG (*.jpg *.jpeg);;BMP (*.bmp)");
    if(!p.isEmpty()&&!m_canvas->saveImage(p)) QMessageBox::warning(this,"Save image","The image could not be saved.");
}
void MainWindow::exportPng()
{
    QString p=QFileDialog::getSaveFileName(this,"Export PNG",QString(),"PNG (*.png)");
    if(p.isEmpty()) return; if(!p.endsWith(".png",Qt::CaseInsensitive)) p+=".png";
    if(!m_canvas->saveImage(p)) QMessageBox::warning(this,"Export PNG","Could not write PNG.");
}
