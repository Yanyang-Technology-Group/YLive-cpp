#!/usr/bin/env bash
set -euo pipefail

bundle=${1:?Pass a bundle directory}
work=${2:?Pass a build directory}
repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
mkdir -p "$work" "$bundle/libs/zlmediakit"
work=$(cd -- "$work" && pwd)
dest=$(cd -- "$bundle/libs/zlmediakit" && pwd)

fetch_source() {
    local project=$1 revision=$2 target=$3 archive="$work/${1##*/}-$2.tar.gz"
    if [[ ! -s "$archive" ]]; then
        curl -fsSL --retry 3 --max-time 180 "https://codeload.github.com/$project/tar.gz/$revision" -o "$archive.part"
        mv "$archive.part" "$archive"
    fi
    mkdir -p "$target"
    tar xzf "$archive" --exclude="*/.claude" --strip-components=1 -C "$target"
}

source="$work/source"
fetch_source ZLMediaKit/ZLMediaKit bfca023bd6d733b3bf820566056aa8cf1043f039 "$source"
fetch_source ZLMediaKit/ZLToolKit d7d601200f65f3111dbf9d20ed7f14d2654bbd6e "$source/3rdpart/ZLToolKit"
fetch_source open-source-parsers/jsoncpp ca98c98457b1163cca1f7d8db62827c115fec6d1 "$source/3rdpart/jsoncpp"
fetch_source ireader/media-server 21c4451ff2e4c4bb1c817e606c8b4e5deac1e719 "$source/3rdpart/media-server"
fetch_source cisco/libsrtp v2.7.0 "$work/srtp-source"
cp "$repo/packaging/zlmediakit/YLive.h" "$source/server/YLive.h"
git -C "$source" init -q
git -C "$source" apply --check "$repo/packaging/zlmediakit/ylive.patch"
git -C "$source" apply "$repo/packaging/zlmediakit/ylive.patch"

runtime=()
if [[ ${OS:-} == Windows_NT && ${CXX:-} == cl ]]; then
    runtime=(-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded -DOPENSSL_USE_STATIC_LIBS=ON)
elif [[ $(uname) == Darwin ]]; then
    runtime=(-DOPENSSL_USE_STATIC_LIBS=ON)
fi
cmake -S "$work/srtp-source" -B "$work/srtp-build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$work/srtp" -DENABLE_OPENSSL=ON -DLIBSRTP_TEST_APPS=OFF -DENABLE_WARNINGS_AS_ERRORS=OFF -DBUILD_SHARED_LIBS=OFF "${runtime[@]}"
cmake --build "$work/srtp-build" --target install --parallel 2
cmake -S "$source" -B "$work/build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$work/install" -DSRTP_PREFIX="$work/srtp" -DENABLE_API=OFF \
    -DENABLE_TESTS=OFF -DENABLE_SRT=OFF -DENABLE_RTPPROXY=ON -DENABLE_PYTHON=OFF \
    -DENABLE_OBJCOPY=OFF -DDISABLE_REPORT=ON -DENABLE_FFMPEG=OFF -DENABLE_WEBRTC=ON "${runtime[@]}"
cmake --build "$work/build" --target MediaServer --parallel "${YLIVE_BUILD_JOBS:-3}"
server=$(find "$source/release" -type f \( -name MediaServer -o -name MediaServer.exe \) -print -quit)
: "${server:?ZLMediaKit MediaServer executable is missing}"
cp "$server" "$dest/"
cp "$source/LICENSE" "$dest/LICENSE-ZLMediaKit"
for library in ZLToolKit jsoncpp media-server; do
    license=$(find "$source/3rdpart/$library" -maxdepth 1 -iname 'LICENSE*' -print -quit)
    if [[ -n "$license" ]]; then cp "$license" "$dest/LICENSE-$library"; fi
done
cp "$work/srtp-source/LICENSE" "$dest/LICENSE-libsrtp"
