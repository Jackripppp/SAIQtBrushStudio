#pragma once
#include <QMainWindow>
#include <QVector>
#include "BrushPreset.h"
class CanvasWidget;
class QComboBox; class QSlider; class QLabel; class QPushButton; class QListWidget; class QListWidgetItem;
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent=nullptr);
private slots:
    void chooseColor();
    void chooseBrushMask();
    void chooseTexture();
    void loadPreset();
    void updateSize(int value);
    void updateOpacity(int value);
    void openImage();
    void saveImage();
    void exportPng();
    void refreshLayers();
    void layerSelectionChanged(int row);
    void layerItemChanged(QListWidgetItem* item);
    void updateLayerOpacity(int value);
    void addLayer();
    void deleteLayer();
    void moveLayerUp();
    void moveLayerDown();
    void mergeLayerDown();
private:
    void createActions();
    void loadPresetList();
    CanvasWidget* m_canvas=nullptr;
    QComboBox* m_presets=nullptr;
    QSlider* m_size=nullptr;
    QSlider* m_opacity=nullptr;
    QLabel* m_colorPreview=nullptr;
    QVector<BrushPreset> m_loadedPresets;
    QString m_appDir;
    QListWidget* m_layerList=nullptr;
    QSlider* m_layerOpacity=nullptr;
    bool m_refreshingLayers=false;
};
