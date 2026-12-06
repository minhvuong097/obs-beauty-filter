#!/usr/bin/env bash
# Compile and test the plugin against an OBS SDK built from source on macOS.
#
# There is no official standalone macOS SDK tarball: libobs is shipped inside
# OBS.app without public headers.  Building libobs from the matching OBS source
# tag with the prebuilt obs-deps is the same approach OBS' own plugin template
# uses, and it keeps the job free of paid runners or signing certificates.
set -euo pipefail

OBS_VERSION="33.0.3"
DEPS_VERSION="2026-10-23"
DEPS_SHA256="6ded92c5d97f1d1b5effa07be13cc9f539826aa9c65013a15872328e39acffbf"
OBS_ARCH="arm64"
OBS_DEPLOYMENT_TARGET="13.0"

ROOT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
CI_DIR="$ROOT_DIR/.ci"
DEPS_DIR="$CI_DIR/macos-deps"
DEPS_ARCHIVE="$CI_DIR/macos-deps-universal.tar.xz"
OBS_SRC_DIR="$CI_DIR/obs-studio-$OBS_VERSION"
OBS_ARCHIVE="$CI_DIR/obs-studio-$OBS_VERSION.tar.gz"
OBS_BUILD_DIR="$CI_DIR/obs-build"
OBS_SDK_DIR="$CI_DIR/obs-sdk"
BUILD_DIR="$ROOT_DIR/build-macos"
PACKAGE_DIR="$ROOT_DIR/package-macos"

mkdir -p "$CI_DIR"

download() {
    url="$1"
    output="$2"
    if [ -f "$output" ]; then
        return
    fi

    echo "Downloading $url"
    curl -fsSL --retry 3 --retry-delay 2 -o "$output.part" "$url"
    mv "$output.part" "$output"
}

sdk_config() {
    for candidate in \
        "$OBS_SDK_DIR/Frameworks/libobs.framework/Resources/cmake/libobsConfig.cmake" \
        "$OBS_SDK_DIR/cmake/libobsConfig.cmake" \
        "$OBS_SDK_DIR/lib/cmake/libobs/libobsConfig.cmake"; do
        if [ -f "$candidate" ]; then
            printf '%s\n' "$candidate"
            return 0
        fi
    done
    return 1
}

download \
    "https://github.com/obsproject/obs-deps/releases/download/$DEPS_VERSION/macos-deps-$DEPS_VERSION-universal.tar.xz" \
    "$DEPS_ARCHIVE"

actual_hash="$(shasum -a 256 "$DEPS_ARCHIVE" | awk '{ print $1 }')"
if [ "$actual_hash" != "$DEPS_SHA256" ]; then
    echo "OBS dependencies checksum mismatch: $actual_hash" >&2
    exit 1
fi

if [ ! -d "$DEPS_DIR/include" ]; then
    mkdir -p "$DEPS_DIR"
    tar -xJf "$DEPS_ARCHIVE" -C "$DEPS_DIR"
fi

if [ ! -f "$OBS_SRC_DIR/CMakeLists.txt" ]; then
    download \
        "https://github.com/obsproject/obs-studio/archive/refs/tags/$OBS_VERSION.tar.gz" \
        "$OBS_ARCHIVE"
    tar -xzf "$OBS_ARCHIVE" -C "$CI_DIR"
fi

