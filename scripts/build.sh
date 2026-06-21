#!/usr/bin/env bash
# scripts/build.sh — configure, build, and optionally test

set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${PROJECT_ROOT}/build"
BUILD_TYPE="${BUILD_TYPE:-Release}"
RUN_TESTS="${RUN_TESTS:-1}"
JOBS="${JOBS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)}"

echo "=== DepFixer Build Script ==="
echo "Project  : ${PROJECT_ROOT}"
echo "Build dir: ${BUILD_DIR}"
echo "Type     : ${BUILD_TYPE}"
echo "Jobs     : ${JOBS}"
echo ""

mkdir -p "${BUILD_DIR}"
cd "${BUILD_DIR}"

cmake "${PROJECT_ROOT}" \
    -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" \
    -DBUILD_TESTS="${RUN_TESTS}" \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON

cmake --build . -- -j"${JOBS}"

if [[ "${RUN_TESTS}" == "1" ]]; then
    echo ""
    echo "=== Running tests ==="
    ctest --output-on-failure -j"${JOBS}"
fi

echo ""
echo "✓ Build complete. Binary at: ${BUILD_DIR}/dep_fixer"
