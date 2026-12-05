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
    Debian12-x64|ArchLinux-x64) ;;
    *) echo "Unsupported Linux target: $platform" >&2; exit 2 ;;
esac

repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
bundle="$build_dir/package/$platform/YLive"
install -Dm755 "$build_dir/YLive-cpp" "$bundle/bin/YLive-cpp"
install -Dm644 "$repo/fonts/SourceHanSansCN-Bold.otf" "$bundle/fonts/SourceHanSansCN-Bold.otf"
install -Dm644 "$repo/resources/app-icon.png" "$bundle/app-icon.png"
install -Dm644 "$repo/LICENSE" "$bundle/LICENSE"
install -Dm755 "$(command -v lsof)" "$bundle/libs/diagnostics/lsof"
bash "$repo/packaging/bundle-zlmediakit.sh" "$bundle" "$build_dir/zlmediakit"
bash "$repo/packaging/bundle-frp.sh" "$bundle" linux_amd64

if command -v qtpaths6 >/dev/null; then
    qt_plugins=$(qtpaths6 --query QT_INSTALL_PLUGINS)
else
    qt_plugins=$(qmake6 -query QT_INSTALL_PLUGINS)
fi
for directory in platforms platformthemes wayland-decoration-client wayland-graphics-integration-client wayland-shell-integration xcbglintegrations imageformats tls; do
    if [[ -d "$qt_plugins/$directory" ]]; then
        mkdir -p "$bundle/plugins/$directory"
        cp -L "$qt_plugins/$directory/"*.so "$bundle/plugins/$directory/"
    fi
done
cat > "$bundle/bin/qt.conf" <<'CONF'
[Paths]
Prefix=..
Plugins=plugins
Libraries=lib
CONF

root="$bundle/libs/gstreamer"
for tool in gst-launch-1.0 gst-inspect-1.0; do
    install -Dm755 "$(command -v "$tool")" "$root/bin/$tool"
done
gst_plugins=$(pkg-config --variable=pluginsdir gstreamer-1.0)
gst_scanner=$(pkg-config --variable=pluginscannerdir gstreamer-1.0)/gst-plugin-scanner
install -Dm755 "$gst_scanner" "$root/libexec/gstreamer-1.0/gst-plugin-scanner"
for plugin in coreelements rtmp2 flv videoparsersbad openh264 videoconvertscale gdkpixbuf x264 audioparsers videotestsrc audiotestsrc voaacenc rtspclientsink rtp rtpmanager tcp udp opus audioconvert audioresample playback libav; do
    install -Dm644 "$gst_plugins/libgst$plugin.so" "$root/lib/gstreamer-1.0/libgst$plugin.so"
done

# Resolve every shipped binary and plugin while the distribution's build packages are available.
mkdir -p "$bundle/lib"
while IFS= read -r binary; do
    dependencies=$(ldd "$binary")
    if grep -q 'not found' <<< "$dependencies"; then
        echo "Unresolved library in $binary" >&2
        echo "$dependencies" >&2
        exit 1
    fi
    while read -r soname library; do
        case "$soname" in
            ld-linux*|libc.so.*|libm.so.*|libmvec.so.*|libpthread.so.*|libdl.so.*|librt.so.*|libresolv.so.*|libutil.so.*) continue ;;
        esac
        if [[ ! -f "$bundle/lib/$soname" ]]; then cp -L "$library" "$bundle/lib/$soname"; fi
    done < <(awk '$2 == "=>" && $3 ~ /^\// { print $1, $3 }' <<< "$dependencies")
done < <(find "$bundle/bin" "$bundle/plugins" "$root" "$bundle/libs/zlmediakit" "$bundle/libs/diagnostics" -type f \( -name '*.so' -o -perm -111 \))

cat > "$bundle/YLive-cpp" <<'LAUNCHER'
#!/usr/bin/env sh
set -eu
bundle=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export LD_LIBRARY_PATH="$bundle/lib"
exec "$bundle/bin/YLive-cpp" "$@"
LAUNCHER
chmod 755 "$bundle/YLive-cpp"
cat > "$bundle/README.txt" <<TXT
YLive · $platform

Extract the archive and run ./YLive-cpp from the YLive directory.
Qt, GStreamer, ZLMediaKit and the FRP client are included.
Use a matching Linux distribution with a running X11 or Wayland desktop.
TXT

tar -czf "$artifact" -C "$build_dir/package/$platform" YLive
