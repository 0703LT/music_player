#include "mainwindow.h"

#include <QApplication>
#include <QComboBox>
#include <QFileDialog>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <random>
#include <vector>

namespace {
constexpr int kBands = 28;
constexpr double kPi = 3.14159265358979323846;
}

// ---------- 可视化控件 ----------
VisualizerWidget::VisualizerWidget(QWidget* parent)
    : QWidget(parent), displayed_(kBands, 0.05), target_(kBands, 0.05) {
    setMinimumHeight(118);
}

void VisualizerWidget::setTargetLevels(const QVector<double>& levels) {
    target_ = levels;
}

void VisualizerWidget::setActive(bool active) { active_ = active; }

void VisualizerWidget::advance() {
    phase_ += 0.12;
    for (int i = 0; i < kBands; ++i) {
        double t = i < target_.size() ? target_[i] : 0.05;
        if (!active_) t = 0.03 + 0.02 * std::sin(phase_ * 0.4 + i * 0.3);
        displayed_[i] += (t - displayed_[i]) * 0.28;
    }
    update();
}

void VisualizerWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // 背景与淡色网格
    p.fillRect(rect(), QColor("#111a2b"));
    QPen grid(QColor(255, 255, 255, 12), 1);
    p.setPen(grid);
    for (int y = 20; y < height(); y += 22) p.drawLine(0, y, width(), y);

    double margin = 18.0;
    double slot = (width() - 2 * margin) / kBands;
    double barW = std::max(4.0, slot * 0.62);

    for (int i = 0; i < kBands; ++i) {
        double v = std::max(0.0, std::min(1.0, displayed_[i]));
        double h = 8.0 + v * (height() - 32.0);
        double x = margin + i * slot + (slot - barW) / 2.0;
        double y = height() - 14.0 - h;

        QLinearGradient grad(QPointF(0, height() - 14), QPointF(0, y));
        grad.setColorAt(0.0, QColor("#2563eb"));
        grad.setColorAt(0.55, QColor("#22d3ee"));
        grad.setColorAt(1.0, QColor("#a78bfa"));
        p.setPen(Qt::NoPen);
        p.setBrush(grad);
        p.drawRoundedRect(QRectF(x, y, barW, h), barW / 2.0, barW / 2.0);

        // 顶部光晕
        p.setBrush(QColor(167, 139, 250, 70));
        p.drawRoundedRect(QRectF(x, y - 3, barW, 3), 1.5, 1.5);
    }
}

// ---------- 主窗口 ----------
MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent), timer_(new QTimer(this)), levels_(kBands, 0.04) {
    setupUi();
    applyStyle();

    createDemoTracks(QCoreApplication::applicationDirPath().toStdString(), tracks_);
    refreshTable();
    if (!tracks_.empty()) playIndex(0, false);

    connect(timer_, &QTimer::timeout, this, &MainWindow::onTimer);
    timer_->start(60);
}

MainWindow::~MainWindow() { player_.close(); }

QString MainWindow::toQ(const std::string& s) { return QString::fromStdString(s); }

QString MainWindow::formatTime(int ms) {
    int sec = std::max(0, ms / 1000);
    return QString("%1:%2").arg(sec / 60, 2, 10, QLatin1Char('0'))
                           .arg(sec % 60, 2, 10, QLatin1Char('0'));
}

