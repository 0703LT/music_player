#pragma once

#include <cstdint>
#include <string>
#include <vector>

// 曲目信息（core 层，不依赖 Qt）
struct Track {
    std::string name;
    std::string artist;
    std::string path;
    int seconds = 0;
    int sampleRate = 0;      // WAV 采样率，供频谱分析使用
    int channels = 0;
    int bits = 0;
    uint32_t dataOffset = 44; // PCM 数据起始偏移
    uint32_t dataSize = 0;
};

enum class PlayMode { Order = 0, LoopOne = 1, LoopAll = 2, Shuffle = 3 };

// 算法 1：用正弦基波 + 二次谐波合成 PCM WAV
bool writeMelodyWav(const std::string& path,
                    const std::vector<int>& notes,
                    double noteSeconds);

// 解析 WAV 头，得到采样率/声道/位深/数据区偏移与大小
bool readWavInfo(const std::string& path, Track& track);

// 若示例音乐不存在则合成 3 首，并追加到 tracks
void createDemoTracks(const std::string& dir, std::vector<Track>& tracks);

// 扫描目录导入本地音频
int importAudioFolder(const std::string& dir, std::vector<Track>& tracks);

// Windows MCI 播放封装（Qt 6 未安装 Multimedia 模块时使用）
class MciPlayer {
public:
    MciPlayer() = default;
    ~MciPlayer();

    bool open(const std::string& path, int volume0to1000);
    void close();
    bool play();
    void pause();
    void toggle();
    void stop();
    void seek(int ms);
    void setVolume(int volume0to1000);

    std::string state() const; // "playing" / "paused" / "stopped" / ""
    int positionMs() const;
    int lengthMs() const;
    bool isOpened() const { return opened_; }

private:
    static constexpr const char* kAlias = "music_gui";
    bool opened_ = false;
};
