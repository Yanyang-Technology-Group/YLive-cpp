#!/usr/bin/env bash
set -euo pipefail

artifact=${1:?Pass a Linux bundle archive to test}
verify_dir=${2:?Pass a fresh extraction directory}
mkdir -p "$verify_dir"
unset LD_LIBRARY_PATH QT_PLUGIN_PATH QT_QPA_PLATFORM_PLUGIN_PATH
tar -xzf "$artifact" -C "$verify_dir"
cd "$verify_dir/YLive"
./libs/mediamtx/mediamtx --version
ffmpeg -hide_banner -version > /dev/null
QT_QPA_PLATFORM=offscreen ./YLive-cpp --smoke-test