if ! sdk_config >/dev/null; then
    rm -rf "$OBS_BUILD_DIR" "$OBS_SDK_DIR"

    cmake -S "$OBS_SRC_DIR" -B "$OBS_BUILD_DIR" -G Xcode \
        "-DCMAKE_PREFIX_PATH=$DEPS_DIR" \
        "-DCMAKE_OSX_ARCHITECTURES=$OBS_ARCH" \
        "-DCMAKE_OSX_DEPLOYMENT_TARGET=$OBS_DEPLOYMENT_TARGET" \
        -DOBS_CMAKE_VERSION=3.0.0 \
        "-DOBS_VERSION_OVERRIDE=$OBS_VERSION" \
        -DENABLE_PLUGINS=OFF \
        -DENABLE_FRONTEND=OFF \
        -DENABLE_SCRIPTING=OFF \
        -DENABLE_CORE_MODULES=OFF

    # libobs is what the plugin links against.  obs-frontend-api is not used
    # by this plugin, but OBS' Development install component references it, so
    # it must exist before `cmake --install` can produce libobsConfig.cmake.
    cmake --build "$OBS_BUILD_DIR" --config RelWithDebInfo \
        --target libobs obs-frontend-api --parallel "$(sysctl -n hw.ncpu)"

    # Installing the Development component produces the same SDK tree that
    # find_package(libobs) consumes on Linux and Windows.
    cmake --install "$OBS_BUILD_DIR" --config RelWithDebInfo \
        --component Development --prefix "$OBS_SDK_DIR"
fi

LIBOBS_CONFIG="$(sdk_config)" || {
    echo "libobsConfig.cmake was not installed into $OBS_SDK_DIR" >&2
    exit 1
}
LIBOBS_DIR="$(dirname "$LIBOBS_CONFIG")"

rm -rf "$BUILD_DIR" "$PACKAGE_DIR"

cmake -S "$ROOT_DIR" -B "$BUILD_DIR" \
    "-DCMAKE_PREFIX_PATH=$DEPS_DIR;$OBS_SDK_DIR" \
    "-Dlibobs_DIR=$LIBOBS_DIR" \
    "-DCMAKE_OSX_ARCHITECTURES=$OBS_ARCH" \
    "-DCMAKE_OSX_DEPLOYMENT_TARGET=$OBS_DEPLOYMENT_TARGET" \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DBEAUTY_BUILD_TESTS=ON \
    -DBEAUTY_WERROR=ON

cmake --build "$BUILD_DIR" --parallel "$(sysctl -n hw.ncpu)"

# The render/load tests need a graphics module and capture sources that are not
# part of this SDK build, so only the dependency-free test binaries run here.
# Windows and Linux already exercise the D3D11/OpenGL render paths.
#
# libobs.framework links its ffmpeg dependencies through @rpath, and the SDK
# install does not copy those dylibs next to the framework.  Point dyld at the
# obs-deps lib directory for the test process.
export DYLD_FALLBACK_LIBRARY_PATH="$DEPS_DIR/lib${DYLD_FALLBACK_LIBRARY_PATH:+:$DYLD_FALLBACK_LIBRARY_PATH}"
"$BUILD_DIR/beauty-face-region-test"
"$BUILD_DIR/beauty-preset-test"
"$BUILD_DIR/beauty-diagnostics-test"
"$BUILD_DIR/beauty-face-detect-test"

cmake --install "$BUILD_DIR" --prefix "$PACKAGE_DIR"

PLUGIN_FILE="$PACKAGE_DIR/obs-plugins/obs-beauty-filter.so"
PLUGIN_DATA="$PACKAGE_DIR/data/obs-plugins/obs-beauty-filter"
if [ ! -f "$PLUGIN_FILE" ]; then
    echo "Installed plugin not found at $PLUGIN_FILE" >&2
    exit 1
fi
if [ ! -d "$PLUGIN_DATA" ]; then
    echo "Installed plugin data not found at $PLUGIN_DATA" >&2
    exit 1
fi

VERSION="$(sed -n 's/^set(BEAUTY_FILTER_VERSION "\(.*\)")$/\1/p' "$ROOT_DIR/CMakeLists.txt")"
if [ -z "$VERSION" ]; then
    echo "Could not read BEAUTY_FILTER_VERSION from CMakeLists.txt" >&2
    exit 1
fi

