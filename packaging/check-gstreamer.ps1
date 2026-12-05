param([Parameter(Mandatory)][string]$BundleDirectory)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $BundleDirectory 'libs/gstreamer')).Path
$gstElements = @('rtmp2src', 'rtmp2sink', 'flvdemux', 'flvmux', 'h264parse', 'openh264dec', 'videoconvert', `
    'gdkpixbufoverlay', 'x264enc', 'aacparse', 'videotestsrc', 'audiotestsrc', 'voaacenc', 'rtspclientsink', 'rtpopuspay', 'rtph264pay', 'opusenc', 'avdec_aac')
$prior = @($env:Path, $env:GST_PLUGIN_SYSTEM_PATH_1_0, $env:GST_PLUGIN_PATH_1_0, $env:GST_PLUGIN_PATH)
try {
    $env:Path = "$root/bin;$env:Path"
    $env:GST_PLUGIN_SYSTEM_PATH_1_0 = "$root/lib/gstreamer-1.0"
    $env:GST_PLUGIN_PATH_1_0 = $null
    $env:GST_PLUGIN_PATH = $null
    & "$root/bin/gst-launch-1.0.exe" --version
    if ($LASTEXITCODE -ne 0) { throw 'Packaged GStreamer launcher failed to start' }
    foreach ($element in $gstElements) {
        & "$root/bin/gst-inspect-1.0.exe" --exists $element
        if ($LASTEXITCODE -ne 0) { throw "Packaged GStreamer is missing $element" }
    }
}
finally {
    $env:Path, $env:GST_PLUGIN_SYSTEM_PATH_1_0, $env:GST_PLUGIN_PATH_1_0, $env:GST_PLUGIN_PATH = $prior
}
