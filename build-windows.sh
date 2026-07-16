#!/bin/bash
# Build & package YLive-cpp for Windows x64 (cross-compilation via MinGW)
# Output: dist/YLive-cpp-win64.zip (includes livego + FFmpeg)
set -e

PROJECT_DIR="$(cd "$(dirname "$0")" && pwd)"
QT_CROSS="/usr/x86_64-w64-mingw32/qt6"
MINGW_ROOT="/usr/x86_64-w64-mingw32"
BUILD_DIR="$PROJECT_DIR/build-windows"
DIST_DIR="$PROJECT_DIR/dist/YLive-cpp-win64"
LIVEGO_VER="0.0.20"
FFMPEG_VER="8.1.2"
FRP_VER="0.69.1"

# ── configure proxy if needed ──
if [ -n "$https_proxy" ]; then
    CURL_PROXY="--proxy $https_proxy"
fi

echo "═════════════════════════════════════════════════════"
echo "  YLive-cpp Windows x64 Build & Package"
echo "═════════════════════════════════════════════════════"

# ── 1. Download livego ──
echo ""
echo "─── Download livego v${LIVEGO_VER} ───"
LIVEGO_TGZ="/tmp/livego-win-${LIVEGO_VER}.tar.gz"
LIVEGO_DIR="/tmp/livego-extract-${LIVEGO_VER}"
if [ ! -f "$LIVEGO_DIR/livego.exe" ]; then
    curl -sL $CURL_PROXY \
        "https://github.com/gwuhaolin/livego/releases/download/${LIVEGO_VER}/livego_${LIVEGO_VER}_windows_amd64.tar.gz" \
        -o "$LIVEGO_TGZ"
    mkdir -p "$LIVEGO_DIR"
    tar xzf "$LIVEGO_TGZ" -C "$LIVEGO_DIR/"
    rm -f "$LIVEGO_TGZ"
    echo "  livego.exe: $(ls -lh "$LIVEGO_DIR/livego.exe" | awk '{print $5}')"
else
    echo "  livego.exe (cached)"
fi

# ── 2. Download FRP ──
echo ""
echo "─── Download FRP v${FRP_VER} ───"
FRP_ZIP="/tmp/frp-win-${FRP_VER}.zip"
FRP_DIR="/tmp/frp-extract-${FRP_VER}"
if [ ! -f "$FRP_DIR/frpc.exe" ]; then
    curl -sL $CURL_PROXY \
        "https://github.com/fatedier/frp/releases/download/v${FRP_VER}/frp_${FRP_VER}_windows_amd64.zip" \
        -o "$FRP_ZIP"
    mkdir -p "$FRP_DIR"
    unzip -oq "$FRP_ZIP" -d "$FRP_DIR/"
    rm -f "$FRP_ZIP"
    # Flatten: move frpc/frps up
    FRP_BIN=$(find "$FRP_DIR" -name frpc.exe -type f | head -1 | xargs dirname)
    cp "$FRP_BIN/frpc.exe" "$FRP_DIR/"
    cp "$FRP_BIN/frps.exe" "$FRP_DIR/" 2>/dev/null || true
    echo "  frpc.exe: $(ls -lh "$FRP_DIR/frpc.exe" | awk '{print $5}')"
else
    echo "  frpc.exe (cached)"
fi

