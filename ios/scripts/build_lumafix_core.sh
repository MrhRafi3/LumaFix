#!/usr/bin/env bash
set -euo pipefail

CMAKE_BIN="$(command -v cmake || echo /opt/homebrew/bin/cmake)"
if [ ! -x "${CMAKE_BIN}" ]; then
  echo "error: cmake not found in PATH or /opt/homebrew/bin/cmake" >&2
  exit 1
fi

SRC_DIR="${SRCROOT}/../native/lumafix_core"
BUILD_DIR="${TARGET_TEMP_DIR}/lumafix_core_build"
ARCH_LIST="${ARCHS// /;}"
DEPLOY_TARGET="${IPHONEOS_DEPLOYMENT_TARGET:-15.0}"

mkdir -p "${BUILD_DIR}"

"${CMAKE_BIN}" -S "${SRC_DIR}" -B "${BUILD_DIR}" \
  -DLUMAFIX_STATIC_LIB=ON \
  -DCMAKE_SYSTEM_NAME=iOS \
  -DCMAKE_OSX_ARCHITECTURES="${ARCH_LIST}" \
  -DCMAKE_OSX_SYSROOT="${SDKROOT}" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET="${DEPLOY_TARGET}" \
  -DCMAKE_BUILD_TYPE=Release

"${CMAKE_BIN}" --build "${BUILD_DIR}" --config Release -j "$(sysctl -n hw.ncpu)"
