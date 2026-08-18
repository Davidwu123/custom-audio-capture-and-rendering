#!/usr/bin/env bash
# Build libcadl.a for iOS.
#
# Usage:
#   ./build-lib.sh                 # device (iphoneos, arm64)
#   ./build-lib.sh iphoneos
#   ./build-lib.sh iphonesimulator [archs]   # e.g. iphonesimulator arm64
#
# Output: samples/ios/build/libcadl.a
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"

PLATFORM="${1:-iphoneos}"
ARCHS="${2:-arm64}"
# Xcode passes ARCHS space-separated; CMake wants semicolons.
ARCHS="${ARCHS// /;}"

case "$PLATFORM" in
    iphoneos) SDK="iphoneos" ;;
    iphonesimulator) SDK="iphonesimulator" ;;
    *)
        echo "unknown platform: $PLATFORM (expected iphoneos or iphonesimulator)" >&2
        exit 1
        ;;
esac

BUILD_DIR="$SCRIPT_DIR/build/$PLATFORM"

cmake -S "$REPO_ROOT" -B "$BUILD_DIR" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_SYSTEM_NAME=iOS \
    -DCMAKE_OSX_SYSROOT="$SDK" \
    -DCMAKE_OSX_ARCHITECTURES="$ARCHS" \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 \
    -DCADL_BUILD_TESTS=OFF
cmake --build "$BUILD_DIR" --target cadl -j

mkdir -p "$SCRIPT_DIR/build"
cp "$BUILD_DIR/src/libcadl.a" "$SCRIPT_DIR/build/libcadl.a"
echo "built $SCRIPT_DIR/build/libcadl.a ($PLATFORM, $ARCHS)"
