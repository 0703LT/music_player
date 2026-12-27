// ============================================================
//  音乐播放器小功能 Demo (C++17 + Windows MCI)
//  功能：播放/暂停、上一首/下一首、自动切歌、音量、播放模式、
//        Fisher-Yates 洗牌、排序、搜索、导入本地音乐、合成示例 WAV
//  编译：g++ -std=c++17 -O2 -fexec-charset=GBK music_player_demo.cpp -o MusicPlayerDemo.exe -lwinmm
// ============================================================

#include <iostream>
#include <vector>
#include <string>
#include <filesystem>
#include <algorithm>
#include <random>
#include <cmath>
#include <fstream>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <chrono>
#include <windows.h>
#include <mmsystem.h>
#include <conio.h>
#include <io.h>

namespace fs = std::filesystem;

// ---------- 数据结构 ----------
struct Track {
    std::string name;    // 歌名
    std::string artist;  // 歌手
    std::string path;    // 文件路径
    int seconds = 0;     // 时长（秒）
};

enum class PlayMode { Order, LoopOne, LoopAll, Shuffle };

// ---------- 小工具 ----------
static std::string modeName(PlayMode m) {
    switch (m) {
        case PlayMode::Order:   return "顺序播放";
        case PlayMode::LoopOne: return "单曲循环";
        case PlayMode::LoopAll: return "列表循环";
        case PlayMode::Shuffle: return "随机播放";
    }
    return "未知";
}

static std::string formatTime(int sec) {
    if (sec < 0) return "--:--";
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", sec / 60, sec % 60);
    return buf;
}

static std::string lowerCopy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

// MCI 命令封装：alias 固定为 music，同一时刻只打开一首歌
static bool mci(const std::string& cmd) {
    return mciSendStringA(cmd.c_str(), nullptr, 0, nullptr) == 0;
}

static std::string mciQuery(const std::string& cmd) {
    char buf[128] = {};
    if (mciSendStringA(cmd.c_str(), buf, sizeof(buf), nullptr) != 0) return "";
    return buf;
}

// ---------- 算法 1：用正弦波合成简易 PCM WAV（让 Demo 开箱即响） ----------
// MIDI 音高转频率：A4(69) = 440Hz，每升高半音频率乘 2^(1/12)
static double midiToFreq(int midi) {
    return 440.0 * std::pow(2.0, (midi - 69) / 12.0);
}

static bool writeMelodyWav(const std::string& path,
                           const std::vector<int>& notes,
                           double noteSeconds) {
    const int sampleRate = 22050;
    std::vector<int16_t> pcm;
    pcm.reserve(static_cast<size_t>(notes.size() * noteSeconds * sampleRate));

    for (int midi : notes) {
        int total = midi > 0 ? static_cast<int>(noteSeconds * sampleRate) : 0;
        double freq = midiToFreq(midi > 0 ? midi : 60);
        for (int i = 0; i < total; ++i) {
            double t = i / static_cast<double>(sampleRate);
            double dur = noteSeconds;
            // 淡入淡出包络，避免爆音
            double env = std::min(1.0, t / 0.02) * std::min(1.0, (dur - t) / 0.08);
            if (env < 0) env = 0;
            // 基波 + 二次谐波，音色比纯正弦柔和
            double wave = 0.75 * std::sin(2 * 3.14159265 * freq * t)
                        + 0.25 * std::sin(4 * 3.14159265 * freq * t);
            pcm.push_back(static_cast<int16_t>(wave * env * 9000));
        }
    }

    uint32_t dataSize = static_cast<uint32_t>(pcm.size() * sizeof(int16_t));
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;

    // RIFF / WAVE 文件头（16-bit 单声道 PCM）
    out.write("RIFF", 4);
    uint32_t riffSize = 36 + dataSize;
    out.write(reinterpret_cast<const char*>(&riffSize), 4);
    out.write("WAVEfmt ", 8);
    uint32_t fmtSize = 16;
    out.write(reinterpret_cast<const char*>(&fmtSize), 4);
    uint16_t audioFormat = 1, channels = 1, bitsPerSample = 16;
    uint32_t byteRate = sampleRate * channels * bitsPerSample / 8;
    uint16_t blockAlign = channels * bitsPerSample / 8;
    out.write(reinterpret_cast<const char*>(&audioFormat), 2);
    out.write(reinterpret_cast<const char*>(&channels), 2);
    out.write(reinterpret_cast<const char*>(&sampleRate), 4);
    out.write(reinterpret_cast<const char*>(&byteRate), 4);
    out.write(reinterpret_cast<const char*>(&blockAlign), 2);
    out.write(reinterpret_cast<const char*>(&bitsPerSample), 2);
    out.write("data", 4);
    out.write(reinterpret_cast<const char*>(&dataSize), 4);
    out.write(reinterpret_cast<const char*>(pcm.data()), dataSize);
    return out.good();
}

