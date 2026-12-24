#!/usr/bin/env bash
#
# Edition:
##  24/12/2026 by Tsukini
#
# File Name:
##  bundle_windows.sh
#
# File Description:
##  Cross compile xdesk.exe (MinGW-w64), pack it with every dll it needs (stripped): dist/xdesk-windows-x64.zip,
##  and with --installer the setup: dist/xdesk-windows-x64-setup.exe (NSIS, LZMA)
#
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SYSROOT="${MINGW_SYSROOT:-/usr/x86_64-w64-mingw32/sys-root/mingw}"
BUILD="$ROOT/build-windows"
DIST="$ROOT/dist/xdesk-windows-x64"
ZIP="$ROOT/dist/xdesk-windows-x64.zip"
SETUP="$ROOT/dist/xdesk-windows-x64-setup.exe"
OBJDUMP="${OBJDUMP:-x86_64-w64-mingw32-objdump}"
STRIP="${STRIP:-x86_64-w64-mingw32-strip}"
MAKENSIS="${MAKENSIS:-makensis}" # (mingw32-nsis)
BUILD_EXE=1
INSTALLER=0

usage() {
    echo "Usage: scripts/bundle_windows.sh [--no-build] [--installer]"
    echo "  --no-build   pack the xdesk.exe already built at the root (the CI builds it with the packages)"
    echo "  --installer  also build the setup (NSIS: mingw32-nsis, MAKENSIS=<command> for another makensis)"
    exit 1
}

for arg in "$@"; do
    case "$arg" in
        --no-build) BUILD_EXE=0 ;;
        --installer) INSTALLER=1 ;;
        -h|--help) usage ;;
        *) echo "Error: unknown argument '$arg'" >&2; usage ;;
    esac
done

die() { echo "bundle_windows: $*" >&2; exit 1; }
[[ -d "$SYSROOT/bin" ]] || die "MinGW sysroot not found ($SYSROOT)"
[[ -f "$SYSROOT/lib/qt6/plugins/platforms/qwindows.dll" ]] || die "Qt 6 for MinGW missing: sudo dnf install mingw64-gcc-c++ mingw64-qt6-qtbase mingw64-openssl mingw64-libjpeg-turbo (+ mingw64-libutils from the libutils mirror)"
command -v "$OBJDUMP" > /dev/null || die "$OBJDUMP missing (mingw64-binutils)"
command -v zip > /dev/null || die "zip missing"
command -v "$STRIP" > /dev/null || die "$STRIP missing (mingw64-binutils)"
if [[ "$INSTALLER" -eq 1 ]]; then
    command -v "${MAKENSIS%% *}" > /dev/null || die "makensis missing (sudo dnf install mingw32-nsis)"
fi

# Build
if [[ "$BUILD_EXE" -eq 1 ]]; then
    cmake -S "$ROOT" -B "$BUILD" -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/toolchain/mingw-w64.cmake" -DCMAKE_BUILD_TYPE=Optimized \
        -DQt6_DIR="$SYSROOT/lib/cmake/Qt6" -DCMAKE_PREFIX_PATH="$SYSROOT"
    cmake --build "$BUILD" --parallel
fi
[[ -f "$ROOT/xdesk.exe" ]] || die "xdesk.exe not built"

