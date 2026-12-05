# Face-detection spike benchmarks

Development-only tools for [docs/AI-FACE-SPIKE.md](../../docs/AI-FACE-SPIKE.md).
They are **not** built into the plugin, not shipped and not run by CI.

Two independent detectors are timed on the same still image:

| Binary | Detector | Dependency |
|---|---|---|
| `bench-fdt` | [libfacedetection](https://github.com/ShiqiYu/libfacedetection) (embedded weights) | none beyond C++ |
| `bench-yunet` | [YuNet](https://github.com/opencv/opencv_zoo/tree/main/models/face_detection_yunet) | OpenCV DNN |

Both print the average latency, FPS, face count, boxes and five landmarks.

## Linux / Alpine

```bash
# Alpine
apk add build-base cmake opencv-dev
# Debian/Ubuntu
# apt install build-essential cmake libopencv-dev

# Image, target width and iterations are optional.
sh tools/face-spike/run-linux.sh assets/demo/source-photo.jpg 256 30
```

The script downloads libfacedetection at the pinned commit and YuNet, verifies
both SHA-256 values, builds for the local architecture (NEON on arm64, AVX2 on
x86_64) and runs both benchmarks.

## Windows / macOS

The same sources build with any C++11 compiler. Download the pinned
libfacedetection commit and the YuNet model manually, build the static library
with CMake, then compile:

```bash
g++ -O2 -fopenmp -Ilibfacedetection/src -Ilibfacedetection/build \
    bench-fdt.cpp libfacedetection/build/libfacedetection.a \
    $(pkg-config --cflags --libs opencv4) -o bench-fdt

g++ -O2 bench-yunet.cpp $(pkg-config --cflags --libs opencv4) -o bench-yunet
```

On macOS install OpenCV with `brew install opencv` and use
`$(pkg-config --cflags --libs opencv4)`; on Windows use the OpenCV CMake
package or vcpkg. libfacedetection needs `-fopenmp` (or `/openmp` on MSVC) and
the matching SIMD define (`_ENABLE_AVX2` or `_ENABLE_NEON`).

## Pinned inputs

| Input | Version / SHA-256 |
|---|---|
| libfacedetection | commit `acf7b254121927e7dced30e233a2e03119f28ea2`, tarball `40c3a642922a8d0220a68527772e3346fddcd3c5fa03b8a4613db93a4e22e9bf` |
| `yunet.onnx` | `8f2383e4dd3cfbb4553ea8718107fc0423210dc964f9f4280604804ed2552fa4` |

YuNet's model is MIT-licensed; libfacedetection is BSD-3-Clause. The plugin is
GPL-2.0-or-later, so both are compatible. Face Assist uses libfacedetection, and
its BSD notice ships in `src/third_party/libfacedetection/LICENSE`.

## Reading the output

```
image=256x170 iterations=30 avg_ms=25.25 fps=39.6 faces=1
face 0: score=88 box=(118,29 52x65) landmarks=(140,56)(161,54)(158,68)(146,80)(164,78)
```

`score` for libfacedetection is 0–100; YuNet reports 0–1. The spike uses a
threshold of 60 (libfacedetection) to drop the low-score false positives seen on
the two-face demo image. Landmarks are ordered right eye, left eye, nose tip,
right mouth corner, left mouth corner — the same order in both programs.
