#!/bin/bash
# Build, install and package ZeroLatencyLimiter (VST3 + AU).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="$PROJECT_DIR/build-cmake"
VERSION="1.0.0"
# Minimum macOS. 10.15 (Intel) needs an SDK that still supports it: Xcode 27's
# own SDK only accepts 12.0+, so we use the SDK shipped with the Command Line
# Tools. arm64 is clamped to 11.0 by the toolchain automatically.

# VST3 SDK source path (Steinberg VST3 SDK).
VST3_SDK="${VST3_SDK:-${VST3SDK_ROOT:-${PROJECT_DIR}/../vst3sdk}}"
MIN_MACOS="${MIN_MACOS:-10.15}"
SDK_PATH="${SDK_PATH:-/Library/Developer/CommandLineTools/SDKs/MacOSX26.5.sdk}"

CMAKE_ARGS=(-DCMAKE_BUILD_TYPE=Release
            -DVST3SDK_ROOT="${VST3_SDK}"
            -DZLIM_MIN_MACOS="$MIN_MACOS"
            -DSMTG_ENABLE_AUV2_BUILDS=ON)
if [ "$MIN_MACOS" != "12.0" ]; then
    if [ ! -d "$SDK_PATH" ]; then
        echo "error: SDK not found: $SDK_PATH" >&2
        exit 1
    fi
    export SDKROOT="$SDK_PATH"
    CMAKE_ARGS+=(-DCMAKE_OSX_SYSROOT="$SDK_PATH")
else
    unset SDKROOT
fi
DIST_DIR="$SCRIPT_DIR/dist"
STAGE_DIR="$SCRIPT_DIR/stage"
PKG_ROOT="$SCRIPT_DIR/pkg-root"
VST3_BUILD="$BUILD_DIR/VST3/ZeroLatencyLimiter.vst3"
AU_BUILD="$BUILD_DIR/VST3/ZeroLatencyLimiter.component"

VST3_DEST="$HOME/Library/Audio/Plug-Ins/VST3"
AU_DEST="$HOME/Library/Audio/Plug-Ins/Components"

echo "=== 1/5  Configure & build (Release, x86_64 + arm64, min macOS $MIN_MACOS) ==="
cmake -B "$BUILD_DIR" -G "Unix Makefiles" \
    "${CMAKE_ARGS[@]}" \
    "$PROJECT_DIR"
cmake --build "$BUILD_DIR" --target ZeroLatencyLimiter ZeroLatencyLimiter_AU \
    -j "$(sysctl -n hw.ncpu)"

echo "=== 2/5  Stage bundles ==="
rm -rf "$STAGE_DIR" "$PKG_ROOT"
mkdir -p "$STAGE_DIR/VST3" "$STAGE_DIR/Components"

# CMake rewrites the bundle Info.plist whenever it regenerates build files,
# so the identity fields are (re)applied here, right before signing.
python3 "$PROJECT_DIR/source/fix_vst3_plist.py" "$VST3_BUILD" "$MIN_MACOS"

ditto "$VST3_BUILD" "$STAGE_DIR/VST3/ZeroLatencyLimiter.vst3"
ditto "$AU_BUILD" "$STAGE_DIR/Components/ZeroLatencyLimiter.component"

# The dev build embeds a symlink to the build folder; a distributable AU must
# contain a real copy of the VST3.
rm -rf "$STAGE_DIR/Components/ZeroLatencyLimiter.component/Contents/Resources/plugin.vst3"
ditto "$VST3_BUILD" "$STAGE_DIR/Components/ZeroLatencyLimiter.component/Contents/Resources/plugin.vst3"

echo "=== 3/5  Sign ==="
codesign --force --deep --sign - "$STAGE_DIR/VST3/ZeroLatencyLimiter.vst3"
codesign --force --deep --sign - "$STAGE_DIR/Components/ZeroLatencyLimiter.component"

echo "=== 4/5  Install to ~/Library/Audio/Plug-Ins ==="
mkdir -p "$VST3_DEST" "$AU_DEST"
rm -rf "$VST3_DEST/ZeroLatencyLimiter.vst3" "$AU_DEST/ZeroLatencyLimiter.component"
ditto "$STAGE_DIR/VST3/ZeroLatencyLimiter.vst3" "$VST3_DEST/ZeroLatencyLimiter.vst3"
ditto "$STAGE_DIR/Components/ZeroLatencyLimiter.component" "$AU_DEST/ZeroLatencyLimiter.component"
xattr -cr "$VST3_DEST/ZeroLatencyLimiter.vst3" 2>/dev/null || true
xattr -cr "$AU_DEST/ZeroLatencyLimiter.component" 2>/dev/null || true