# The exe, the Qt plugins it loads at run time, then every dll they import (recursively, from the sysroot)
rm -rf "$DIST"
mkdir -p "$DIST/platforms" "$DIST/tls" "$DIST/styles" "$DIST/imageformats"
cp "$ROOT/xdesk.exe" "$DIST/"
QT_PLUGINS="$SYSROOT/lib/qt6/plugins"
cp "$QT_PLUGINS/platforms/qwindows.dll" "$DIST/platforms/"
cp "$QT_PLUGINS/tls/qopensslbackend.dll" "$DIST/tls/" 2> /dev/null || cp "$QT_PLUGINS"/tls/*openssl*.dll "$DIST/tls/"
cp "$QT_PLUGINS"/styles/*.dll "$DIST/styles/" 2> /dev/null || true
cp "$QT_PLUGINS/imageformats/qjpeg.dll" "$DIST/imageformats/" 2> /dev/null || true
# OpenSSL is loaded at run time by the tls plugin (not imported)
cp "$SYSROOT"/bin/libssl-*.dll "$SYSROOT"/bin/libcrypto-*.dll "$DIST/" 2> /dev/null || true
declare -A seen=()
queue=("$DIST/xdesk.exe" "$DIST"/*.dll "$DIST"/*/*.dll) # every plugin, whatever it imports
while [[ ${#queue[@]} -gt 0 ]]; do
    file="${queue[0]}"
    queue=("${queue[@]:1}")
    for dll in $("$OBJDUMP" -p "$file" | sed -n 's/^\s*DLL Name: //p'); do
        [[ -n "${seen[$dll]:-}" ]] && continue
        seen[$dll]=1
        if [[ -f "$SYSROOT/bin/$dll" ]]; then
            cp "$SYSROOT/bin/$dll" "$DIST/"
            queue+=("$DIST/$dll")
        fi
    done
done
# Licences of what is shipped: every package owning a shipped dll, its licence texts when the package has them
command -v rpm > /dev/null || die "rpm missing (licences of the shipped dlls)"
mkdir -p "$DIST/licenses"
declare -A packages=()
while IFS= read -r dll; do
    origin="$(find "$SYSROOT/bin" "$SYSROOT/lib/qt6/plugins" -name "$dll" -print -quit)"
    package="$(rpm -qf --qf '%{NAME}' "$origin")" || die "no package owns $dll: licence unknown"
    packages[$package]=1
done < <(find "$DIST" -name '*.dll' -printf '%f\n')
for package in "${!packages[@]}"; do
    rpm -q --qf '%{NAME} %{VERSION}: %{LICENSE} (%{URL})\n' "$package" >> "$DIST/licenses/THIRD_PARTY.txt"
    # A MinGW package without a licence file (openssl, zlib): the text of the native one is the same
    for owner in "$package" "${package#mingw64-}-libs" "${package#mingw64-}"; do
        texts="$(rpm -qL "$owner" 2> /dev/null)" && [[ -n "$texts" ]] && break
    done
    while IFS= read -r text; do
        [[ -f "$text" ]] && mkdir -p "$DIST/licenses/$package" && cp "$text" "$DIST/licenses/$package/"
    done <<< "$texts"
done
sort -o "$DIST/licenses/THIRD_PARTY.txt" "$DIST/licenses/THIRD_PARTY.txt"
cp "$ROOT/scripts/install.ps1" "$ROOT/LICENSE" "$DIST/"
printf '[Paths]\nPlugins = .\n' > "$DIST/qt.conf"

# No debug symbols in what is shipped
find "$DIST" \( -name "*.dll" -o -name "*.exe" \) -exec "$STRIP" --strip-unneeded {} +

(cd "$ROOT/dist" && rm -f "$ZIP" && zip -qr "$ZIP" xdesk-windows-x64)
echo "bundle_windows: $ZIP ($(du -h "$ZIP" | cut -f1))"

# Installer: the same files, LZMA solid
if [[ "$INSTALLER" -eq 1 ]]; then
    VERSION="$(sed -n 's/^project(${TARGET} VERSION \([0-9.]*\) .*/\1/p' "$ROOT/CMakeLists.txt")"
    [[ -n "$VERSION" ]] || die "version not found in CMakeLists.txt"
    # What the uninstaller removes: the files of the bundle, then their folders (deepest first, only when empty)
    FILES="$ROOT/dist/xdesk-windows-x64-uninstall.nsh"
    {
        find "$DIST" -type f -printf '%P\n' | sed 's/\$/$$/g; s|/|\\|g; s/.*/Delete "$INSTDIR\\&"/'
        find "$DIST" -mindepth 1 -depth -type d -printf '%P\n' | sed 's/\$/$$/g; s|/|\\|g; s/.*/RMDir "$INSTDIR\\&"/'
    } > "$FILES"
    # shellcheck disable=SC2086 # MAKENSIS may be a command with its arguments (a wrapper)
    $MAKENSIS -V2 -DVERSION="$VERSION" -DSOURCE="$DIST" -DFILES="$FILES" -DOUTFILE="$SETUP" "$ROOT/packaging/windows/xdesk.nsi"
    echo "bundle_windows: $SETUP ($(du -h "$SETUP" | cut -f1))"
fi