# ── 3. Download FFmpeg ──
echo ""
echo "─── Download FFmpeg v${FFMPEG_VER} ───"
FFMPEG_ZIP="/tmp/ffmpeg-win-${FFMPEG_VER}.zip"
FFMPEG_DIR="/tmp/ffmpeg-extract-${FFMPEG_VER}"
if [ ! -f "$FFMPEG_DIR/bin/ffmpeg.exe" ]; then
    curl -sL $CURL_PROXY \
        "https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip" \
        -o "$FFMPEG_ZIP"
    mkdir -p "$FFMPEG_DIR"
    unzip -oq "$FFMPEG_ZIP" -d "$FFMPEG_DIR/"
    rm -f "$FFMPEG_ZIP"
    # Flatten: find the actual bin dir
    FFMPEG_BIN=$(find "$FFMPEG_DIR" -name ffmpeg.exe -type f | head -1 | xargs dirname)
    mv "$FFMPEG_BIN"/* "$FFMPEG_DIR/bin/" 2>/dev/null || true
    echo "  ffmpeg.exe: $(ls -lh "$FFMPEG_DIR/bin/ffmpeg.exe" | awk '{print $5}')"
else
    echo "  ffmpeg.exe (cached)"
fi

# ── 4. Cross-compile ──
echo ""
echo "─── CMake Configure ───"
rm -rf "$BUILD_DIR"
"$QT_CROSS/bin/qt-cmake" -S "$PROJECT_DIR" -B "$BUILD_DIR" \
    -DHTTPLIB_INCLUDE_DIR="$MINGW_ROOT/include" \
    -DQT_HOST_PATH=/usr

echo ""
echo "─── Build ───"
cmake --build "$BUILD_DIR" -j$(nproc)

# ── 5. Package ──
echo ""
echo "─── Package ───"
rm -rf "$DIST_DIR"
mkdir -p "$DIST_DIR"/{platforms,styles,tls,fonts,libs/livego,libs/FFmpeg/bin,libs/frpc}

cp "$BUILD_DIR/YLive-cpp.exe" "$DIST_DIR/"
for dll in Qt6Core Qt6Gui Qt6Widgets Qt6Network; do
    cp "$QT_CROSS/bin/${dll}.dll" "$DIST_DIR/"
done
for dll in libgcc_s_seh-1 libstdc++-6 libwinpthread-1; do
    cp "$MINGW_ROOT/bin/${dll}.dll" "$DIST_DIR/"
done
cp "$QT_CROSS/plugins/platforms/qwindows.dll" "$DIST_DIR/platforms/"
cp "$QT_CROSS/plugins/styles/qmodernwindowsstyle.dll" "$DIST_DIR/styles/"
cp "$QT_CROSS/plugins/tls/qschannelbackend.dll" "$DIST_DIR/tls/"
cp "$PROJECT_DIR/fonts/SourceHanSansCN-Bold.otf" "$DIST_DIR/fonts/"
cp "$LIVEGO_DIR/livego.exe" "$DIST_DIR/libs/livego/livego.exe"
cp "$FFMPEG_DIR/bin/ffmpeg.exe" "$DIST_DIR/libs/FFmpeg/bin/ffmpeg.exe"
cp "$FFMPEG_DIR/bin/ffprobe.exe" "$DIST_DIR/libs/FFmpeg/bin/ffprobe.exe" 2>/dev/null || true
cp "$FRP_DIR/frpc.exe" "$DIST_DIR/libs/frpc/frpc.exe"
cp "$FRP_DIR/frps.exe" "$DIST_DIR/libs/frpc/frps.exe" 2>/dev/null || true

cat > "$DIST_DIR/README.txt" << 'EOF'
Y Live v1.0.1 - Windows x64

双击 YLive-cpp.exe 启动

使用步骤:
  1. RTMP 服务 → 启动 RTMP
  2. 获取推流码 → 填入 OBS
  3. OBS 推流后 字幕配置 → 转码控制 → 启动转码

已自带: livego v${LIVEGO_VER} | FFmpeg v${FFMPEG_VER} | FRP v${FRP_VER} | 思源黑体
(c)2026 晏阳技术组 GPLv3
EOF

cd "$PROJECT_DIR/dist"
rm -f YLive-cpp-win64.zip
zip -qr YLive-cpp-win64.zip YLive-cpp-win64

echo ""
echo "═════════════════════════════════════════════════════"
echo "  打包完成"
echo "  Zip: $PROJECT_DIR/dist/YLive-cpp-win64.zip ($(ls -lh "$PROJECT_DIR/dist/YLive-cpp-win64.zip" | awk '{print $5}'))"
echo "  Dir: $DIST_DIR"
echo "═════════════════════════════════════════════════════"
