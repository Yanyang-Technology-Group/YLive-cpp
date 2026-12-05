#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 3 ]]; then
    echo 'Usage: bash packaging/linux-bundle.sh BUILD_DIR {Debian12-x64|ArchLinux-x64} OUTPUT.tar.gz' >&2
    exit 2
fi

build_dir=$1
platform=$2
artifact=$3
case "$platform" in
    Debian12-x64) dependencies='sudo apt-get install libqt6widgets6 libqt6network6 qt6-qpa-plugins qt6-wayland ffmpeg' ;;
    ArchLinux-x64) dependencies='sudo pacman -Syu qt6-base qt6-wayland ffmpeg' ;;
    *) echo "Unsupported Linux target: $platform" >&2; exit 2 ;;
esac

repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
bundle="$build_dir/package/$platform/YLive"
install -Dm755 "$build_dir/YLive-cpp" "$bundle/YLive-cpp"
install -Dm644 "$repo/fonts/SourceHanSansCN-Bold.otf" "$bundle/fonts/SourceHanSansCN-Bold.otf"
install -Dm644 "$repo/resources/app-icon.png" "$bundle/app-icon.png"
install -Dm644 "$repo/LICENSE" "$bundle/LICENSE"

media_version=1.21.4
media_archive="mediamtx_v${media_version}_linux_amd64.tar.gz"
curl -fsSL --retry 3 --max-time 120 \
    "https://github.com/bluenviron/mediamtx/releases/download/v${media_version}/${media_archive}" \
    -o "$build_dir/package/$media_archive"
mkdir -p "$bundle/libs/mediamtx"
tar -xzf "$build_dir/package/$media_archive" -C "$bundle/libs/mediamtx"

cat > "$bundle/README.txt" <<TXT
Y Live · $platform

1. Install the runtime dependencies:
   $dependencies
2. Extract this archive and run ./YLive-cpp from the YLive directory.

MediaMTX is included. The application uses your distribution's Qt and FFmpeg.
TXT

tar -czf "$artifact" -C "$build_dir/package/$platform" YLive
