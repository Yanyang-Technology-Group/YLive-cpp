#!/bin/bash
# Build & package YLive-cpp for Linux x86_64
# Output: dist/YLive-linux64.tar.gz (includes livego + FFmpeg + FRP)
set -e

PROJECT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="$PROJECT_DIR/build"
DIST_DIR="$PROJECT_DIR/dist/YLive-linux64"
LIBS_DIR="$DIST_DIR/lib"
BINARY="$BUILD_DIR/YLive-cpp"

LIVEGO_VER="0.0.20"
FRP_VER="0.69.1"

if [ -n "$https_proxy" ]; then
    CURL_PROXY="--proxy $https_proxy"
fi

echo "═════════════════════════════════════════════════════"
echo "  YLive-cpp Linux x86_64 Build & Package"
echo "═════════════════════════════════════════════════════"

# ── 1. Build ──
echo ""
echo "─── Build ───"
if [ ! -f "$BINARY" ]; then
    cmake --build "$BUILD_DIR" -j$(nproc)
else
    echo "  Using existing build: $BINARY"
fi

# ── 2. Build patched livego (64-bit) ──
echo ""
echo "─── Build livego v${LIVEGO_VER} ───"
LIVEGO_DIR="/tmp/livego-linux64-${LIVEGO_VER}"
LIVEGO_SRC_DIR="/tmp/livego-source-${LIVEGO_VER}"
if [ ! -f "$LIVEGO_DIR/livego" ]; then
    mkdir -p "$LIVEGO_DIR"
    rm -rf "$LIVEGO_SRC_DIR"
    git clone --depth 1 --branch "$LIVEGO_VER" \
        "https://github.com/gwuhaolin/livego.git" "$LIVEGO_SRC_DIR"
    git -C "$LIVEGO_SRC_DIR" apply "$PROJECT_DIR/patches/livego-large-rtmp-packet.patch"
    (
        cd "$LIVEGO_SRC_DIR"
        CGO_ENABLED=0 go build -trimpath -ldflags="-s -w" -o "$LIVEGO_DIR/livego" .
    )
    echo "  livego: $(ls -lh "$LIVEGO_DIR/livego" | awk '{print $5}')"
else
    echo "  patched livego (cached)"
fi

# ── 3. Download FRP (64-bit) ──
echo ""
echo "─── Download FRP v${FRP_VER} ───"
FRP_TGZ="/tmp/frp-linux64-${FRP_VER}.tar.gz"
FRP_DIR="/tmp/frp-linux64-extract-${FRP_VER}"
if [ ! -f "$FRP_DIR/frpc" ]; then
    curl -sL $CURL_PROXY \
        "https://github.com/fatedier/frp/releases/download/v${FRP_VER}/frp_${FRP_VER}_linux_amd64.tar.gz" \
        -o "$FRP_TGZ"
    mkdir -p "$FRP_DIR"
    tar xzf "$FRP_TGZ" -C "$FRP_DIR/"
    rm -f "$FRP_TGZ"
    find "$FRP_DIR" -name "frpc" -type f | head -1 | xargs -I{} cp {} "$FRP_DIR/"
    find "$FRP_DIR" -name "frps" -type f | head -1 | xargs -I{} cp {} "$FRP_DIR/" 2>/dev/null || true
    echo "  frpc: $(ls -lh "$FRP_DIR/frpc" | awk '{print $5}')"
else
    echo "  frpc (cached)"
fi

# ── 4. Package ──
echo ""
echo "─── Package ───"
rm -rf "$DIST_DIR"
mkdir -p "$DIST_DIR"/{lib,platforms,fonts,libs/livego,libs/FFmpeg/bin,libs/frpc}

cp "$BINARY" "$DIST_DIR/"

# Copy exact Qt6 + ICU deps from ldd
ldd "$BINARY" | awk '/=> \// {print $3}' | while read libpath; do
    name=$(basename "$libpath")
    case "$name" in
        libQt6*.so.6|libQt6DBus*.so.6|libicui18n*.so*|libicuuc*.so*|libicudata*.so*|\
        libdouble-conversion*.so*|libmd4c*.so*|libb2*.so*|libpcre2-16*.so*|libdbus-1*.so*)
            realpath=$(readlink -f "$libpath" 2>/dev/null || echo "$libpath")
            cp "$realpath" "$LIBS_DIR/$(basename $realpath)"
            soname=$(basename "$libpath")
            if [ "$soname" != "$(basename $realpath)" ]; then
                ln -sf "$(basename $realpath)" "$LIBS_DIR/$soname" 2>/dev/null || true
            fi
            echo "  + $soname"
            ;;
    esac
done

cp /usr/lib/qt6/plugins/platforms/libqxcb.so "$DIST_DIR/platforms/"
mkdir -p "$DIST_DIR/xcbglintegrations"
find /usr/lib/qt6/plugins/xcbglintegrations -name "*.so" -exec cp {} "$DIST_DIR/xcbglintegrations/" \; 2>/dev/null || true

cp "$PROJECT_DIR/fonts/SourceHanSansCN-Bold.otf" "$DIST_DIR/fonts/"

cp "$LIVEGO_DIR/livego" "$DIST_DIR/libs/livego/livego"
chmod +x "$DIST_DIR/libs/livego/livego"

cp "$PROJECT_DIR/libs/FFmpeg/bin/ffmpeg" "$DIST_DIR/libs/FFmpeg/bin/ffmpeg"
cp "$PROJECT_DIR/libs/FFmpeg/bin/ffprobe" "$DIST_DIR/libs/FFmpeg/bin/ffprobe" 2>/dev/null || true

cp "$FRP_DIR/frpc" "$DIST_DIR/libs/frpc/frpc"
cp "$FRP_DIR/frps" "$DIST_DIR/libs/frpc/frps" 2>/dev/null || true
chmod +x "$DIST_DIR/libs/frpc/"*

cat > "$DIST_DIR/run.sh" << 'SCRIPT'
#!/bin/bash
DIR="$(cd "$(dirname "$0")" && pwd)"
export LD_LIBRARY_PATH="$DIR/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="$DIR"
exec "$DIR/YLive-cpp" "$@"
SCRIPT
chmod +x "$DIST_DIR/run.sh"

cat > "$DIST_DIR/README.txt" << EOF
Y Live v1.0.1 - Linux x86_64

运行: ./run.sh

已自带:
  livego v${LIVEGO_VER}    RTMP 推流服务器
  FFmpeg            转码引擎 (静态链接)
  FRP v${FRP_VER}   内网穿透客户端 (静态链接)
  思源黑体           字幕字体

(c)2026 晏阳技术组 GPLv3
EOF

# Verify
echo ""
echo "─── 验证依赖 ───"
LD_LIBRARY_PATH="$LIBS_DIR" ldd "$DIST_DIR/YLive-cpp" 2>&1 | grep "not found" || echo "  All libs resolved OK"

# Tar
cd "$PROJECT_DIR/dist"
rm -f YLive-linux64.tar.gz
tar czf YLive-linux64.tar.gz YLive-linux64

echo ""
echo "═════════════════════════════════════════════════════"
echo "  打包完成"
echo "  Tar: $PROJECT_DIR/dist/YLive-linux64.tar.gz ($(ls -lh "$PROJECT_DIR/dist/YLive-linux64.tar.gz" | awk '{print $5}'))"
echo "  解压后: $(du -sh "$DIST_DIR" | awk '{print $1}')"
echo "═════════════════════════════════════════════════════"
