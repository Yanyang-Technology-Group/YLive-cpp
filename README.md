<div align="center">

<img src="resources/app-icon.png" width="112" height="112" alt="YLive logo">

# YLive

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
<img src="docs/images/overview-light.png" width="96%" alt="YLive 浅色主题的直播概览">

<img src="docs/images/captions-dark.png" width="47%" alt="深色主题的字幕预览">
<img src="docs/images/settings-dark.png" width="47%" alt="深色主题的外观设置">
</div>

## ✨ 专为「开始直播」这件事设计

<table>
<tr>
<td width="50%"><h3>🎬 直播概览</h3><p>查看媒体组件和 OBS 推流状态，启动直播服务，一键复制推流地址。</p></td>
<td width="50%"><h3>🛠️ 集中设置</h3><p>在设置页调整直播路径、网络端口、视频码率和编码预设，也可选择 FRP 内网穿透配置。</p></td>
</tr>
<tr>
<td width="50%"><h3>🎨 把字幕叠在直播画面上</h3><p>使用 GStreamer 将 OBS 视频烧录字幕并重新发布。可以预览字幕、切换字体和文字颜色。</p></td>
<td width="50%"><h3>📡 HLS 和 WebRTC 分享</h3><p>使用 ZLMediaKit 提供稳定的 RTMP 推流和 HLS、WebRTC 播放，支持分享带字幕的直播。</p></td>
</tr>
<tr>
<td width="50%"><h3>☀️ 浅色和深色主题</h3><p>在「设置 → 外观」切换浅色和深色主题。开屏与组件回弹动画可在同一页面开关。</p></td>
<td width="50%"><h3>🧡 配置和崩溃日志</h3><p>导出配置时保存 FRP 主配置文件。每次启动单独记录日志，崩溃后可以直接打开日志目录。</p></td>
</tr>
</table>

## 🖥️ 下载安装

