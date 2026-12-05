#!/usr/bin/env bash
set -euo pipefail

artifact=${1:?Pass a Linux bundle archive to test}
verify_dir=${2:?Pass a fresh extraction directory}
repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
mkdir -p "$verify_dir"
unset LD_LIBRARY_PATH QT_PLUGIN_PATH QT_QPA_PLATFORM_PLUGIN_PATH
tar -xzf "$artifact" -C "$verify_dir"
cd "$verify_dir/YLive"
LD_LIBRARY_PATH="$PWD/lib" ./libs/zlmediakit/MediaServer --version
./libs/frp/frpc --version
bash "$repo/packaging/check-gstreamer.sh" "$PWD"
QT_QPA_PLATFORM=offscreen ./YLive-cpp --smoke-test
QT_QPA_PLATFORM=offscreen ./YLive-cpp --media-smoke-test
