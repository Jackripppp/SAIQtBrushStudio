#pragma once
#include <QMainWindow>
#include <QVector>
#include "BrushPreset.h"
class CanvasWidget;
class QComboBox; class QSlider; class QLabel; class QPushButton; class QListWidget; class QListWidgetItem; class QProgressBar; class QTimer;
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
    void newDocument();
    void openImage();
    void createFromClipboard();
    void openRecentFile();
    void saveImage();
    void saveAs();
    void exportAs();
    void updateRecentFiles();
    void setCurrentFile(const QString& path);
    void refreshLayers();
    void layerSelectionChanged(int row);
    void layerItemChanged(QListWidgetItem* item);
    void updateLayerOpacity(int value);
    void addLayer();
    void deleteLayer();
    void moveLayerUp();
    void moveLayerDown();
    void mergeLayerDown();
    void updateMemoryIndicator();
    void beginSaveIndicator();
    void endSaveIndicator();
private:
    void createActions();
    void loadPresetList();
    CanvasWidget* m_canvas=nullptr;
    QComboBox* m_presets=nullptr;
    QSlider* m_size=nullptr;
    QSlider* m_opacity=nullptr;
    QSlider* m_pressureSensitivity=nullptr;
    QLabel* m_pressureSensitivityLabel=nullptr;
    QLabel* m_colorPreview=nullptr;
    QVector<BrushPreset> m_loadedPresets;
    QString m_appDir;
    QListWidget* m_layerList=nullptr;
    QSlider* m_layerOpacity=nullptr;
    QComboBox* m_layerBlendMode=nullptr;
    bool m_refreshingLayers=false;
    QString m_currentFilePath;
    QStringList m_recentFiles;
    QProgressBar* m_saveIndicator=nullptr;
    QProgressBar* m_memoryIndicator=nullptr;
    QTimer* m_memoryTimer=nullptr;
};
