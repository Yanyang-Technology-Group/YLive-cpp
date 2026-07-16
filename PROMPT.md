# 任务：为 YLive C++ Core Engine 构建 Qt6 C++ 配套 UI

## 背景

YLive 是一个 C++ RTMP 直播推流管理工具。核心引擎已经完成（纯业务逻辑，无 UI），你需要为其构建一个 Qt6 Widgets 图形界面。

项目目录：`/home/xiaobai/下载/YLive-cpp/`
核心文件：`src/mainwindow.h`（引擎 API）、`src/config.h`（配置结构）、`src/main.cpp`（入口）

入口代码（已存在，不要修改）：

```cpp
// src/main.cpp
#include <QApplication>
#include "mainwindow.h"
int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Y Live");
    app.setApplicationVersion("1.0.1");
    app.setOrganizationName("晏阳技术组");
    MainWindow w;
    w.show();
    return app.exec();
}
```

---

## 阶段 1：视觉设计（必须首先执行）

使用 `ui-ux-pro-max` 技能搜索设计系统：

```bash
python3 ~/.opencode/skills/ui-ux-pro-max/scripts/search.py "live streaming rtmp tool dark mode enterprise" --design-system -p "Y Live"
```

关键设计要求：
- 深色主题（dark mode）直播工具桌面应用
- 左侧垂直侧边栏导航 + 右侧内容区的经典布局
- 6 个功能页面：RTMP 服务、字幕配置、推流信息、FRP 穿透、转码控制、设置
- 显示窗口标题「Y Live v1.0.1」
- 底部日志面板（绿色等宽字体）

---

## 阶段 2：Qt6 代码实现

### 核心引擎 API（MainWindow 已存在，你只需 connect 其信号/槽）

**公共槽（用于 UI 按钮触发）：**

| 槽 | 功能 |
|---|---|
| `startRtmp()` | 启动 RTMP 服务器 |
| `stopRtmp()` | 停止 RTMP 服务器 |
| `getStreamKey()` | 获取推流码 |
| `startTranscode()` | 启动字幕转码 |
| `stopTranscode()` | 停止转码 |
| `startFrp()` | 启动 FRP 内网穿透 |
| `stopFrp()` | 停止 FRP 穿透 |
| `browseFrpConfig()` | 选择 FRP 配置文件（弹出文件选择对话框） |
| `browseFont()` | 选择字体文件（弹出文件选择对话框） |
| `previewSubtitle()` | 预览字幕效果（弹出信息框） |
| `copyToClipboard(text, label)` | 复制到剪贴板并弹窗提示 |
| `updateUrls()` | 刷新推流地址 |

**信号（连接它们以更新 UI）：**

| 信号 | 参数 | 用途 |
|---|---|---|
| `logMessage(ts, msg)` | QString 时间戳, QString 消息 | 追加到日志面板 |
| `rtmpStatusChanged(running, status, connStatus)` | bool 运行中, QString 状态, QString 连接描述 | 更新 RTMP 页面状态标签 |
| `frpStatusChanged(status)` | QString 状态 | 更新 FRP 状态标签 |
| `transcodeStatusChanged(running)` | bool | 切换转码按钮启用/禁用 |
| `streamKeyReady(key)` | QString 推流码 | 显示在推流码标签中 |
| `urlsUpdated(pushUrl, hlsUrl, flvUrl)` | 3 个 QString URL | 更新推流信息页面的 URL 标签 |

**公开 Getter：**

| 方法 | 返回 |
|---|---|
| `config()` | `Config &` — 读写所有配置参数 |
| `logger()` | `LogManager *` |
| `pushUrl()` | QString 当前推流地址 |
| `streamKey()` | QString 当前推流码 |
| `isRtmpRunning()` | bool |
| `isFrpRunning()` | bool |
| `isTranscoding()` | bool |

### Config 结构（src/config.h，不要修改此文件）

