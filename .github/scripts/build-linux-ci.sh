#!/bin/sh
set -eu

apk add --no-cache \
  build-base \
  clang \
  clang-extra-tools \
  cmake \
  compiler-rt \
  mesa-dri-gallium \
  obs-studio \
  obs-studio-dev \
  pkgconf \
  xvfb \
  xvfb-run

# Alpine's GCC does not ship libasan/libubsan, so the sanitizer build uses
# Clang plus compiler-rt.  The release build stays on GCC.

rm -rf build build-sanitize package

# Formatting is checked before compiling so a style failure is reported
# immediately instead of after several minutes of OBS-dependent work.
clang-format --dry-run --Werror src/*.c src/*.cpp src/*.h tests/*.c tests/*.cpp \
  tests/fuzz/*.c

cmake -S . -B build \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DBEAUTY_BUILD_TESTS=ON \
  -DBEAUTY_WERROR=ON \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON

cmake --build build -j"$(nproc)"

# Static analysis on the production sources.  The .clang-tidy file enables the
# bugprone/cert/clang-analyzer/performance groups and promotes them to errors.
clang-tidy -p build src/*.c src/*.cpp

./build/beauty-face-region-test
./build/beauty-preset-test
./build/beauty-diagnostics-test
./build/beauty-face-detect-test
xvfb-run -a ./build/beauty-load-test \
  ./build/obs-beauty-filter.so \
  ./build/rundir/share/obs/obs-plugins/obs-beauty-filter \
  /usr/lib/obs-plugins/image-source.so \
  /usr/share/obs/obs-plugins/image-source
BEAUTY_MATRIX_GOLDEN=tests/golden/render-matrix.txt \
xvfb-run -a ./build/beauty-render-matrix-test \
  ./build/obs-beauty-filter.so \
  ./build/rundir/share/obs/obs-plugins/obs-beauty-filter

# Memory/UB check.  Leak detection is disabled because libobs and Mesa keep
# process-lifetime allocations that are not owned by this plugin.  The
# sanitizer build is separate so the packaged binary stays optimised.
CC=clang CXX=clang++ cmake -S . -B build-sanitize \
  -DCMAKE_BUILD_TYPE=Debug \
  -DBEAUTY_BUILD_TESTS=ON \
  -DBEAUTY_SANITIZE=address,undefined
cmake --build build-sanitize -j"$(nproc)"

ASAN_OPTIONS=detect_leaks=0:abort_on_error=1 \
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
./build-sanitize/beauty-face-region-test
ASAN_OPTIONS=detect_leaks=0:abort_on_error=1 \
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
./build-sanitize/beauty-preset-test
ASAN_OPTIONS=detect_leaks=0:abort_on_error=1 \
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
./build-sanitize/beauty-diagnostics-test
# Exercise the face-assist workers and the submit() exception path under
# ASan/UBSan.  This test needs no libobs, so it runs before the X server.
ASAN_OPTIONS=detect_leaks=0:abort_on_error=1 \
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
./build-sanitize/beauty-face-detect-test
ASAN_OPTIONS=detect_leaks=0:abort_on_error=1 \
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
xvfb-run -a ./build-sanitize/beauty-load-test \
  ./build-sanitize/obs-beauty-filter.so \
  ./build-sanitize/rundir/share/obs/obs-plugins/obs-beauty-filter \
  /usr/lib/obs-plugins/image-source.so \
  /usr/share/obs/obs-plugins/image-source
ASAN_OPTIONS=detect_leaks=0:abort_on_error=1 \
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
BEAUTY_MATRIX_GOLDEN=tests/golden/render-matrix.txt \
xvfb-run -a ./build-sanitize/beauty-render-matrix-test \
  ./build-sanitize/obs-beauty-filter.so \
  ./build-sanitize/rundir/share/obs/obs-plugins/obs-beauty-filter

# Coverage-guided fuzzing of the preset-name parser.  A fixed iteration count
# keeps the job deterministic and bounded while still exercising new inputs.
CC=clang CXX=clang++ cmake -S . -B build-fuzz \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DBEAUTY_BUILD_FUZZERS=ON
cmake --build build-fuzz -j"$(nproc)"
# libobs and the dynamic loader keep process-lifetime allocations that are not
# owned by the harness, so leak detection is disabled just like the load test.
ASAN_OPTIONS=detect_leaks=0:abort_on_error=1 \
  ./build-fuzz/beauty-preset-name-fuzz -runs=200000 -max_len=256 -timeout=10

# Face-assist workers under ThreadSanitizer.  The script skips itself, with a
# message, when the toolchain has no usable TSan runtime (for example musl).
CXX=clang++ sh tests/face-detect-tsan.sh

cmake --install build --prefix package
cp THIRD-PARTY-NOTICES.md package/
tar -C package -czf obs-beauty-filter-linux-x86_64.tar.gz .