**[→ 前往 GitHub Releases 下载](https://github.com/Yanyang-Technology-Group/YLive-cpp/releases)**

| 系统 | 平台目标 | 发布包 |
|:--|:--|:--|
| 🪟 Windows 10 / 11 | Windows x64 | Zip 可移植版 |
| 🍎 macOS | Apple Silicon | Tar.gz 应用包 |
| 🔴 Debian 12 | x86_64 | Tar.gz，附带应用运行库 |
| 🔷 Arch Linux | x86_64 | Tar.gz，附带应用运行库 |

解压后打开应用即可。Linux 包需要对应发行版和正常运行的 X11 或 Wayland 桌面，从解压目录运行 `./YLive-cpp`。

<details>
<summary><strong>Windows 代码签名与 SmartScreen</strong></summary>

Windows 使用 Authenticode 验证发布者身份。此前未签名的版本和本地构建可能触发 SmartScreen 提示。可在 `YLive-cpp.exe` 的「属性 → 数字签名」中查看发布者，或在解压后的目录运行以下命令。

```powershell
Get-AuthenticodeSignature -LiteralPath .\YLive-cpp.exe | Select-Object Status, SignerCertificate
```

维护者可在 Azure Artifact Signing 完成发布者身份验证，创建 **Public Trust** 证书配置。为 GitHub Actions 设置 OIDC 联合身份，限定到本仓库的 `main` 分支，并授予该身份 **Artifact Signing Certificate Profile Signer** 角色。

| GitHub Actions 设置 | 所需值 |
|:--|:--|
| Secrets | `AZURE_CLIENT_ID`、`AZURE_TENANT_ID`、`AZURE_SUBSCRIPTION_ID` |
| Variables | `WINDOWS_SIGNING_ENDPOINT`、`WINDOWS_SIGNING_ACCOUNT`、`WINDOWS_SIGNING_PROFILE` |
| 启用变量 | `WINDOWS_SIGNING_ENABLED` 设为 `true` |

启用后，从 `main` 运行「Package & publish」。工作流会为 `YLive-cpp.exe` 签名、加上时间戳并验证，再生成 Windows ZIP。SmartScreen 也会参考应用信誉与设备策略。

[Microsoft 的 GitHub OIDC 配置说明](https://learn.microsoft.com/azure/developer/github/connect-from-azure) · [Artifact Signing 集成说明](https://learn.microsoft.com/azure/artifact-signing/how-to-signing-integrations)

</details>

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
<tr><td align="center" width="33%"><h2>1</h2><strong>确认环境</strong><br><sub>解压并启动 YLive</sub></td><td align="center" width="33%"><h2>2</h2><strong>连接 OBS</strong><br><sub>复制 RTMP 地址和专属推流码</sub></td><td align="center" width="33%"><h2>3</h2><strong>开启直播</strong><br><sub>可选启用字幕，分享播放地址</sub></td></tr>
</table>

点击<strong>「启动直播服务」</strong>，复制首页的 RTMP 地址和推流码到 OBS「设置 → 推流」。OBS 开始推流后，可以使用<strong>「启动字幕转码」</strong>烧录水印，再分享 HLS 或 WebRTC 播放地址。

> 💡 不需要字幕时，可以直接通过 ZLMediaKit 发布原始 OBS 直播。

「播放地址」页可以生成或自定义推流码。自定义码支持 6–64 位英文字母、数字、下划线和短横线，保存后请同步更新 OBS。

在「设置 → 服务与编码」可以自定义端口，也可以独立开关 RTMP、HLS、WebRTC 和本机管理 API。停服后关闭协议会立即释放它的端口。绿点表示端口已预留，红点显示占用状态。

## ⚙️ 第三方媒体引擎

- [ZLMediaKit](https://github.com/ZLMediaKit/ZLMediaKit) 接收 RTMP 推流并提供 HLS、WebRTC 播放与本机 API。
- [GStreamer](https://gstreamer.freedesktop.org/) 叠加字幕、编码视频，并将直播音频转换成浏览器 WebRTC 支持的 Opus。
- [FRP](https://github.com/fatedier/frp) 提供内网穿透客户端。在「设置 → FRP」选择与服务端匹配的 `frpc.toml`。

发布包附带 Qt、媒体运行时、插件和 `frpc`。配置备份包含 `frpc.toml` 的原始内容，导入后会恢复一份可用的主配置文件。FRP 引用的其他文件需要随同迁移。

~~~~text
YLive/
├── YLive-cpp
├── libs/
│   ├── zlmediakit/MediaServer
│   ├── gstreamer/bin/gst-launch-1.0
│   └── frp/frpc
└── fonts/SourceHanSansCN-Bold.otf
~~~~

<details>
<summary><strong>高级用户：关于推流权限、码率与直播地址</strong></summary>

<p>ZLMediaKit 仅对本机开启管理 API；随机推流码随配置保存在本机。带字幕的 HLS 和 WebRTC 地址只在字幕转码正在运行时可用。WebRTC 的外网访问还需要相应的网络转发配置。</p>
</details>

## 💬 反馈与贡献

🐛 [报告问题](https://github.com/Yanyang-Technology-Group/YLive-cpp/issues/new?template=bug_report.yml) · ✨ [提出功能建议](https://github.com/Yanyang-Technology-Group/YLive-cpp/issues/new?template=feature_request.yml) · 🗨️ [参与讨论](https://github.com/Yanyang-Technology-Group/YLive-cpp/discussions)

每次提交和 PR 都会在 Windows、macOS、Debian 和 Arch Linux 上编译并验证配置与界面。Debian 和 Arch Linux 还会实际打包并从解压目录启动。

感谢龙腾猫跃开发的 [Plain Craft Launcher](https://github.com/Meloong-Git/PCL)，YLive 的导航和动画设计参考了该项目。

<div align="center">
<br>
<img src="resources/app-icon.png" width="52" height="52" alt="YLive logo">

<strong>Y × L · 让开播，自然发生。</strong>

[![Stars](https://img.shields.io/github/stars/Yanyang-Technology-Group/YLive-cpp?style=social)](https://github.com/Yanyang-Technology-Group/YLive-cpp/stargazers)
[![Watchers](https://img.shields.io/github/watchers/Yanyang-Technology-Group/YLive-cpp?style=social)](https://github.com/Yanyang-Technology-Group/YLive-cpp/watchers)
</div>

<br>

<div align="center"><sub>YLive · Yanyang Technology Group · GPL-3.0</sub></div>