void MainWindow::setupUi() {
    QWidget* central = new QWidget(this);
    setCentralWidget(central);
    QVBoxLayout* root = new QVBoxLayout(central);
    root->setContentsMargins(22, 18, 22, 18);
    root->setSpacing(14);

    QLabel* header = new QLabel("MUSIC PLAYER  ·  C++ / Qt 6", central);
    header->setObjectName("header");
    root->addWidget(header);

    visualizer_ = new VisualizerWidget(central);
    visualizer_->setObjectName("card");
    root->addWidget(visualizer_);

    QHBoxLayout* info = new QHBoxLayout;
    titleLabel_ = new QLabel("--", central);
    titleLabel_->setObjectName("title");
    artistLabel_ = new QLabel("", central);
    artistLabel_->setObjectName("artist");
    timeLabel_ = new QLabel("00:00 / 00:00", central);
    timeLabel_->setObjectName("time");
    info->addWidget(titleLabel_, 1);
    info->addWidget(artistLabel_);
    info->addWidget(timeLabel_);
    root->addLayout(info);

    progressSlider_ = new QSlider(Qt::Horizontal, central);
    progressSlider_->setRange(0, 1000);
    progressSlider_->setObjectName("progress");
    connect(progressSlider_, &QSlider::sliderPressed, this, &MainWindow::onProgressPressed);
    connect(progressSlider_, &QSlider::sliderReleased, this, &MainWindow::onProgressReleased);
    root->addWidget(progressSlider_);

    QHBoxLayout* controls = new QHBoxLayout;
    QPushButton* prevBtn = new QPushButton("上一首", central);
    playButton_ = new QPushButton("播放", central);
    playButton_->setObjectName("primary");
    QPushButton* nextBtn = new QPushButton("下一首", central);
    QPushButton* shuffleBtn = new QPushButton("随机洗牌", central);
    sortCombo_ = new QComboBox(central);
    sortCombo_->addItem("排序: 默认");
    sortCombo_->addItem("按歌名");
    sortCombo_->addItem("按歌手");
    sortCombo_->addItem("按时长");
    modeCombo_ = new QComboBox(central);
    modeCombo_->addItem("顺序播放");
    modeCombo_->addItem("单曲循环");
    modeCombo_->addItem("列表循环");
    modeCombo_->addItem("随机播放");
    QPushButton* importBtn = new QPushButton("导入文件夹", central);
    QLabel* volLabel = new QLabel("音量", central);
    volumeSlider_ = new QSlider(Qt::Horizontal, central);
    volumeSlider_->setRange(0, 100);
    volumeSlider_->setValue(70);
    volumeSlider_->setFixedWidth(110);

    controls->addWidget(prevBtn);
    controls->addWidget(playButton_);
    controls->addWidget(nextBtn);
    controls->addSpacing(10);
    controls->addWidget(shuffleBtn);
    controls->addWidget(sortCombo_);
    controls->addWidget(modeCombo_);
    controls->addWidget(importBtn);
    controls->addStretch(1);
    controls->addWidget(volLabel);
    controls->addWidget(volumeSlider_);
    root->addLayout(controls);

    QHBoxLayout* searchRow = new QHBoxLayout;
    searchEdit_ = new QLineEdit(central);
    searchEdit_->setPlaceholderText("搜索歌名或歌手 ...");
    searchEdit_->setClearButtonEnabled(true);
    searchRow->addWidget(searchEdit_);
    root->addLayout(searchRow);

    table_ = new QTableWidget(0, 3, central);
    table_->setHorizontalHeaderLabels({"歌名", "歌手", "时长"});
    table_->horizontalHeader()->setStretchLastSection(false);
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    table_->setColumnWidth(1, 150);
    table_->setColumnWidth(2, 76);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setShowGrid(false);
    table_->verticalHeader()->setVisible(false);
    table_->setObjectName("playlist");
    root->addWidget(table_, 1);

    connect(prevBtn, &QPushButton::clicked, this, &MainWindow::onPrevClicked);
    connect(playButton_, &QPushButton::clicked, this, &MainWindow::onPlayClicked);
    connect(nextBtn, &QPushButton::clicked, this, &MainWindow::onNextClicked);
    connect(shuffleBtn, &QPushButton::clicked, this, &MainWindow::onShuffleClicked);
    connect(importBtn, &QPushButton::clicked, this, &MainWindow::onImportClicked);
    connect(sortCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onSortChanged);
    connect(modeCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onModeChanged);
    connect(volumeSlider_, &QSlider::valueChanged, this, &MainWindow::onVolumeChanged);
    connect(searchEdit_, &QLineEdit::textChanged, this, &MainWindow::onSearchChanged);
    connect(table_, &QTableWidget::cellDoubleClicked, this, &MainWindow::onRowDoubleClicked);

    setWindowTitle("C++ 音乐播放器 · 可视化 Demo");
    resize(940, 620);
}

