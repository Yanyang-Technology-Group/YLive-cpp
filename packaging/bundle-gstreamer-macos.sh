#!/usr/bin/env bash
set -euo pipefail

bundle=${1:?Pass a bundle directory}
work=${2:?Pass a build directory}
mkdir -p "$work" "$bundle/libs/gstreamer"
work=$(cd -- "$work" && pwd)
dest=$(cd -- "$bundle/libs/gstreamer" && pwd)
archive="$work/gstreamer-1.0-1.26.11-universal.pkg"
if [[ ! -f "$archive" ]]; then
    curl -fsSL --retry 3 --max-time 600 \
        https://gstreamer.freedesktop.org/data/pkg/osx/1.26.11/gstreamer-1.0-1.26.11-universal.pkg -o "$archive.part"
    mv "$archive.part" "$archive"
fi
echo 'bd6f3ad26126a6db726608f15622efaec383d672daa0a309775785d42c326f9c  '"$archive" | shasum -a 256 -c
if [[ ! -d "$work/expanded" ]]; then pkgutil --expand-full "$archive" "$work/expanded"; fi
gst=$(find "$work/expanded" -type f -name gst-launch-1.0 -print -quit)
: "${gst:?Packaged GStreamer launcher not found}"
root=$(cd -- "$(dirname -- "$gst")/.." && pwd)
for directory in bin lib libexec share etc; do
    if [[ -d "$root/$directory" ]]; then ditto "$root/$directory" "$dest/$directory"; fi
done
# Put the entire library stack next to the application, then make all load commands relocatable.
python3 - "$dest" <<'PY'
from pathlib import Path
import os
import subprocess
import sys

root = Path(sys.argv[1])
for binary in root.rglob('*'):
    if binary.is_symlink() or not binary.is_file():
        continue
    with binary.open('rb') as file:
        magic = file.read(4)
    if magic not in (b'\xcf\xfa\xed\xfe', b'\xca\xfe\xba\xbe', b'\xca\xfe\xba\xbf'):
        continue
    dependencies = subprocess.check_output(['otool', '-L', str(binary)], text=True)
    changes = []
    for dependency in dict.fromkeys(line.strip().split(' (compatibility version')[0]
                                    for line in dependencies.splitlines() if ' (compatibility version' in line):
        if not dependency.startswith('/Library/Frameworks/GStreamer.framework/'):
            continue
        library = root / 'lib' / Path(dependency).name
        if not library.exists():
            raise SystemExit(f'Missing bundled Mach-O library {dependency} required by {binary}')
        changes += ['-change', dependency, '@loader_path/' + os.path.relpath(library, binary.parent)]
    if changes:
        subprocess.run(['install_name_tool', *changes, str(binary)], check=True)
        subprocess.run(['codesign', '--force', '--sign', '-', str(binary)], check=True)
PY
