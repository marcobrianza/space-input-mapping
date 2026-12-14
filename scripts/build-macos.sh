#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
export DEVELOPER_DIR="${DEVELOPER_DIR:-/Applications/Xcode.app/Contents/Developer}"
cmake -S vendor/libfreenect2 -B build-driver-gpu \
 -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Release \
 -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_INSTALL_PREFIX="$PWD/native-gpu" \
 -DENABLE_OPENCL=ON -DENABLE_OPENGL=OFF -DENABLE_CUDA=OFF \
 -DBUILD_EXAMPLES=OFF -DBUILD_OPENNI2_DRIVER=OFF -DBUILD_STREAMER_RECORDER=OFF
cmake --build build-driver-gpu --parallel
cmake --install build-driver-gpu
xcodebuild -project gpu/emptyExample.xcodeproj -target emptyExample \
 -configuration Debug ARCHS=arm64 GCC_OPTIMIZATION_LEVEL=3 CODE_SIGNING_ALLOWED=NO build