echo "=== 5/5  Build installer package and DMG ==="
mkdir -p "$PKG_ROOT/VST3" "$PKG_ROOT/Components" "$DIST_DIR" "$SCRIPT_DIR/dmg-stage"
ditto "$STAGE_DIR/VST3/ZeroLatencyLimiter.vst3" "$PKG_ROOT/VST3/ZeroLatencyLimiter.vst3"
ditto "$STAGE_DIR/Components/ZeroLatencyLimiter.component" "$PKG_ROOT/Components/ZeroLatencyLimiter.component"

pkgbuild \
    --root "$PKG_ROOT" \
    --identifier "com.cdxxxvi.zerolatencylimiter" \
    --version "$VERSION" \
    --install-location "/Library/Audio/Plug-Ins" \
    --scripts "$SCRIPT_DIR/scripts" \
    "$SCRIPT_DIR/ZeroLatencyLimiter-$VERSION.pkg"

rm -rf "$SCRIPT_DIR/dmg-stage/"*
ditto "$SCRIPT_DIR/ZeroLatencyLimiter-$VERSION.pkg" "$SCRIPT_DIR/dmg-stage/1. Install ZeroLatencyLimiter.pkg"
ditto "$SCRIPT_DIR/Fix Gatekeeper.command" "$SCRIPT_DIR/dmg-stage/2. Fix Gatekeeper (xattr).command"
chmod +x "$SCRIPT_DIR/dmg-stage/2. Fix Gatekeeper (xattr).command"
ditto "$SCRIPT_DIR/README.txt" "$SCRIPT_DIR/dmg-stage/README.txt"
"$SCRIPT_DIR/icon/apply-icon.sh" "$SCRIPT_DIR/dmg-stage/2. Fix Gatekeeper (xattr).command"
hdiutil create -volname "ZeroLatencyLimiter" \
    -srcfolder "$SCRIPT_DIR/dmg-stage" \
    -ov -format UDZO \
    "$DIST_DIR/ZeroLatencyLimiter-$VERSION.dmg"

echo
echo "=== Verification ==="
auval -v aufx zlim ZLIM 2>&1 | tail -3
echo
lipo -info "$VST3_DEST/ZeroLatencyLimiter.vst3/Contents/MacOS/ZeroLatencyLimiter"
lipo -info "$AU_DEST/ZeroLatencyLimiter.component/Contents/MacOS/ZeroLatencyLimiter"
echo
for arch in x86_64 arm64; do
    printf '  VST3 %-7s minos: ' "$arch"
    xcrun vtool -show-build -arch "$arch" \
        "$VST3_DEST/ZeroLatencyLimiter.vst3/Contents/MacOS/ZeroLatencyLimiter" |
        awk '/minos/{print $2}'
    printf '  AU   %-7s minos: ' "$arch"
    xcrun vtool -show-build -arch "$arch" \
        "$AU_DEST/ZeroLatencyLimiter.component/Contents/MacOS/ZeroLatencyLimiter" |
        awk '/minos/{print $2}'
done
echo
echo "VST3 bundle id:  $(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$VST3_DEST/ZeroLatencyLimiter.vst3/Contents/Info.plist")"
echo "VST3 LSMinimum:  $(/usr/libexec/PlistBuddy -c 'Print :LSMinimumSystemVersion' "$VST3_DEST/ZeroLatencyLimiter.vst3/Contents/Info.plist")"
echo "AU bundle id:    $(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$AU_DEST/ZeroLatencyLimiter.component/Contents/Info.plist")"
echo "AU embedded VST3: $(test -L "$AU_DEST/ZeroLatencyLimiter.component/Contents/Resources/plugin.vst3" && echo symlink || echo real-copy)"
echo
echo "VST3: $VST3_DEST/ZeroLatencyLimiter.vst3"
echo "AU:   $AU_DEST/ZeroLatencyLimiter.component"
echo "DMG:  $DIST_DIR/ZeroLatencyLimiter-$VERSION.dmg"
shasum -a 256 "$DIST_DIR/ZeroLatencyLimiter-$VERSION.dmg"
