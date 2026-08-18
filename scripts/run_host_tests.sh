#!/usr/bin/env bash
# Build and run cadl host unit tests.
#
# Usage:
#   ./scripts/run_host_tests.sh              # Debug build + ctest
#   ./scripts/run_host_tests.sh --asan       # with AddressSanitizer
#   ./scripts/run_host_tests.sh --coverage   # with gcov instrumentation
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

BUILD_DIR="build/host"
EXTRA_ARGS=()

for arg in "$@"; do
    case "$arg" in
        --asan)
            BUILD_DIR="build/host-asan"
            EXTRA_ARGS+=("-DCADL_ENABLE_ASAN=ON")
            ;;
        --coverage)
            BUILD_DIR="build/host-coverage"
            EXTRA_ARGS+=("-DCADL_ENABLE_COVERAGE=ON")
            ;;
        *)
            echo "unknown argument: $arg" >&2
            exit 1
            ;;
    esac
done

cmake -S . -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Debug ${EXTRA_ARGS[@]+"${EXTRA_ARGS[@]}"}
cmake --build "$BUILD_DIR" -j
ctest --test-dir "$BUILD_DIR" --output-on-failure