# OBS 33 on macOS loads third-party plugins from
#   ~/Library/Application Support/obs-studio/plugins/<name>.plugin/
# with the binary in Contents/MacOS and every data file in
# Contents/Resources.  Assemble that bundle so the ZIP works when extracted
# straight into the user plugin directory.
BUNDLE="$PACKAGE_DIR/obs-beauty-filter.plugin"
BUNDLE_BIN="$BUNDLE/Contents/MacOS/obs-beauty-filter"
rm -rf "$BUNDLE"
mkdir -p "$BUNDLE/Contents/MacOS" "$BUNDLE/Contents/Resources"
cp "$PLUGIN_FILE" "$BUNDLE_BIN"
cp -R "$PLUGIN_DATA/." "$BUNDLE/Contents/Resources/"
cp "$ROOT_DIR/THIRD-PARTY-NOTICES.md" "$BUNDLE/Contents/Resources/THIRD-PARTY-NOTICES.md"

cat > "$BUNDLE/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleDevelopmentRegion</key>
    <string>en</string>
    <key>CFBundleExecutable</key>
    <string>obs-beauty-filter</string>
    <key>CFBundleIdentifier</key>
    <string>io.github.minhvuong097.obs-beauty-filter</string>
    <key>CFBundleInfoDictionaryVersion</key>
    <string>6.0</string>
    <key>CFBundleName</key>
    <string>OBS Beauty Filter</string>
    <key>CFBundlePackageType</key>
    <string>BNDL</string>
    <key>CFBundleShortVersionString</key>
    <string>$VERSION</string>
    <key>CFBundleVersion</key>
    <string>$VERSION</string>
    <key>LSMinimumSystemVersion</key>
    <string>$OBS_DEPLOYMENT_TARGET</string>
</dict>
</plist>
PLIST

# The SDK build can record an absolute libobs path.  OBS.app ships
# libobs.framework in Contents/Frameworks, so normalise the dependency to the
# framework name and make the plugin independent of the CI workspace.
codesign --remove-signature "$BUNDLE_BIN" 2>/dev/null || true
LIBOBS_DEP="$(otool -L "$BUNDLE_BIN" | awk '/libobs\.framework/ { print $1; exit }')"
if [ -n "$LIBOBS_DEP" ] && [ "$LIBOBS_DEP" != "@rpath/libobs.framework/Versions/A/libobs" ]; then
    install_name_tool -change "$LIBOBS_DEP" \
        "@rpath/libobs.framework/Versions/A/libobs" "$BUNDLE_BIN"
fi
if ! otool -l "$BUNDLE_BIN" | grep -Fq "@executable_path/../Frameworks"; then
    install_name_tool -add_rpath "@executable_path/../Frameworks" "$BUNDLE_BIN"
fi

# A binary that still points into the runner workspace would work here and
# nowhere else, so treat it as a packaging failure instead of shipping it.
# Skip the first line: otool -L prints the binary's own path as a header, which
# is naturally under the workspace and is not a dependency.
if otool -L "$BUNDLE_BIN" | tail -n +2 | grep -Fq "$ROOT_DIR"; then
    echo "Plugin still references the CI workspace:" >&2
    otool -L "$BUNDLE_BIN" >&2
    exit 1
fi

# Ad-hoc signing is free and required on Apple Silicon after install_name_tool
# invalidates the linker's signature.  It is not notarization.
codesign --force --sign - --timestamp=none "$BUNDLE_BIN"
codesign --verify --verbose=2 "$BUNDLE_BIN"
otool -L "$BUNDLE_BIN"

ZIP="$ROOT_DIR/obs-beauty-filter-$VERSION-macos-arm64.zip"
rm -f "$ZIP"
ditto -c -k --sequesterRsrc --keepParent "$BUNDLE" "$ZIP"
shasum -a 256 "$ZIP"

file "$BUNDLE_BIN"
test -d "$BUNDLE/Contents/Resources/locale"
echo "macOS build, tests and unsigned arm64 bundle passed."
