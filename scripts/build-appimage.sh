#!/usr/bin/env bash
set -euo pipefail

# Build a Viceroy-only Linux AppImage (the asset viewer is not included).
#
# Usage: scripts/build-appimage.sh [output-dir]
#
# Requirements: CMake 3.20+, a C++23 compiler, SDL2 / SDL2_mixer development
# packages, dpkg (Debian/Ubuntu, used to locate copyright files), and network
# access to download linuxdeploy if it is not already on PATH.

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${1:-$REPO_ROOT/build-appimage}"
BUILD_DIR="$OUT_DIR/build"
APPDIR="$OUT_DIR/AppDir"
ARCH="$(uname -m)"

mkdir -p "$OUT_DIR"
rm -rf "$APPDIR"

cmake -S "$REPO_ROOT" -B "$BUILD_DIR" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DBUILD_VIEWER=OFF \
    -DBUILD_TOOLS=OFF \
    -DBUILD_TESTS=OFF
cmake --build "$BUILD_DIR" --target viceroy --parallel
DESTDIR="$APPDIR" cmake --install "$BUILD_DIR" --strip

LINUXDEPLOY="$(command -v linuxdeploy || true)"
if [[ -z "$LINUXDEPLOY" ]]; then
    LINUXDEPLOY="$OUT_DIR/linuxdeploy-$ARCH.AppImage"
    if [[ ! -x "$LINUXDEPLOY" ]]; then
        curl -fsSL -o "$LINUXDEPLOY" \
            "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-$ARCH.AppImage"
        chmod +x "$LINUXDEPLOY"
    fi
fi
export APPIMAGE_EXTRACT_AND_RUN=1

DESKTOP_FILE="$APPDIR/usr/share/applications/io.github.maximecarey.Viceroy.desktop"
ICON_FILE="$APPDIR/usr/share/icons/hicolor/256x256/apps/io.github.maximecarey.Viceroy.png"

# 1. Populate AppDir with bundled shared libraries (no AppImage output yet)
"$LINUXDEPLOY" --appdir "$APPDIR" \
    --executable "$APPDIR/usr/bin/viceroy" \
    --desktop-file "$DESKTOP_FILE" \
    --icon-file "$ICON_FILE"

# 2. Bundle copyright/license files for every shared library linuxdeploy copied
LIC_DIR="$APPDIR/usr/share/doc/Viceroy/licenses"
SUMMARY="$APPDIR/usr/share/doc/Viceroy/THIRD_PARTY_LICENSES.txt"
mkdir -p "$LIC_DIR"
{
    echo "Third-Party Runtime Libraries & Licenses"
    echo "========================================"
    echo
    echo "This AppImage bundles the following third-party runtime shared libraries."
    echo "Their license texts are included under licenses/<package>/ alongside Viceroy's"
    echo "GNU General Public License v3 (LICENSE)."
    echo
} > "$SUMMARY"

shopt -s nullglob
for lib in "$APPDIR"/usr/lib/*.so*; do
    name="$(basename "$lib")"
    pkg=""
    if command -v dpkg >/dev/null 2>&1; then
        pkg="$(dpkg -S "/$name" 2>/dev/null | head -n1 | cut -d: -f1 || true)"
        if [[ -z "$pkg" ]]; then
            pkg="$(dpkg -S "$name" 2>/dev/null | head -n1 | cut -d: -f1 || true)"
        fi
    fi
    echo "* $name (package: ${pkg:-unknown})" >> "$SUMMARY"
    if [[ -n "$pkg" && -f "/usr/share/doc/$pkg/copyright" ]]; then
        mkdir -p "$LIC_DIR/$pkg"
        cp "/usr/share/doc/$pkg/copyright" "$LIC_DIR/$pkg/copyright"
        echo "    License file: licenses/$pkg/copyright" >> "$SUMMARY"
    else
        echo "    License file: (refer to upstream distribution)" >> "$SUMMARY"
    fi
done

# 3. Ensure top-level AppDir icon (.DirIcon) and legacy AppStream alias exist for appimagetool
cp "$ICON_FILE" "$APPDIR/io.github.maximecarey.Viceroy.png"
ln -sf "io.github.maximecarey.Viceroy.png" "$APPDIR/.DirIcon"
if [[ -f "$APPDIR/usr/share/metainfo/io.github.maximecarey.Viceroy.metainfo.xml" ]]; then
    ln -sf "io.github.maximecarey.Viceroy.metainfo.xml" \
        "$APPDIR/usr/share/metainfo/io.github.maximecarey.Viceroy.appdata.xml"
fi

# 4. Pack the AppImage
VERSION="$(sed -n 's/.*constexpr const char\* VERSION = "\(.*\)";.*/\1/p' "$BUILD_DIR/src/viceroy/include/Version.h" | head -n1)"
if [[ -z "$VERSION" ]]; then
    VERSION="$(git -C "$REPO_ROOT" describe --tags --abbrev=0 2>/dev/null || echo dev)"
fi
export LINUXDEPLOY_OUTPUT_VERSION="$VERSION"
(
    cd "$OUT_DIR"
    "$LINUXDEPLOY" --appdir "$APPDIR" --output appimage
)

echo "AppImage written to: $(ls -1 "$OUT_DIR"/Viceroy-*.AppImage | head -n1)"
