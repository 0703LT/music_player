# C++ 音乐播放器 · Qt 可视化版（DEMO2）

在桌面 `DEMO` 控制台版基础上增加的 **Qt 6 Widgets 图形界面版本**，保留原有全部算法与功能，并新增实时频谱可视化。

## 直接运行

双击 `MusicPlayerGui.exe`（Qt 运行库已通过 `windeployqt` 部署在本目录，无需额外配置）。首次运行会自动在 `demo_music/` 生成 3 首合成示例 WAV 并开始播放。

## 界面与功能

- **实时频谱**：28 频段 DFT，直接读取当前 WAV 播放位置的 PCM 采样计算频率能量（非 WAV 自动降级为动画占位）
- **播放控制**：播放/暂停、上一首（播放超 3 秒回到本曲开头）、下一首、进度条拖动跳转、音量滑块
- **歌单表格**：显示歌名/歌手/时长，双击任意行播放，当前曲目高亮
- **算法功能**：Fisher-Yates 随机洗牌（当前歌曲置顶）、按歌名/歌手/时长排序、关键词实时过滤搜索、播放历史栈
- **播放模式**：顺序播放 / 单曲循环 / 列表循环 / 随机播放，播完自动切歌
- **导入**：选择本地文件夹导入 `.wav / .mp3 / .m4a / .flac`

## 代码结构

| 文件 | 说明 |
| --- | --- |
| `audio.h` / `audio.cpp` | core 层：WAV 合成、WAV 头解析、目录导入、MCI 播放封装（不依赖 Qt） |
| `mainwindow.h` / `mainwindow.cpp` | UI 层：`MainWindow` 主窗口与 `VisualizerWidget` 频谱控件 |
| `main.cpp` | 程序入口 |
| `CMakeLists.txt` | CMake + Qt6 Widgets 构建配置 |
| `一键编译运行.bat` | 一键重新编译、部署 DLL 并启动 |

## 重新编译

双击 `一键编译运行.bat`，或在命令行执行：

```bash
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH="D:/Qt/6.8.3/mingw_64" -DCMAKE_BUILD_TYPE=Release
cmake --build build
D:/Qt/6.8.3/mingw_64/bin/windeployqt.exe --release MusicPlayerGui.exe
```

> 说明：本机 Qt 6.8.3 未安装 `Qt6Multimedia` 模块，因此播放后端沿用 `DEMO` 中已验证的 Win32 MCI（`winmm`）；后续接入合作仓库时，可只替换 `audio.cpp` 中的 `MciPlayer` 为 `QMediaPlayer`，UI 与歌单逻辑无需改动。
