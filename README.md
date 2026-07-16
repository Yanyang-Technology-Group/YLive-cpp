# YLive-cpp

YLive-cpp 是一个基于 Qt 6 Widgets 的 Linux/Windows 桌面端直播推流管理工具。它提供 RTMP 服务管理、字幕烧录转码、HLS 播放、HTTP-FLV、FRP 内网穿透和运行日志界面。

## 功能

- 启动和停止本地 RTMP 服务，生成 OBS 推流码。
- 使用 FFmpeg 将 RTMP/HTTP-FLV 流转为带字幕水印的 HLS 流。
- 支持字体、文字、字号、颜色、阴影的实时字幕预览。
- 内置 HLS 浏览器播放页，可选择直接提供原始 `.m3u8` 地址。
- 支持 FRP 客户端启动与配置文件选择。
- 提供普通发行包和静态 Qt Linux 发行包构建脚本。

## 依赖

开发构建需要：

- CMake 3.16+、C++17 编译器
- Qt 6：`Widgets`、`Network`
- `cpp-httplib` 开发头文件

运行推流功能需要将以下外部引擎放在指定目录：

```text
libs/livego/livego
libs/FFmpeg/bin/ffmpeg
libs/frpc/frpc
```

其中 FFmpeg 需要包含 `drawtext` 滤镜，用于烧录字幕。

## 常规构建

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/YLive-cpp
```

`build-linux.sh` 用于构建包含外部引擎的常规 Linux 发行包。

## 静态 Qt Linux 包

项目提供 `build-linux-static.sh`，用于生成 Qt 静态链接的可分发 Linux x86_64 包：

```bash
./build-linux-static.sh
```

脚本默认使用 `$HOME/qt-6.8.3-static`。可通过环境变量指定静态 Qt 前缀：

```bash
QT_STATIC_PREFIX=/path/to/static-qt ./build-linux-static.sh
```

产物为：

```text
dist/YLive-linux64-static.tar.gz
```

该包不包含 `livego`、FFmpeg 和 `frpc`，但会保留对应目录；将外部引擎放入后执行 `./run.sh` 即可。

## 使用流程

1. 在“RTMP 服务”页启动服务并获取推流码。
2. 在 OBS 中填写推流地址和推流码。
3. 配置字幕文字、字体和样式。
4. 启动转码，通过“推流信息”页的 HLS 地址观看结果。

## 许可证

本项目采用 [GNU General Public License v3.0](LICENSE) 开源。
