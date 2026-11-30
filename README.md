<div align="center">

<img src="resources/y-live-logo.svg" width="112" height="112" alt="Y Live logo">

# Y Live

### 把复杂的直播推流，变成轻松的三步开播。

<strong>跨平台 OBS 推流工作台 · 字幕水印 · HLS · WebRTC</strong>

[![Build](https://github.com/Yanyang-Technology-Group/YLive-cpp/actions/workflows/checks.yml/badge.svg)](https://github.com/Yanyang-Technology-Group/YLive-cpp/actions/workflows/checks.yml)
[![Release](https://img.shields.io/github/v/release/Yanyang-Technology-Group/YLive-cpp?display_name=tag&color=E85F45&logo=github)](https://github.com/Yanyang-Technology-Group/YLive-cpp/releases)
[![GPLv3](https://img.shields.io/badge/license-GPLv3-orange.svg)](LICENSE)
[![Qt 6](https://img.shields.io/badge/Qt-6.4%2B-41CD52?logo=qt)](https://www.qt.io/)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus)](https://isocpp.org/)
[![Windows](https://img.shields.io/badge/Windows-supported-0078D4?logo=windows)](#-下载安装)
[![macOS](https://img.shields.io/badge/macOS-supported-111111?logo=apple)](#-下载安装)
[![Debian](https://img.shields.io/badge/Debian-supported-A81D33?logo=debian)](#-下载安装)
[![Arch](https://img.shields.io/badge/Arch-supported-1793D1?logo=archlinux)](#-下载安装)

<br>

<strong>开源、清爽、省心。连接 OBS，调整字幕，把直播分享给每个人。</strong>

</div>

<br>

<div align="center">
<img src="docs/images/y-live-showcase.svg" width="96%" alt="Y Live 圆润清爽的桌面直播工作台，包含检查环境、设置字幕、连接 OBS 的三步开播引导">

<sub>一眼看懂怎么开播：先检查环境，再设置画面，然后连接 OBS。</sub>
</div>

## ✨ 专为「开始直播」这件事设计

<table>
<tr>
<td width="50%"><h3>🌱 萌新配置</h3><p>跟着「检查环境 → 准备画面 → 连接 OBS」三步引导快速开播。状态一目了然，推流地址一键复制。</p></td>
<td width="50%"><h3>🛠️ 高级配置</h3><p>切换高级模式，自行设置直播路径、网络端口、视频码率、编码预设和可选 FRP 内网穿透。</p></td>
</tr>
<tr>
<td width="50%"><h3>🎨 把字幕叠在直播画面上</h3><p>使用 FFmpeg 将 OBS 视频烧录字幕并重新发布。可以预览字幕、切换字体和文字颜色。</p></td>
<td width="50%"><h3>📡 HLS 和 WebRTC 分享</h3><p>使用 MediaMTX 提供稳定的 RTMP 推流和 HLS、WebRTC 播放，支持分享带字幕的直播。</p></td>
</tr>
<tr>
<td width="50%"><h3>☀️ 浅色和深色主题</h3><p>圆润的自绘无边框窗口、顶部导航、水滴环绕 YL 圆形 Logo 和轻快的切页动画。</p></td>
<td width="50%"><h3>🧡 配置和崩溃日志</h3><p>设置自动保存，可导入导出配置；每次启动分别记录日志，崩溃后提示打开日志目录。</p></td>
</tr>
</table>

## 🖥️ 下载安装

**[→ 前往 GitHub Releases 下载](https://github.com/Yanyang-Technology-Group/YLive-cpp/releases)**

| 系统 | 平台目标 | 发布包 |
|:--|:--|:--|
| 🪟 Windows 10 / 11 | Windows x64 | Zip 可移植版 |
| 🍎 macOS | Apple Silicon | Tar.gz 应用包 |
| 🔴 Debian 12 | x86_64 | Tar.gz 可移植版 |
| 🔷 Arch Linux | x86_64 | Tar.gz 可移植版 |

### 从源代码构建

开发构建需要 CMake 3.16+、C++17 编译器、Qt 6.4+ 的 Widgets 和 Network 模块，以及 Ninja 或 Make。

~~~~sh
git clone https://github.com/Yanyang-Technology-Group/YLive-cpp.git
cd YLive-cpp
./build.sh
~~~~

**Windows：** 使用安装了 Qt 6 的 MinGW 或 MSVC 工具链构建。

**macOS：** 使用安装了 Qt 6 的 Xcode Command Line Tools 或 Clang 构建。

**Debian / Arch Linux：** 安装系统 C++ 工具链、CMake、Qt Widgets 和 Qt Network 开发库后构建。

## 🎬 三步完成首次开播

<table>
<tr><td align="center" width="33%"><h2>1</h2><strong>确认环境</strong><br><sub>准备 MediaMTX 和 FFmpeg</sub></td><td align="center" width="33%"><h2>2</h2><strong>连接 OBS</strong><br><sub>复制 RTMP 地址和专属推流码</sub></td><td align="center" width="33%"><h2>3</h2><strong>开启直播</strong><br><sub>可选启用字幕，分享播放地址</sub></td></tr>
</table>

点击<strong>「启动直播服务」</strong>，复制首页的 RTMP 地址和推流码到 OBS「设置 → 推流」。OBS 开始推流后，可以使用<strong>「启动字幕转码」</strong>烧录水印，再分享 HLS 或 WebRTC 播放地址。

> 💡 不需要字幕时，可以直接通过 MediaMTX 发布原始 OBS 直播。

## ⚙️ 第三方媒体引擎

- [MediaMTX](https://github.com/bluenviron/mediamtx)：RTMP、HLS、WebRTC 和只开放给本机的控制 API。
- [FFmpeg](https://ffmpeg.org/)：烧录水印字幕和视频编码。
- [FRP](https://github.com/fatedier/frp)：可选的内网穿透客户端。

请分别从官方渠道安装这些引擎。可以将系统可执行文件添加到 PATH，或将可执行文件放入应用目录：

~~~~text
Y Live/
├── YLive-cpp                  （Windows 上为 YLive-cpp.exe）
├── libs/
│   ├── mediamtx/mediamtx      （Windows 上为 mediamtx.exe）
│   ├── ffmpeg/ffmpeg          （Windows 上为 ffmpeg.exe）
│   └── frp/frpc               （可选）
└── fonts/SourceHanSansCN-Bold.otf
~~~~

Y Live 不内嵌第三方可执行文件，允许用户按自己的系统选择媒体服务版本。

<details>
<summary><strong>高级用户：关于推流权限、码率与直播地址</strong></summary>

<p>MediaMTX 仅对本机开启管理 API；随机推流码随配置保存在本机。带字幕的 HLS 和 WebRTC 地址只在字幕转码正在运行时可用。WebRTC 的外网访问还需要相应的网络转发配置。</p>
</details>

## 💬 反馈与贡献

🐛 [报告问题](https://github.com/Yanyang-Technology-Group/YLive-cpp/issues/new?template=bug_report.yml) · ✨ [提出功能建议](https://github.com/Yanyang-Technology-Group/YLive-cpp/issues/new?template=feature_request.yml) · 🗨️ [参与讨论](https://github.com/Yanyang-Technology-Group/YLive-cpp/discussions)

每次提交和 PR 都会自动检查 Windows、macOS、Debian 和 Arch Linux 构建与配置测试。

<div align="center">
<br>
<img src="resources/y-live-logo.svg" width="52" height="52" alt="圆形 YL logo">

<strong>Y × L · 让开播，自然发生。</strong>

[![Stars](https://img.shields.io/github/stars/Yanyang-Technology-Group/YLive-cpp?style=social)](https://github.com/Yanyang-Technology-Group/YLive-cpp/stargazers)
[![Watchers](https://img.shields.io/github/watchers/Yanyang-Technology-Group/YLive-cpp?style=social)](https://github.com/Yanyang-Technology-Group/YLive-cpp/watchers)
</div>

<br>

<div align="center"><sub>Y Live · Yanyang Technology Group · GPL-3.0</sub></div>
