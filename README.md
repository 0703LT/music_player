# music_player

基于 **Qt 6 (C++ / Qt Widgets) + CMake** 的桌面音乐播放器。

> 本文件先记录项目目录层次与各目录职责，后续再补充构建脚本与业务代码。

## 目录层次

```text
music_player/
├── CMakeLists.txt              # 顶层构建入口（待添加）
├── README.md                   # 项目说明（本文件）
├── .gitignore                  # Git 忽略规则
├── cmake/                      # 自定义 CMake 模块（Find*.cmake、工具链、打包脚本）
├── src/                        # 全部 C++ 源码
│   ├── main.cpp                # 程序入口（待添加）
│   ├── app/                    # 应用级：启动流程、全局配置、主题、单实例
│   ├── core/                   # 核心业务，不含界面依赖
│   │   ├── audio/              # 音频输出封装（QMediaPlayer / 解码、音量、淡入淡出）
│   │   ├── playback/           # 播放控制器：队列、播放模式、进度、状态机
│   │   ├── playlist/           # 歌单 / 播放队列数据模型（QAbstractListModel）
│   │   └── lyrics/             # 歌词解析（LRC / 逐字时间戳）与同步
│   ├── ui/                     # 界面层（Qt Widgets）
│   │   ├── mainwindow/         # 主窗口、菜单、工具栏、状态栏
│   │   ├── pages/              # 功能页面：首页、本地音乐、歌单、搜索、设置
│   │   ├── widgets/            # 可复用控件：播放条、进度条、封面、列表项
│   │   └── dialogs/            # 对话框：导入、关于、设置等
│   ├── data/                   # 数据持久化
│   │   ├── database/           # SQLite 访问、表结构、DAO/Repository
│   │   └── metadata/           # 音频标签读取（ID3/FLAC）、封面提取
│   ├── services/               # 外部服务与后台任务
│   │   ├── online/             # 在线音源 / 接口请求
│   │   ├── lyrics/             # 在线歌词获取
│   │   └── update/             # 版本检查与更新
│   └── utils/                  # 通用工具：日志、文件、字符串、配置
├── resources/                  # Qt 资源（由 .qrc 打包进程序）
│   ├── icons/                  # 图标（svg/png）
│   ├── images/                 # 图片、背景、占位封面
│   ├── fonts/                  # 字体
│   ├── qss/                    # 样式表（.qss）
│   └── translations/           # 多语言翻译（.ts / .qm）
├── tests/                      # 测试
│   ├── unit/                   # 单元测试（Qt Test / Catch2）
│   └── integration/            # 集成测试
├── docs/                       # 设计文档、接口说明、数据库设计、答辩材料
├── scripts/                    # 脚本
│   ├── build/                  # 一键构建、清理
│   └── package/                # 打包 / 安装包
├── third_party/                # 第三方库（含子模块或源码）
└── build/                      # 本地构建输出（被 .gitignore 忽略，不提交）
```

## 分层约定

- **core / data / services 不依赖 ui**：界面只调用它们暴露的接口，方便测试与替换。
- **ui 只做展示与交互**：业务状态放在 core，避免界面里堆积逻辑。
- **resources 统一用 .qrc 管理**：路径相对资源根写，如 `:/icons/play.svg`。
- **构建**：顶层 CMake + Qt 6，使用 `qt_standard_project_setup()` / `qt_add_executable()`。

## 后续待补

1. 顶层 `CMakeLists.txt` 与 `src/main.cpp`
2. 主窗口 `MainWindow` 骨架
3. 播放核心 `PlayerController` 与 `PlaylistModel`
4. SQLite 媒体库与本地导入
5. LRC 歌词解析与同步显示