void MainWindow::applyStyle() {
    setStyleSheet(R"(
        QMainWindow, QWidget#centralwidget { background: #0c1220; color: #e2e8f0; }
        QLabel#header { font-size: 12px; font-weight: bold; color: #38bdf8; letter-spacing: 2px; }
        QLabel#title { font-size: 20px; font-weight: bold; color: #f8fafc; }
        QLabel#artist, QLabel#time { font-size: 12px; color: #94a3b8; }
        QWidget#card { border-radius: 12px; border: 1px solid #23324a; }
        QPushButton {
            background: #1e293b; color: #e2e8f0; border: 1px solid #334155;
            border-radius: 8px; padding: 7px 14px; font-size: 13px;
        }
        QPushButton:hover { background: #29394f; border-color: #38bdf8; }
        QPushButton#primary { background: #0284c7; border-color: #38bdf8; font-weight: bold; min-width: 78px; }
        QPushButton#primary:hover { background: #0369a1; }
        QComboBox, QLineEdit {
            background: #162033; color: #e2e8f0; border: 1px solid #334155;
            border-radius: 8px; padding: 6px 10px; font-size: 13px;
        }
        QComboBox::drop-down { border: none; }
        QSlider::groove:horizontal { height: 6px; background: #223048; border-radius: 3px; }
        QSlider::sub-page:horizontal { background: #38bdf8; border-radius: 3px; }
        QSlider::handle:horizontal {
            background: #e0f2fe; border: 2px solid #0284c7; width: 14px; height: 14px;
            margin: -5px 0; border-radius: 7px;
        }
        QTableWidget#playlist {
            background: #111a2b; alternate-background-color: #142035;
            border: 1px solid #23324a; border-radius: 10px;
            outline: none; font-size: 13px; padding: 4px;
        }
        QTableWidget#playlist::item { padding: 8px 10px; border-bottom: 1px solid #1b2940; }
        QTableWidget#playlist::item:selected { background: #1d4ed8; color: #ffffff; }
        QHeaderView::section {
            background: #18243a; color: #94a3b8; border: none;
            padding: 8px 10px; font-size: 12px;
        }
    )");
    table_->setAlternatingRowColors(true);
}

void MainWindow::refreshTable() {
    QString filter = searchEdit_ ? searchEdit_->text().trimmed() : QString();
    table_->setRowCount(static_cast<int>(tracks_.size()));
    for (size_t i = 0; i < tracks_.size(); ++i) {
        const Track& t = tracks_[i];
        auto* item0 = new QTableWidgetItem(toQ(t.name));
        auto* item1 = new QTableWidgetItem(toQ(t.artist));
        auto* item2 = new QTableWidgetItem(t.seconds > 0 ? formatTime(t.seconds * 1000) : "--:--");
        item2->setTextAlignment(Qt::AlignCenter);
        table_->setItem(static_cast<int>(i), 0, item0);
        table_->setItem(static_cast<int>(i), 1, item1);
        table_->setItem(static_cast<int>(i), 2, item2);
        bool match = filter.isEmpty() || toQ(t.name).contains(filter, Qt::CaseInsensitive) ||
                     toQ(t.artist).contains(filter, Qt::CaseInsensitive);
        table_->setRowHidden(static_cast<int>(i), !match);
    }
    if (current_ >= 0 && current_ < static_cast<int>(tracks_.size()))
        table_->selectRow(current_);
}

void MainWindow::updateNowPlaying() {
    if (current_ < 0 || current_ >= static_cast<int>(tracks_.size())) {
        titleLabel_->setText("歌单为空");
        artistLabel_->setText("");
        playButton_->setText("播放");
        return;
    }
    titleLabel_->setText(toQ(tracks_[current_].name));
    artistLabel_->setText(toQ(tracks_[current_].artist));
    playButton_->setText(player_.state() == "playing" ? "暂停" : "播放");
    table_->selectRow(current_);
}

bool MainWindow::playIndex(int idx, bool recordHistory) {
    if (tracks_.empty()) return false;
    int n = static_cast<int>(tracks_.size());
    idx = (idx % n + n) % n;
    if (recordHistory && current_ >= 0 && current_ != idx) history_.push_back(current_);
    current_ = idx;
    player_.open(tracks_[idx].path, volumeSlider_->value() * 10);
    player_.play();
    updateNowPlaying();
    return true;
}

void MainWindow::autoAdvance() {
    int n = static_cast<int>(tracks_.size());
    if (n == 0 || current_ < 0) return;
    if (mode_ == PlayMode::LoopOne) { player_.seek(0); player_.play(); return; }
    if (mode_ == PlayMode::Shuffle && n > 1) {
        std::mt19937 rng(std::random_device{}());
        std::uniform_int_distribution<int> dist(0, n - 2);
        int off = dist(rng);
        if (off >= current_) ++off;
        playIndex(off);
        return;
    }
    int nxt = current_ + 1;
    if (nxt >= n) {
        if (mode_ == PlayMode::Order) { player_.stop(); updateNowPlaying(); return; }
        nxt = 0;
    }
    playIndex(nxt);
}

void MainWindow::computeSpectrum() {
    levels_.resize(kBands);
    levels_.fill(0.04);
    if (current_ < 0 || current_ >= static_cast<int>(tracks_.size()) ||
        player_.state() != "playing") {
        visualizer_->setTargetLevels(levels_);
        return;
    }
    const Track& t = tracks_[current_];
    // 对 16-bit PCM WAV 读取当前播放位置附近的采样，做 28 频段 DFT
    if (t.sampleRate > 0 && t.bits == 16 && t.dataSize > 0) {
        int bytesPerFrame = t.channels * 2;
        uint64_t offset = t.dataOffset +
            static_cast<uint64_t>(player_.positionMs() / 1000.0 * t.sampleRate) * bytesPerFrame;
        offset -= offset % bytesPerFrame;
        std::ifstream in(t.path, std::ios::binary);
        if (in) {
            in.seekg(static_cast<std::streamoff>(offset));
            char buf[1024];
            in.read(buf, sizeof(buf));
            int got = static_cast<int>(in.gcount()) / bytesPerFrame;
            if (got > 16) {
                std::vector<double> samples(got);
                for (int i = 0; i < got; ++i) {
                    int16_t v = 0;
                    std::memcpy(&v, buf + i * bytesPerFrame, 2);
                    samples[i] = v / 32768.0;
                }
                for (int k = 0; k < kBands; ++k) {
                    double freq = 120.0 * std::pow(60.0, k / static_cast<double>(kBands - 1));
                    double w = 2.0 * kPi * freq / t.sampleRate;
                    double re = 0.0, im = 0.0;
                    for (int i = 0; i < got; ++i) {
                        re += samples[i] * std::cos(w * i);
                        im -= samples[i] * std::sin(w * i);
                    }
                    double mag = std::sqrt(re * re + im * im) / got;
                    double norm = std::log1p(mag * 60.0) / std::log1p(6.0);
                    levels_[k] = std::max(0.04, std::min(1.0, norm * 1.35));
                }
            }
        }
    } else {
        // 非 PCM 文件使用轻量动画占位
        double phase = player_.positionMs() / 180.0;
        for (int k = 0; k < kBands; ++k)
            levels_[k] = 0.15 + 0.45 * std::abs(std::sin(phase + k * 0.45));
    }
    visualizer_->setTargetLevels(levels_);
}

void MainWindow::onTimer() {
    if (current_ >= 0 && player_.state() == "stopped") autoAdvance();

    int len = player_.lengthMs();
    int pos = player_.positionMs();
    if (!seeking_ && len > 0) progressSlider_->setValue(std::min(1000, pos * 1000 / len));
    timeLabel_->setText(formatTime(pos) + " / " + formatTime(len));
    playButton_->setText(player_.state() == "playing" ? "暂停" : "播放");

    computeSpectrum();
    visualizer_->setActive(player_.state() == "playing");
    visualizer_->advance();
}

void MainWindow::onPlayClicked() {
    if (current_ < 0 && !tracks_.empty()) playIndex(0, false);
    else player_.toggle();
    updateNowPlaying();
}

void MainWindow::onPrevClicked() {
    if (tracks_.empty()) return;
    if (current_ >= 0 && player_.positionMs() > 3000) {
        player_.seek(0);
        player_.play();
        return;
    }
    if (!history_.empty()) {
        int target = history_.back();
        history_.pop_back();
        playIndex(target, false);
    } else {
        playIndex(current_ - 1, false);
    }
}

void MainWindow::onNextClicked() {
    if (tracks_.empty()) return;
    if (mode_ == PlayMode::LoopOne && current_ >= 0) { player_.seek(0); player_.play(); return; }
    playIndex(current_ + 1);
}

// 算法 3：Fisher-Yates 洗牌，当前歌曲保持置顶
void MainWindow::onShuffleClicked() {
    int n = static_cast<int>(tracks_.size());
    if (n < 2 || current_ < 0) return;
    std::vector<int> rest;
    for (int i = 0; i < n; ++i) if (i != current_) rest.push_back(i);
    std::mt19937 rng(std::random_device{}());
    for (int i = static_cast<int>(rest.size()) - 1; i > 0; --i) {
        std::uniform_int_distribution<int> dist(0, i);
        std::swap(rest[i], rest[dist(rng)]);
    }
    std::vector<Track> old = tracks_;
    tracks_.clear();
    tracks_.push_back(old[current_]);
    for (int idx : rest) tracks_.push_back(old[idx]);
    current_ = 0;
    history_.clear();
    refreshTable();
}

// 算法 4：std::sort + 自定义比较器
void MainWindow::onSortChanged(int index) {
    if (index <= 0) return;
    std::string curPath = current_ >= 0 ? tracks_[current_].path : "";
    std::sort(tracks_.begin(), tracks_.end(), [index](const Track& a, const Track& b) {
        if (index == 1) return a.name < b.name;
        if (index == 2) return a.artist < b.artist;
        return a.seconds < b.seconds;
    });
    if (current_ >= 0) {
        auto it = std::find_if(tracks_.begin(), tracks_.end(),
                               [&](const Track& t) { return t.path == curPath; });
        if (it != tracks_.end()) current_ = static_cast<int>(it - tracks_.begin());
    }
    refreshTable();
}

void MainWindow::onModeChanged(int index) {
    mode_ = static_cast<PlayMode>(index);
}

void MainWindow::onVolumeChanged(int value) { player_.setVolume(value * 10); }

void MainWindow::onProgressPressed() { seeking_ = true; }

void MainWindow::onProgressReleased() {
    int len = player_.lengthMs();
    if (len > 0) player_.seek(progressSlider_->value() * len / 1000);
    seeking_ = false;
}

void MainWindow::onImportClicked() {
    QString dir = QFileDialog::getExistingDirectory(this, "选择音乐文件夹");
    if (dir.isEmpty()) return;
    int added = importAudioFolder(dir.toStdString(), tracks_);
    if (added < 0) {
        QMessageBox::warning(this, "导入失败", "所选目录无法访问。");
        return;
    }
    refreshTable();
    QMessageBox::information(this, "导入完成", QString("新增 %1 首歌曲。").arg(added));
}

void MainWindow::onSearchChanged(const QString& text) {
    QString kw = text.trimmed();
    for (size_t i = 0; i < tracks_.size(); ++i) {
        bool match = kw.isEmpty() || toQ(tracks_[i].name).contains(kw, Qt::CaseInsensitive) ||
                     toQ(tracks_[i].artist).contains(kw, Qt::CaseInsensitive);
        table_->setRowHidden(static_cast<int>(i), !match);
    }
}

void MainWindow::onRowDoubleClicked(int row, int column) {
    Q_UNUSED(column);
    if (row >= 0 && row < static_cast<int>(tracks_.size())) playIndex(row);
}