```cpp
struct Config {
    int rtmpPort = 1935;           // RTMP 端口
    int hlsPort = 7002;            // HLS 端口
    int flvPort = 7001;            // FLV 端口
    int apiPort = 8090;            // API 端口
    int httpPort = 8080;           // HTTP 端口（固定值）
    QString streamName = "live";   // 流名
    QString subtitleText = "玩家ID"; // 字幕文字
    QString fontPath;              // 字体路径（自动检测）
    int fontSize = 24;             // 字号
    QString fontColor = "#FFFFFF"; // 字体颜色 hex
    bool shadowEnabled = true;     // 字幕阴影开关
    QString frpConfigPath;         // FRP 配置文件路径
    QString hlsDir = "./hls";      // HLS 输出目录
    QString livegoDir = "./libs/livego"; // livego 目录
};
```

UI 修改配置时直接写入 `mainWindow->config().fieldName = value`，读取同理。例如当用户修改端口输入框时：
```cpp
connect(portEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
    mainWindow->config().rtmpPort = text.toInt();
    mainWindow->updateUrls();
});
```

---

### 页面需求

**页面 0 — RTMP 服务参数配置：**
- 输入区域：RTMP 端口(1935)、流名(live)、HLS 端口(7002)、FLV 端口(7001)、API 端口(8090)，每个用 QLabel + QLineEdit 配对
- 输入值变更时同步写入 `config()` 并调用 `updateUrls()`
- 状态标签：服务器在线/离线、OBS 连接状态（通过 `rtmpStatusChanged` 信号更新）
- 按钮：启动 RTMP(绿色渐变)、停止(红色渐变)、获取推流码(蓝色渐变)，根据 `isRtmpRunning()` 控制启用/禁用
- 推流码显示区：只读标签 + 复制按钮（通过 `streamKeyReady` 信号更新）

**页面 1 — 字幕配置：**
- 字幕文字输入框，写入 `config().subtitleText`
- 字体文件路径显示（只读 QLineEdit）+ 浏览按钮（调用 `browseFont()`）
- 字号 QSlider 12-72，写入 `config().fontSize`
- 颜色选择按钮（QPushButton 显示当前颜色，点击弹出 QColorDialog），写入 `config().fontColor`
- 文字阴影 QCheckBox，写入 `config().shadowEnabled`
- 预览按钮（调用 `previewSubtitle()`）

**页面 2 — 推流信息：**
- 显示推流地址、HLS 播放地址、FLV 播放地址（只读 QLabel），通过 `urlsUpdated` 信号更新
- 每个地址旁有复制按钮（连接到 `copyToClipboard`）
- 服务器状态指示（通过 `rtmpStatusChanged` 信号更新）

**页面 3 — FRP 穿透：**
- 连接状态显示（通过 `frpStatusChanged` 信号更新）
- 配置文件路径（只读 QLineEdit）+ 选择按钮（调用 `browseFrpConfig()`）
- 启动/停止穿透按钮（通过 `isFrpRunning()` 控制启用/禁用）
- 提示文字

**页面 4 — 转码控制：**
- 启动/停止转码按钮（通过 `transcodeStatusChanged` 信号和 `isTranscoding()` 控制状态）
- 功能说明文字

**页面 5 — 设置：**
- 版本信息、技术栈、开源协议声明
- 版权：©2026 晏阳技术组 GPLv3

### 日志面板（所有页面共享，位于主窗口底部）：
- QGroupBox 标题「日志」，绿色等宽字体 QTextEdit
- 清空/保存按钮
- 连接 `logMessage` 信号追加日志行

---

### UI 架构要求

**布局：**

```
┌──────────┬─────────────────────────────────────────────┐
│ 侧边栏    │  [标题: Y Live v1.0.1]                      │
│ (200px)  │  [QStackedWidget: 6 个页面]                  │
│          │  [日志面板 (QGroupBox)]                       │
│ 导航菜单  │  [版权脚注]                                   │
│          │                                               │
│ Y Live   │                                               │
│ · RTMP   │                                               │
│ · 字幕   │                                               │
│ · 推流   │                                               │
│ · FRP    │                                               │
│ · 转码   │                                               │
│ · 设置   │                                               │
│  v1.0.1  │                                               │
└──────────┴─────────────────────────────────────────────┘
```

**实现方式：**
- 主窗口 centralWidget → QHBoxLayout（侧边栏 + 右侧区域）
- 右侧区域 → QVBoxLayout（标题 QLabel + QStackedWidget + 日志 QGroupBox + 脚注 QLabel）
- 侧边栏 → QWidget(200px) 包含 QListWidget 导航
- 每个页面是 QWidget，通过 `createRtmpPage()` 等方法构建，添加到 QStackedWidget
- 导航切换通过 `QListWidget::currentRowChanged` → `QStackedWidget::setCurrentIndex()`

