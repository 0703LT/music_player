#include "audio.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>

#include <windows.h>
#include <mmsystem.h>

namespace fs = std::filesystem;

static std::string lowerCopy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

static double midiToFreq(int midi) {
    return 440.0 * std::pow(2.0, (midi - 69) / 12.0);
}

bool writeMelodyWav(const std::string& path,
                    const std::vector<int>& notes,
                    double noteSeconds) {
    const int sampleRate = 22050;
    std::vector<int16_t> pcm;
    pcm.reserve(static_cast<size_t>(notes.size() * noteSeconds * sampleRate));

    for (int midi : notes) {
        int total = static_cast<int>(noteSeconds * sampleRate);
        double freq = midiToFreq(midi);
        for (int i = 0; i < total; ++i) {
            double t = i / static_cast<double>(sampleRate);
            double env = std::min(1.0, t / 0.02) * std::min(1.0, (noteSeconds - t) / 0.08);
            if (env < 0) env = 0;
            double wave = 0.75 * std::sin(2.0 * 3.14159265 * freq * t)
                        + 0.25 * std::sin(4.0 * 3.14159265 * freq * t);
            pcm.push_back(static_cast<int16_t>(wave * env * 9000));
        }
    }

    uint32_t dataSize = static_cast<uint32_t>(pcm.size() * sizeof(int16_t));
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;

    uint32_t riffSize = 36 + dataSize;
    uint16_t audioFormat = 1, channels = 1, bitsPerSample = 16;
    uint32_t byteRate = sampleRate * channels * bitsPerSample / 8;
    uint16_t blockAlign = channels * bitsPerSample / 8;

    out.write("RIFF", 4);
    out.write(reinterpret_cast<const char*>(&riffSize), 4);
    out.write("WAVEfmt ", 8);
    uint32_t fmtSize = 16;
    out.write(reinterpret_cast<const char*>(&fmtSize), 4);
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

bool readWavInfo(const std::string& path, Track& track) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    char head[12];
    in.read(head, 12);
    if (in.gcount() < 12 || std::string(head, 4) != "RIFF" ||
        std::string(head + 8, 4) != "WAVE")
        return false;

    track.sampleRate = 0;
    track.channels = 0;
    track.bits = 0;
    track.dataOffset = 44;
    track.dataSize = 0;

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
            if (in.gcount() >= 16) {
                std::memcpy(&track.channels, fmt + 2, 2);
                std::memcpy(&track.sampleRate, fmt + 4, 4);
                std::memcpy(&track.bits, fmt + 14, 2);
            }
            in.seekg((size > 16 ? size - 16 : 0) + (size % 2), std::ios::cur);
        } else if (chunkId == "data") {
            track.dataOffset = static_cast<uint32_t>(in.tellg());
            track.dataSize = size;
            break;
        } else {
            in.seekg(size + (size % 2), std::ios::cur);
        }
    }
    if (track.sampleRate <= 0 || track.channels <= 0 || track.bits <= 0) return false;
    track.seconds = static_cast<int>(track.dataSize /
                                     (track.sampleRate * track.channels * track.bits / 8.0));
    return true;
}

void createDemoTracks(const std::string& dir, std::vector<Track>& tracks) {
    std::error_code ec;
    fs::path demoDir = fs::path(dir) / "demo_music";
    fs::create_directories(demoDir, ec);

    struct Demo {
        const char* file;
        const char* name;
        const char* artist;
        std::vector<int> notes;
        double noteSeconds;
    };
    const std::vector<Demo> demos = {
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
        fs::path file = demoDir / d.file;
        if (!fs::exists(file)) {
            if (!writeMelodyWav(file.string(), d.notes, d.noteSeconds)) continue;
        }
        Track t;
        t.name = d.name;
        t.artist = d.artist;
        t.path = file.string();
        readWavInfo(t.path, t);
        if (t.seconds <= 0)
            t.seconds = static_cast<int>(d.notes.size() * d.noteSeconds);
        tracks.push_back(std::move(t));
    }
}

int importAudioFolder(const std::string& dir, std::vector<Track>& tracks) {
    std::error_code ec;
    fs::path folder(dir);
    if (!fs::is_directory(folder, ec)) return -1;

    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(folder, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        std::string ext = lowerCopy(entry.path().extension().string());
        if (ext == ".wav" || ext == ".mp3" || ext == ".m4a" || ext == ".flac")
            files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    for (const auto& f : files) {
        Track t;
        t.name = f.stem().string();
        t.artist = "本地文件";
        t.path = f.string();
        if (lowerCopy(f.extension().string()) == ".wav") readWavInfo(t.path, t);
        tracks.push_back(std::move(t));
    }
    return static_cast<int>(files.size());
}

// ---------- MciPlayer ----------
static bool mciCmd(const std::string& cmd) {
    return mciSendStringA(cmd.c_str(), nullptr, 0, nullptr) == 0;
}

static std::string mciQuery(const std::string& cmd) {
    char buf[128] = {};
    if (mciSendStringA(cmd.c_str(), buf, sizeof(buf), nullptr) != 0) return "";
    return lowerCopy(buf);
}

MciPlayer::~MciPlayer() { close(); }

void MciPlayer::close() {
    if (opened_) {
        mciCmd(std::string("close ") + kAlias);
        opened_ = false;
    }
}

bool MciPlayer::open(const std::string& path, int volume0to1000) {
    close();
    if (!mciCmd("open \"" + path + "\" alias " + kAlias)) return false;
    opened_ = true;
    mciCmd(std::string("set ") + kAlias + " time format milliseconds");
    setVolume(volume0to1000);
    return true;
}

bool MciPlayer::play() { return opened_ && mciCmd(std::string("play ") + kAlias); }
void MciPlayer::pause() { if (opened_) mciCmd(std::string("pause ") + kAlias); }
void MciPlayer::stop() { if (opened_) mciCmd(std::string("stop ") + kAlias); }
void MciPlayer::seek(int ms) {
    if (opened_) mciCmd(std::string("seek ") + kAlias + " to " + std::to_string(std::max(0, ms)));
}
void MciPlayer::setVolume(int v) {
    v = std::max(0, std::min(1000, v));
    if (opened_) mciCmd(std::string("set ") + kAlias + " volume " + std::to_string(v));
}
void MciPlayer::toggle() {
    if (!opened_) return;
    std::string st = state();
    if (st == "playing") pause();
    else play();
}
std::string MciPlayer::state() const {
    return opened_ ? mciQuery(std::string("status ") + kAlias + " mode") : "";
}
int MciPlayer::positionMs() const {
    return opened_ ? std::atoi(mciQuery(std::string("status ") + kAlias + " position").c_str()) : 0;
}
int MciPlayer::lengthMs() const {
    return opened_ ? std::atoi(mciQuery(std::string("status ") + kAlias + " length").c_str()) : 0;
}