// 读取 WAV 头中的时长（遍历 chunk，兼容额外元数据块）
static int wavSeconds(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return 0;
    char head[12];
    in.read(head, 12);
    if (std::string(head, 4) != "RIFF" || std::string(head + 8, 4) != "WAVE") return 0;

    uint16_t channels = 1, bits = 16;
    uint32_t rate = 0, dataSize = 0;
    while (in) {
        char id[4], sizeBuf[4];
        in.read(id, 4);
        if (in.gcount() < 4) break;
        in.read(sizeBuf, 4);
        if (in.gcount() < 4) break;
        uint32_t size = 0;
        std::memcpy(&size, sizeBuf, 4);
        std::string chunkId(id, 4);
        if (chunkId == "fmt ") {
            char fmt[16];
            in.read(fmt, std::min<uint32_t>(size, 16));
            std::memcpy(&channels, fmt + 2, 2);
            std::memcpy(&rate, fmt + 4, 4);
            std::memcpy(&bits, fmt + 14, 2);
            in.seekg((size > 16 ? size - 16 : 0) + (size % 2), std::ios::cur);
        } else if (chunkId == "data") {
            dataSize = size;
            break;
        } else {
            in.seekg(size + (size % 2), std::ios::cur);
        }
    }
    if (rate == 0 || channels == 0 || bits == 0) return 0;
    return static_cast<int>(dataSize / (rate * channels * bits / 8.0));
}

// ---------- 播放器主体 ----------
class MusicPlayer {
public:
    std::vector<Track> list;
    int current = -1;               // 当前歌曲在 list 中的下标
    int volume = 700;               // MCI 音量范围 0 ~ 1000
    PlayMode mode = PlayMode::Order;
    std::vector<int> history;       // 播放历史栈，用于“上一首”

    // 若示例音乐不存在则合成 3 首，并加入歌单
    void initDemoMusic(const fs::path& baseDir) {
        fs::path dir = baseDir / "demo_music";
        std::error_code ec;
        fs::create_directories(dir, ec);

        struct Demo {
            const char* file;
            const char* name;
            const char* artist;
            std::vector<int> notes;
            double noteSeconds;
        };
        std::vector<Demo> demos = {
            {"twinkle.wav", "小星星变奏", "Demo 合成器",
             {60,60,67,67,69,69,67, 65,65,64,64,62,62,60,
              67,67,65,65,64,64,62, 67,67,65,65,64,64,62},
             0.28},
            {"ode_to_joy.wav", "欢乐颂(片段)", "Demo 合成器",
             {64,64,65,67, 67,65,64,62, 60,60,62,64, 64,62,62,
              64,64,65,67, 67,65,64,62, 60,60,62,64, 62,60,60},
             0.26},
            {"two_tigers.wav", "两只老虎", "Demo 合成器",
             {60,62,64,60, 60,62,64,60, 64,65,67, 64,65,67,
              67,69,67,65,64,60, 67,69,67,65,64,60, 60,64,60},
             0.24}
        };

        for (const auto& d : demos) {
            fs::path file = dir / d.file;
            if (!fs::exists(file)) {
                if (!writeMelodyWav(file.string(), d.notes, d.noteSeconds)) {
                    std::cout << "生成示例音乐失败: " << file.string() << "\n";
                    continue;
                }
            }
            int sec = static_cast<int>(d.notes.size() * d.noteSeconds);
            list.push_back({d.name, d.artist, file.string(), sec});
        }
    }

