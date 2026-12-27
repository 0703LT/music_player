#pragma once

#include <QComboBox>
#include <QHideEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QPushButton>
#include <QSlider>
#include <QTableWidget>
#include <QTimer>
#include <QVector>

#include "audio.h"

// 算法 2：基于 WAV PCM 采样的实时频谱可视化控件
class VisualizerWidget : public QWidget {
    Q_OBJECT
public:
    explicit VisualizerWidget(QWidget* parent = nullptr);
    void setTargetLevels(const QVector<double>& levels);
    void advance();
    void setActive(bool active);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QVector<double> displayed_;
    QVector<double> target_;
    bool active_ = false;
    double phase_ = 0.0;
};

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private slots:
    void onTimer();
    void onPlayClicked();
    void onPrevClicked();
    void onNextClicked();
    void onShuffleClicked();
    void onSortChanged(int index);
    void onModeChanged(int index);
    void onVolumeChanged(int value);
    void onProgressPressed();
    void onProgressReleased();
    void onImportClicked();
    void onSearchChanged(const QString& text);
    void onRowDoubleClicked(int row, int column);

private:
    void setupUi();
    void applyStyle();
    void refreshTable();
    void updateNowPlaying();
    bool playIndex(int idx, bool recordHistory = true);
    void autoAdvance();
    void computeSpectrum();
    static QString formatTime(int ms);
    static QString toQ(const std::string& s);

    VisualizerWidget* visualizer_ = nullptr;
    QLabel* titleLabel_ = nullptr;
    QLabel* artistLabel_ = nullptr;
    QLabel* timeLabel_ = nullptr;
    QSlider* progressSlider_ = nullptr;
    QSlider* volumeSlider_ = nullptr;
    QPushButton* playButton_ = nullptr;
    QComboBox* modeCombo_ = nullptr;
    QComboBox* sortCombo_ = nullptr;
    QLineEdit* searchEdit_ = nullptr;
    QTableWidget* table_ = nullptr;
    QTimer* timer_ = nullptr;

    MciPlayer player_;
    std::vector<Track> tracks_;
    std::vector<int> history_;
    int current_ = -1;
    PlayMode mode_ = PlayMode::Order;
    bool seeking_ = false;
    QVector<double> levels_;
};
