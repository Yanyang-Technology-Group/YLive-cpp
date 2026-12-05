#!/usr/bin/env bash
set -euo pipefail

bundle=${1:?Pass the application directory}
platform=${2:?Pass a supported FRP platform}
version=0.72.0
binary=frpc
extension=tar.gz
case "$platform" in
    windows_amd64)
        binary=frpc.exe
        extension=zip
        digest=5197c1b69564089cdc229fc1260a0e25db1e722b1b7db45fe1542c3c43edf9ae ;;
    darwin_arm64)
        digest=6e8576c5b6b9914a86850f6ff4fb81c5a09e706f91f70f64d5f398558bdc9db8 ;;
    linux_amd64)
        digest=daf719b32ca2778770bb92955e231a07414d754378b9af328aa2642862479804 ;;
    *) echo "Unsupported FRP target: $platform" >&2; exit 2 ;;
esac

folder="frp_${version}_${platform}"
archive=${3:-}
if [[ -z "$archive" ]]; then
    archive=$(mktemp)
    trap 'rm -f -- "$archive"' EXIT
    curl -fsSL --retry 3 --max-time 180 \
        "https://github.com/fatedier/frp/releases/download/v$version/$folder.$extension" -o "$archive"
fi
if [[ "$platform" == darwin_arm64 ]]; then
    printf '%s  %s\n' "$digest" "$archive" | shasum -a 256 -c -
else
    printf '%s  %s\n' "$digest" "$archive" | sha256sum -c -
fi

mkdir -p "$bundle/libs/frp"
for member in "$binary" LICENSE frpc.toml; do
    if [[ "$extension" == zip ]]; then
        unzip -p "$archive" "$folder/$member" > "$bundle/libs/frp/$member"
    else
        tar -xOf "$archive" "$folder/$member" > "$bundle/libs/frp/$member"
    fi
done
chmod 755 "$bundle/libs/frp/$binary"
