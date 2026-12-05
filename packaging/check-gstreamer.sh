#!/usr/bin/env bash
set -euo pipefail

bundle=${1:?Pass a bundle directory}
root=$(cd -- "$bundle/libs/gstreamer" && pwd)
export GST_PLUGIN_SYSTEM_PATH_1_0="$root/lib/gstreamer-1.0"
unset GST_PLUGIN_PATH GST_PLUGIN_PATH_1_0
if [[ $(uname) == Darwin ]]; then
    export DYLD_LIBRARY_PATH="$root/lib"
else
    export LD_LIBRARY_PATH="$root/lib:$(cd -- "$bundle" && pwd)/lib"
fi
if [[ -x "$root/libexec/gstreamer-1.0/gst-plugin-scanner" ]]; then
    export GST_PLUGIN_SCANNER="$root/libexec/gstreamer-1.0/gst-plugin-scanner"
fi
"$root/bin/gst-launch-1.0" --version
for element in rtmp2src rtmp2sink flvdemux flvmux h264parse openh264dec videoconvert gdkpixbufoverlay x264enc aacparse videotestsrc audiotestsrc voaacenc rtspclientsink rtpmp4gpay rtpopuspay rtph264pay opusenc avdec_aac; do
    "$root/bin/gst-inspect-1.0" --exists "$element" || { echo "Missing GStreamer element: $element" >&2; exit 1; }
done
