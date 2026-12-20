#!/bin/bash
# Build the Soul Android engine for Linux with a glibc level compatible
# with Ubuntu 22.04 (jammy). Run from anywhere; paths are repo-relative.
set -e

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="$REPO_ROOT/build/debian"

rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"

echo "=== CMake configure (Release) ==="
cmake "$REPO_ROOT" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr

echo "=== Build ==="
make -j"$(nproc)"

echo "=== Output binaries ==="
ls -la "$BUILD_DIR/soul" "$BUILD_DIR/soul_android"

echo "=== Max glibc symbol version (<= 2.35 works on Ubuntu 22.04) ==="
for b in soul soul_android; do
    printf '%s: ' "$b"
    objdump -T "$BUILD_DIR/$b" | grep -o 'GLIBC_2\.[0-9]*' | sed 's/GLIBC_//' | sort -uV | tail -1
done
