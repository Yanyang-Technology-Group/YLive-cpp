param(
    [Parameter(Mandatory)][string]$BundleDirectory,
    [Parameter(Mandatory)][string]$WorkDirectory,
    [string]$VCRedistDirectory = $env:VCToolsRedistDir
)
$ErrorActionPreference = 'Stop'
$version = '1.26.11'
$archiveName = "gstreamer-1.0-msvc-x86_64-$version.msi"
$sha256 = '31cbc21fa0950b5c1e79c80959b2799805cb05a7a35953a13a9f790776137605'
$work = (New-Item -ItemType Directory -Force $WorkDirectory).FullName
$bundle = (New-Item -ItemType Directory -Force $BundleDirectory).FullName
$archive = Join-Path $work $archiveName
if (!(Test-Path -LiteralPath $archive)) {
    curl.exe --fail --location --retry 3 --max-time 600 --output "$archive.part" `
        "https://gstreamer.freedesktop.org/data/pkg/windows/$version/msvc/$archiveName"
    if ($LASTEXITCODE -ne 0) { throw 'GStreamer runtime download failed' }
    Move-Item -LiteralPath "$archive.part" -Destination $archive
}
if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne $sha256) {
    throw "GStreamer MSI checksum mismatch: $archive"
}
$expanded = Join-Path $work 'expanded'
$gst = Get-ChildItem -LiteralPath $work -Filter 'gst-launch-1.0.exe' -Recurse | Select-Object -First 1
if (!$gst) {
    $installer = Start-Process -FilePath msiexec.exe -ArgumentList "/a `"$archive`" /qn TARGETDIR=`"$expanded`"" `
        -WindowStyle Hidden -Wait -PassThru
    if ($installer.ExitCode -ne 0) { throw "GStreamer MSI extraction failed ($($installer.ExitCode))" }
    $gst = Get-ChildItem -LiteralPath $expanded -Filter 'gst-launch-1.0.exe' -Recurse | Select-Object -First 1
}
if (!$gst) { throw 'GStreamer MSI contains no gst-launch-1.0.exe' }
$root = $gst.Directory.Parent.FullName
$dest = (New-Item -ItemType Directory -Force (Join-Path $bundle 'libs/gstreamer')).FullName
# Keep the runtime layout for GStreamer's plugin scanner and gdk-pixbuf loaders.
Copy-Item -Path "$root/*" -Destination $dest -Recurse -Force

# The GStreamer MSI expects a system Visual C++ runtime. Include the redistributable DLLs app-local.
if (!$VCRedistDirectory) { throw 'Set up the Visual C++ build environment before bundling GStreamer' }
$crt = Get-ChildItem -Path (Join-Path $VCRedistDirectory 'x64/Microsoft.VC*.CRT') -Directory | Select-Object -First 1
if (!$crt) { throw "Visual C++ x64 redistributable directory not found in $VCRedistDirectory" }
foreach ($library in 'msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll') {
    Copy-Item -LiteralPath (Join-Path $crt.FullName $library) -Destination (Join-Path $dest 'bin') -Force
}
$registry = Join-Path $work 'registry.bin'
$prior = $env:GST_REGISTRY
$env:GST_REGISTRY = $registry
try { & (Join-Path $PSScriptRoot 'check-gstreamer.ps1') $bundle }
finally { $env:GST_REGISTRY = $prior }
