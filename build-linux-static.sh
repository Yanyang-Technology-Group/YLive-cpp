#!/usr/bin/env bash
# Build a portable Linux x86_64 package with statically linked Qt.
# External engines (livego, FFmpeg, frpc) are intentionally excluded.
set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "$0")" && pwd)"
QT_STATIC_PREFIX="${QT_STATIC_PREFIX:-$HOME/qt-6.8.3-static}"
BUILD_DIR="$PROJECT_DIR/build-linux-static"
DIST_DIR="$PROJECT_DIR/dist/YLive-linux64-static"
LIB_DIR="$DIST_DIR/lib"
BINARY="$BUILD_DIR/YLive-cpp"

if [[ ! -f "$QT_STATIC_PREFIX/lib/libQt6Core.a" ]]; then
    echo "Static Qt not found: $QT_STATIC_PREFIX/lib/libQt6Core.a" >&2
    exit 1
fi

cmake -S "$PROJECT_DIR" -B "$BUILD_DIR" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$QT_STATIC_PREFIX" \
    -DYLIVE_STATIC_QT=ON
cmake --build "$BUILD_DIR" --parallel

rm -rf "$DIST_DIR"
mkdir -p "$LIB_DIR" "$DIST_DIR/fonts" "$DIST_DIR/libs/livego" \
    "$DIST_DIR/libs/FFmpeg/bin" "$DIST_DIR/libs/frpc"
cp "$BINARY" "$DIST_DIR/YLive-cpp"
cp "$PROJECT_DIR/fonts/SourceHanSansCN-Bold.otf" "$DIST_DIR/fonts/"

declare -A COPIED_LIBRARIES

copy_dependencies() {
    local binary="$1"
    local dependency
    while IFS= read -r dependency; do
        [[ -e "$dependency" ]] || continue
        local resolved name resolved_name
        resolved="$(readlink -f "$dependency")"
        name="$(basename "$dependency")"
        resolved_name="$(basename "$resolved")"

        case "$resolved_name" in
            ld-linux-*|libc.so.*|libm.so.*|libdl.so.*|libpthread.so.*|librt.so.*|libresolv.so.*|libutil.so.*|libnsl.so.*)
                continue
                ;;
        esac

        if [[ -z "${COPIED_LIBRARIES[$resolved]:-}" ]]; then
            COPIED_LIBRARIES[$resolved]=1
            cp -L "$resolved" "$LIB_DIR/$resolved_name"
            copy_dependencies "$resolved"
        fi
        if [[ "$name" != "$resolved_name" ]]; then
            ln -sf "$resolved_name" "$LIB_DIR/$name"
        fi
    done < <(ldd "$binary" | sed -nE 's/.*=> (\/[^ ]+).*/\1/p; s/^[[:space:]]*(\/[^ ]+) .*/\1/p')
}

copy_dependencies "$BINARY"

cat > "$DIST_DIR/run.sh" <<'SCRIPT'
#!/usr/bin/env bash
DIR="$(cd "$(dirname "$0")" && pwd)"
export LD_LIBRARY_PATH="$DIR/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-xcb}"
export QT_QPA_FONTDIR="$DIR/fonts"
exec "$DIR/YLive-cpp" "$@"
SCRIPT
chmod +x "$DIST_DIR/run.sh"

cat > "$DIST_DIR/README.txt" <<'README'
Y Live Linux x86_64 Static Qt Edition

Run: ./run.sh

Qt is statically linked. The package includes all remaining non-glibc runtime
libraries required by the executable. The following external engines are
intentionally excluded and must be supplied by the operator when needed:

  libs/livego/livego
  libs/FFmpeg/bin/ffmpeg
  libs/frpc/frpc

Place the executables at the paths above, then restart Y Live.
README

(
    cd "$PROJECT_DIR/dist"
    tar czf YLive-linux64-static.tar.gz "$(basename "$DIST_DIR")"
)

echo "Package: $PROJECT_DIR/dist/YLive-linux64-static.tar.gz"
echo "Executable dependencies:"
LD_LIBRARY_PATH="$LIB_DIR" ldd "$DIST_DIR/YLive-cpp"