---

### 样式约束（重要！之前多次失败的教训）

1. **绝对不要使用 `*` 或 `QWidget` 选择器设置全局 QSS color/background**

2. 深色背景通过中央 widget 的 `setAutoFillBackground(true)` + `QPalette` 设置：
```cpp
centralWidget->setAutoFillBackground(true);
QPalette pal;
pal.setColor(QPalette::Window, QColor("#0A0A0F"));
centralWidget->setPalette(pal);
```

3. 每个 QLabel、QLineEdit、QPushButton 在创建时用 `setStyleSheet()` 独立注入**完整样式**（color + background + border + padding 全部自包含，不依赖父级继承）。例如：
```cpp
auto *label = new QLabel("RTMP 端口");
label->setStyleSheet("color: #D1D5DB; background: transparent;");

auto *edit = new QLineEdit("1935");
edit->setStyleSheet(
    "color: #EDEDEF; background-color: #1A1A28; "
    "border: 1px solid rgba(255,255,255,0.08); "
    "border-radius: 8px; padding: 8px 12px; min-height: 22px;");
```

4. 日志面板 QTextEdit 用 `setFont(QFont("Courier New", 12))` + 独立 QSS：
```cpp
logArea->setStyleSheet(
    "color: #22C55E; background: #0D0D1A; "
    "border: 1px solid rgba(255,255,255,0.05); "
    "border-radius: 8px; padding: 8px;");
```

5. 侧边栏 QListWidget 使用独立 QSS（不继承主窗口样式）

6. 按钮渐变用 qlineargradient 写在各自 `setStyleSheet()` 中：
```cpp
startBtn->setStyleSheet(
    "QPushButton { border-radius: 8px; padding: 10px 20px; font-weight: bold; "
    "border: none; min-height: 24px; color: white; "
    "background-color: qlineargradient(x1:0,y1:0,x2:1,y2:1, "
    "stop:0 #22C55E, stop:1 #16A34A); }"
    "QPushButton:hover { background-color: qlineargradient(x1:0,y1:0,x2:1,y2:1, "
    "stop:0 #2ED76A, stop:1 #22C55E); }");
```

**样式色彩参考：**

| 用途 | 颜色 |
|---|---|
| 最深底色 | #0A0A0F |
| 输入框/面板底 | #1A1A28 |
| 按钮底 | #27273B |
| 卡片背景 | rgba(255,255,255,0.03) |
| 边框 | rgba(255,255,255,0.06) |
| 主文字 | #D1D5DB |
| 亮文字 | #EDEDEF |
| 暗文字 | #6B7280 / #9CA3AF |
| 强调色 | #A5B4FC / #5E6AD2 |
| 绿色(在线/成功) | #22C55E |
| 黄色(等待中) | #FBBF24 |
| 红色(离线/错误) | #EF4444 |
| 日志绿字 | #22C55E |
| 日志背景 | #0D0D1A |

---

### 文件操作规则

| 可以修改 | 不要修改 |
|---|---|
| `src/mainwindow.h` — 添加 UI 成员变量和方法声明 | `src/main.cpp` |
| `src/mainwindow.cpp` — 实现 setupUI() 和所有页面构建 | `src/config.h` |
| | `src/processmanager.h` / `src/processmanager.cpp` |
| | `src/logmanager.h` / `src/logmanager.cpp` |
| | `src/httpserver.h` / `src/httpserver.cpp` |
| | `CMakeLists.txt` |

---

### 构造流程

在 `MainWindow` 构造函数中（末尾添加）：
1. 调用 `setupUI()` 构建所有控件
2. 在 `setupUI()` 内部连接所有信号到 UI 更新逻辑
3. 导航默认选中第一项

编译命令：`cmake --build build -j$(nproc)`

---

### 记住

- 先用 ui-ux-pro-max 搜索设计系统，理解深色主题的配色和排版规范
- 所有样式自包含，不依赖 QSS 级联继承
- 通过 `config()` getter 读写所有参数
- 通过信号驱动 UI 状态更新
- 保持代码简洁，用辅助函数减少重复样式代码