    // 扫描文件夹导入 .wav / .mp3 / .m4a / .flac
    int importFolder(const std::string& dirStr) {
        std::error_code ec;
        fs::path dir(dirStr);
        if (!fs::is_directory(dir, ec)) {
            std::cout << "目录不存在: " << dirStr << "\n";
            return 0;
        }
        std::vector<fs::path> files;
        for (const auto& entry : fs::directory_iterator(dir, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            std::string ext = lowerCopy(entry.path().extension().string());
            if (ext == ".wav" || ext == ".mp3" || ext == ".m4a" || ext == ".flac")
                files.push_back(entry.path());
        }
        std::sort(files.begin(), files.end());
        int added = 0;
        for (const auto& f : files) {
            std::string name = f.stem().string();
            int sec = (lowerCopy(f.extension().string()) == ".wav") ? wavSeconds(f) : 0;
            list.push_back({name, "本地文件", f.string(), sec});
            ++added;
        }
        std::cout << "导入完成，新增 " << added << " 首歌曲。\n";
        return added;
    }

    void showList() const {
        std::cout << "\n---- 播放列表 (" << list.size() << " 首) ----\n";
        for (size_t i = 0; i < list.size(); ++i) {
            std::cout << (static_cast<int>(i) == current ? " > " : "   ")
                      << i + 1 << ". " << list[i].name
                      << "  [" << list[i].artist << "]  "
                      << formatTime(list[i].seconds) << "\n";
        }
    }

    // 播放指定下标；把上一首压入历史栈
    bool playIndex(int idx, bool recordHistory = true) {
        if (list.empty()) return false;
        idx = (idx % static_cast<int>(list.size()) + list.size()) % list.size();
        if (recordHistory && current >= 0 && current != idx) history.push_back(current);
        current = idx;

        mci("close music");
        std::string cmd = "open \"" + list[idx].path + "\" alias music";
        if (!mci(cmd)) {
            std::cout << "无法打开文件: " << list[idx].path << "\n";
            return false;
        }
        mci("set music time format milliseconds");
        mci("set music volume " + std::to_string(volume));
        mci("play music");
        return true;
    }

    void togglePlay() {
        if (current < 0) { if (!list.empty()) playIndex(0); return; }
        std::string st = lowerCopy(mciQuery("status music mode"));
        if (st == "playing") mci("pause music");
        else if (st == "paused" || st == "stopped") mci("play music");
    }

    // 切到下一首；manual=false 表示自动播完后的切歌（顺序模式到最后会停止）
    void next(bool manual = true) {
        if (list.empty()) return;
        int n = static_cast<int>(list.size());
        if (current < 0) { playIndex(0); return; }

        if (!manual && mode == PlayMode::LoopOne) { mci("seek music to 0"); mci("play music"); return; }
        if (mode == PlayMode::Shuffle && n > 1) {
            std::mt19937 rng(std::random_device{}());
            std::uniform_int_distribution<int> dist(0, n - 2);
            int off = dist(rng);
            if (off >= current) ++off;   // 尽量换到不同歌曲
            playIndex(off);
            return;
        }
        int nxt = current + 1;
        if (nxt >= n) {
            if (!manual && mode == PlayMode::Order) { mci("stop music"); return; }
            nxt = 0;
        }
        playIndex(nxt);
    }

    void prev() {
        if (list.empty()) return;
        // 已播放超过 3 秒时，先回到本曲开头（常见播放器习惯）
        if (current >= 0 && positionSec() > 3) { mci("seek music to 0"); mci("play music"); return; }
        if (!history.empty()) {
            int target = history.back();
            history.pop_back();
            playIndex(target, false);
        } else {
            playIndex(current - 1, false);
        }
    }

    // 算法 2：Fisher-Yates 洗牌（保留当前歌曲置顶）
    void shuffleList() {
        int n = static_cast<int>(list.size());
        if (n < 2 || current < 0) return;
        std::vector<int> rest;
        for (int i = 0; i < n; ++i) if (i != current) rest.push_back(i);

        std::mt19937 rng(std::random_device{}());
        for (int i = static_cast<int>(rest.size()) - 1; i > 0; --i) {
            std::uniform_int_distribution<int> dist(0, i);
            std::swap(rest[i], rest[dist(rng)]);
        }
        std::vector<Track> old = list;
        list.clear();
        list.push_back(old[current]);
        for (int idx : rest) list.push_back(old[idx]);
        current = 0;
        history.clear();
        std::cout << "已用 Fisher-Yates 算法随机打乱歌单（当前歌曲保持置顶）。\n";
    }

    // 算法 3：std::sort + 自定义比较器，排序后按路径找回当前歌曲
    void sortList(int key) {
        std::string curPath = current >= 0 ? list[current].path : "";
        std::sort(list.begin(), list.end(), [key](const Track& a, const Track& b) {
            if (key == 1) return lowerCopy(a.name) < lowerCopy(b.name);
            if (key == 2) return lowerCopy(a.artist) < lowerCopy(b.artist);
            return a.seconds < b.seconds;
        });
        if (current >= 0) {
            auto it = std::find_if(list.begin(), list.end(),
                                   [&](const Track& t) { return t.path == curPath; });
            if (it != list.end()) current = static_cast<int>(it - list.begin());
        }
        const char* label[] = {"", "歌名", "歌手", "时长"};
        std::cout << "已按" << label[key] << "排序。\n";
    }

    // 算法 4：线性模糊搜索（歌名 / 歌手），选中即播放
    void search() {
        std::cout << "请输入关键词: ";
        std::string kw;
        std::getline(std::cin, kw);
        kw = lowerCopy(kw);
        if (kw.empty()) return;

        std::vector<int> hits;
        for (size_t i = 0; i < list.size(); ++i) {
            if (lowerCopy(list[i].name).find(kw) != std::string::npos ||
                lowerCopy(list[i].artist).find(kw) != std::string::npos)
                hits.push_back(static_cast<int>(i));
        }
        if (hits.empty()) { std::cout << "没有找到匹配的歌曲。\n"; return; }
        std::cout << "找到 " << hits.size() << " 首:\n";
        for (int idx : hits)
            std::cout << "  " << idx + 1 << ". " << list[idx].name
                      << " [" << list[idx].artist << "]\n";
        std::cout << "输入序号播放(0 取消): ";
        int choice = 0;
        if (std::cin >> choice && choice > 0) {
            auto it = std::find(hits.begin(), hits.end(), choice - 1);
            if (it != hits.end()) playIndex(*it);
            else std::cout << "序号无效。\n";
        }
        std::cin.ignore(1024, '\n');
    }

    void setVolume(int percent) {
        percent = std::max(0, std::min(100, percent));
        volume = percent * 10;
        if (current >= 0) mci("set music volume " + std::to_string(volume));
    }

    std::string state() const {
        return lowerCopy(mciQuery("status music mode"));
    }

    int positionSec() const {
        return std::atoi(mciQuery("status music position").c_str()) / 1000;
    }

    int lengthSec() const {
        int ms = std::atoi(mciQuery("status music length").c_str());
        return ms > 0 ? ms / 1000 : (current >= 0 ? list[current].seconds : 0);
    }

    // 歌曲播完时自动切歌
    void tick() {
        if (current >= 0 && state() == "stopped") next(false);
    }

    // 单行状态栏 + 文本进度条
    void showStatus() const {
        std::cout << "\r" << std::string(110, ' ') << "\r";
        if (list.empty() || current < 0) {
            std::cout << "状态: 歌单为空 | 模式: " << modeName(mode)
                      << " | 音量: " << volume / 10 << "%";
            return;
        }
        const char* stateText = "待机";
        std::string st = state();
        if (st == "playing") stateText = "播放中";
        else if (st == "paused") stateText = "已暂停";
        else if (st == "stopped") stateText = "已结束";

        int pos = positionSec(), len = lengthSec();
        int barLen = 16, filled = 0;
        if (len > 0) filled = std::max(0, std::min(barLen, pos * barLen / len));

        std::cout << "[" << stateText << "] " << list[current].name
                  << " | " << formatTime(pos) << "/" << formatTime(len) << " ";
        for (int i = 0; i < barLen; ++i) std::cout << (i < filled ? '#' : '-');
        std::cout << " | " << modeName(mode) << " | 音量 " << volume / 10 << "%";
    }
};

// ---------- 菜单 ----------
static void showMenu() {
    std::cout << "\n========================================\n";
    std::cout << "         C++ 音乐播放器 Demo\n";
    std::cout << "========================================\n";
    std::cout << "  1 播放列表    2 播放/暂停    3 下一首\n";
    std::cout << "  4 上一首      5 随机洗牌     6 排序\n";
    std::cout << "  7 搜索歌曲    8 音量调节     9 播放模式\n";
    std::cout << "  0 导入文件夹  q 退出\n";
    std::cout << "----------------------------------------\n";
}

static int readInt(const std::string& prompt) {
    std::cout << prompt;
    int v = 0;
    if (std::cin >> v) { std::cin.ignore(1024, '\n'); return v; }
    std::cin.clear();
    std::cin.ignore(1024, '\n');
    return -1;
}

static void handleCommand(MusicPlayer& player, const std::string& cmd, bool& running) {
    switch (cmd[0]) {
        case '1': player.showList(); break;
        case '2': player.togglePlay(); break;
        case '3': player.next(true); break;
        case '4': player.prev(); break;
        case '5': player.shuffleList(); break;
        case '6': {
            std::cout << "排序依据: 1 歌名  2 歌手  3 时长: ";
            int key = 0;
            if (std::cin >> key && key >= 1 && key <= 3) player.sortList(key);
            else std::cout << "无效选择。\n";
            std::cin.ignore(1024, '\n');
            break;
        }
        case '7': player.search(); break;
        case '8': {
            int v = readInt("输入音量 (0-100): ");
            if (v >= 0) player.setVolume(v);
            break;
        }
        case '9': {
            std::cout << "播放模式: 1 顺序  2 单曲循环  3 列表循环  4 随机: ";
            int m = 0;
            if (std::cin >> m && m >= 1 && m <= 4)
                player.mode = static_cast<PlayMode>(m - 1);
            else std::cout << "无效选择。\n";
            std::cin.ignore(1024, '\n');
            break;
        }
        case '0': {
            std::cout << "输入文件夹路径(直接回车使用当前目录): ";
            std::string dir;
            std::getline(std::cin, dir);
            if (dir.empty()) dir = ".";
            player.importFolder(dir);
            break;
        }
        case 'q': case 'Q':
            running = false;
            break;
        default:
            std::cout << "未知指令: " << cmd << "（输入 q 退出）\n";
            break;
    }
}

int main() {
    fs::path baseDir = fs::current_path();
    MusicPlayer player;
    player.initDemoMusic(baseDir);
    if (!player.list.empty()) player.playIndex(0, false);

    showMenu();
    std::cout << "\n提示：首次运行已在 demo_music 文件夹生成 3 首合成示例音乐。\n";

    bool running = true;
    // 交互式控制台：实时刷新进度条，空闲时才读命令，避免刷屏打断输入
    if (_isatty(_fileno(stdin))) {
        auto lastTick = std::chrono::steady_clock::now();
        while (running) {
            auto now = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::milliseconds>(now - lastTick).count() >= 400) {
                player.tick();
                player.showStatus();
                std::cout << std::flush;
                lastTick = now;
            }
            if (!_kbhit()) { Sleep(40); continue; }

            std::cout << "\r" << std::string(110, ' ') << "\r";
            std::string cmd;
            std::getline(std::cin, cmd);
            if (cmd.empty() || !std::cin) { std::cin.clear(); continue; }
            handleCommand(player, cmd, running);
            player.showStatus();
            std::cout << "\n" << std::flush;
        }
    } else {
        // 重定向输入（脚本测试）：逐条读取命令
        std::string cmd;
        while (running && std::getline(std::cin, cmd)) {
            if (!cmd.empty()) handleCommand(player, cmd, running);
            player.tick();
        }
    }

    mci("stop music");
    mci("close music");
    std::cout << "\n已退出，再见！\n";
    return 0;
}
