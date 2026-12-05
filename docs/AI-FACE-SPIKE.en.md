# Spike: local AI face detection

**[Tiếng Việt](AI-FACE-SPIKE.md) | English**

> **Status:** investigation. Option **A (libfacedetection)** has been shipped
> since **1.14.0** as the optional **Face Assist**; see
> [FACE-ASSIST.en.md](FACE-ASSIST.en.md). This document keeps the original
> measurements and comparison as the design rationale; it does not change the
> plugin's default behaviour.
>
> Measured on 2026-12-04. The benchmark sources and reproduction steps live in
> [`tools/face-spike/`](../tools/face-spike/README.md).

## 1. The problem

Every limitation in the [README](../README.en.md#known-limitations) comes from
one place: the face box is estimated from the **largest skin component**, with
no landmarks. As a result the face box, eye zones, teeth zone and under-eye
zones are ellipses derived from box fractions. That is fast and model-free, but
it fails when:

- the background, wood, a wall or clothing matches the skin colour;
- the face is partly occluded, wearing a hat or glasses, tilted or turned away;
- several people are in frame;
- the skin is dark or strong lighting shrinks the skin mask.

This spike evaluates adding a small face detector that runs **fully locally**
(no network, no telemetry) to obtain a steadier face box and 5 landmarks (two
eyes, nose, two mouth corners). That is the smallest change with a meaningful
gain that avoids rewriting the whole pipeline.

## 2. Three candidates

| | A. libfacedetection | B. YuNet + runtime | C. MediaPipe Face Landmarker |
|---|---|---|---|
| Output | box + 5 landmarks | box + 5 landmarks | 478 landmarks + iris + blendshapes |
| Model | embedded in source (435 KB) | ONNX 227 KB | `.task` 3.6 MB (4 models) |
| Runtime | none, plain C++ | ONNX Runtime/ncnn/OpenCV DNN | TFLite/MediaPipe Tasks |
| Licence | BSD-3-Clause | model MIT, runtime MIT/BSD/Apache | Apache-2.0 |
| Windows/Linux/macOS build | easy (CMake, add C++) | medium (pin runtime, model) | hard (cross-compile MediaPipe) |
| Measured here | yes | yes (through OpenCV DNN) | no (see 4.4) |

Key point: **A and B produce the same amount of information** (box + 5
landmarks). B only wins if a faster runtime is needed, and it still has no
eye/lip contour. C is the real quality jump, at the cost of a much larger
runtime and integration effort.

## 3. How it was measured

- Machine: Alpine Linux 3.21 VM, **aarch64**, 8 vCPU, no GPU. This is weaker
  than a typical desktop, so absolute numbers are a **conservative upper bound**
  for Windows/Linux x86; they are used to compare A and B relatively.
- Compiler: GCC 14.2 `-O3`, libfacedetection built with NEON; OpenCV 4.10 DNN
  for YuNet.
- Images: the three demo images in `assets/demo/` (1 face, 2 faces, 2 close-up
  faces), resized to 320/256/160 px width with `INTER_AREA` before timing, which
  is the size the plugin would use.
- Five warm-up runs plus 20–30 timed runs per configuration, averaged.
- libfacedetection was timed with **one thread**: more OpenMP threads were
  **slower** on small images (35 ms → 85 ms from 1 → 4 threads) because
  synchronisation costs more than the work. That is an integration lesson, not
  a measurement error.

## 4. Results

### 4.1 Speed (ms/frame, single thread)

| Width | libfacedetection | YuNet + OpenCV DNN |
|---|---:|---:|
| 320 px | 26–53 | 33–47 |
| 256 px | 18–36 | 25–28 |
| 160 px | 10 | 11–14 |

The range comes from a shared VM CPU; the trend is clear: the two are
equivalent, with libfacedetection slightly ahead on small images and no runtime
needed.

libfacedetection's official numbers on an Intel i7-7820X (AVX2, 1 thread) are
**13.1 ms** at 320×240 and **3.6 ms** at 160×120. On a real desktop, running
twice per second is almost free.

### 4.2 Quality on the sample images

The two independent detectors agree on boxes and landmarks **within 1–2 px** on
the same images, including the two-face and close-up cases:

| Image | libfacedetection | YuNet |
|---|---|---|
| `source-photo.jpg` | 1 face, score 92 | 1 face, score 0.92 |
| `before-after.jpg` | 2 real faces (84, 84) + 1 false positive (22) | 2 faces (0.85, 0.84) |
| `skin-detail.png` | 2 faces (90, 90) | 2 faces (0.91, 0.90) |

libfacedetection's false positives score very low (22–40) and are removed by a
**score ≥ 60** threshold. No real face was missed in the five faces of the
sample set.

Published WIDER Face accuracy is also comparable:

| Model | Easy AP | Medium AP | Hard AP |
|---|---:|---:|---:|
| libfacedetection | 0.887 | 0.871 | 0.768 |
| YuNet | 0.884 | 0.866 | 0.750 |

The sample set has only five faces, so it **cannot replace** WIDER; it is a
"runs correctly and agrees" check, not an accuracy benchmark.

### 4.3 Size and dependencies

| | A. libfacedetection | B. YuNet + ncnn | C. MediaPipe |
|---|---|---|---|
| Added to package | ~300 KB (static lib) | ~227 KB model + 1–2 MB runtime | ~3.6 MB model + several MB runtime |
| Separate model file | no | yes | yes |
| C++ library | yes (libstdc++/libc++) | yes | yes |
| Current build (C) | add C++ to CMake | add C++ + runtime | add C++ + MediaPipe |

### 4.4 Why MediaPipe was not measured here

The measurement machine is Alpine/musl aarch64; `mediapipe` and `onnxruntime`
have no wheels for that platform. Forcing it would mean building
TFLite/MediaPipe from source, which is slow and does not reflect the real
Windows/macOS build path. C is therefore assessed from official documentation
and actual model sizes, **without** locally measured FPS. If C is chosen, a
separate spike on Windows + macOS is mandatory.

## 5. Integrating A into the plugin

### 5.1 Proposed flow

```
source texture
   └─(1) downscale to 256 px, copy to a stagesurface     [GPU, every ~30 frames]
          └─(2) async map, copy RGBA → BGR               [CPU, ~0.2 ms]
                 └─(3) worker thread: facedetect_cnn     [CPU, 3–13 ms desktop]
                        └─(4) box + 5 landmarks, score threshold ≥ 60
                               └─(5) smooth 0.35 + hold 5 updates
                                      └─(6) face/eye/mouth uniforms
```

- **Never run on the render thread.** A dedicated worker with double buffering;
  the render thread only reads the latest result. If the worker is late, reuse
  the previous result (the existing `FACE_HOLD_UPDATES` mechanism).
- **A 0.5 s period** is enough for a person sitting in a livestream; per-frame
  detection is unnecessary.
- **Fallback:** no face, low score or detector failure → use the existing skin
  heuristic. The filter must never lose the face box completely.
- **Face selection:** prefer score × area, then proximity to the centre; keep
  tracking the current face while it stays in frame to avoid jumping between
  two people.
- **New landmarks:** left/right eye centre, mouth centre, mouth half-width.
  Use them to place the under-eye and teeth zones instead of fixed box
  fractions. The shader needs only a few new uniforms and one branch.
- **Rotation:** five landmarks are enough to estimate head roll; rotating the
  ellipses can be a later phase and should stay out of this spike.

### 5.2 Package / build changes

- Add `src/third_party/libfacedetection/` (keep the BSD-3 LICENSE) and a small
  C wrapper. The plugin is C today; CMake must enable C++11 for that directory.
- Linux: link `libstdc++`/`libgcc` statically so the tarball still runs on other
  distributions.
- Windows: MSVC runtime matching OBS; macOS: system libc++.
- No separate model file, no network access, no telemetry.

### 5.3 Configuration and UX

- Add a **Face Assist (offline)** toggle under Face-aware, default **off**, so
  saved scenes keep their output and the golden test stays stable.
- Tooltip states clearly: runs on the local CPU, ~1–2% CPU, sends nothing.
- Diagnostics shows the face-box source: `Face: AI (0.92)` or
  `Face: heuristic`.
- When off, the pipeline is byte-for-byte the current one.

### 5.4 Required tests

1. Raw 256×171 fixture (one face) → box/landmarks within ±3 px.
2. Image with no face → no box, fallback to the heuristic.
3. Low score/false positive → rejected.
4. Assist off → golden matrix unchanged byte-for-byte.
5. Assist on → eye/mouth uniforms non-zero and inside the face box.
6. Create/destroy 100 times → no leaked thread, no hang on OBS shutdown.
7. Run the worker under ASan/UBSan and TSan.

## 6. Cost and risk

| Item | A (libfacedetection) | C (MediaPipe) |
|---|---|---|
| Integration effort | 1–2 days | 1–2 weeks |
| Package size increase | ~0.3 MB | 5–10 MB |
| Cross-platform build risk | low | high |
| Face-box quality | good | very good |
| Eye/mouth/teeth contour | no | yes |
| Blendshapes (blink, jaw open) | no | yes |
| Product claim change | yes (no longer "no AI model") | yes |
| Performance risk | low (twice per second) | medium–high |

Shared risks:

- **The "GPU-only / no AI" claim must change.** Proposed wording: "Image
  processing is GPU-only; the optional face assist runs on the local CPU, with
  no network." If the old claim must stay absolute, do not integrate.
- **CNN output differs across SIMD** (NEON/AVX2) by 1–2 px; tests must use a
  tolerance, not exact pixels.
- **Weak CPUs** (old laptops) may see a 5–15 ms spike every 0.5 s; a worker
  thread and an adaptive period handle it, but it must be measured on real
  hardware.
- **Thread teardown** in OBS can hang if not joined correctly; test repeated
  create/destroy.

## 7. Conclusion

- **B (YuNet + runtime) is not worth it:** it yields the same box + 5 landmarks
  as A while adding a separate model and runtime. It only wins if a different
  model must be swapped in later without changing the wrapper.
- **A is the cheapest "pro" step:** it greatly reduces face-box/eye/mouth
  errors, adds ~300 KB, needs no runtime or network, and keeps three-platform
  builds simple. It does **not** remove every limitation: no eyelid/teeth
  contour and no skin segmentation.
- **C is the closest to "no limits":** 478 landmarks + blendshapes give accurate
  eye/mouth zones, at the cost of a much larger package and cross-compile risk.
  Only do it if absolute quality matters more than simplicity.

**Recommendation:** ship **A** in the next version (1.14.0) as an optional
"Face Assist", default off; keep C on the 2.x roadmap if users really need
contours. Do not do B.

## 8. Decision

Option **2 (do A)** was chosen: Face Assist shipped in **1.14.0**, off by
default, with tests and documentation. The alternatives are kept for reference:

1. **Keep** the "no AI model" claim → do not integrate, close the spike.
2. **Do A** → implement Face Assist as in section 5.
3. **Do C** → run a separate Windows/macOS spike first; longer schedule.

This document only records the survey and the design rationale; it creates no
tag or release.

## 9. Reproduce

```bash
# Linux/Alpine: install OpenCV dev + toolchain
apk add build-base cmake opencv-dev

# Download the pinned version, verify SHA-256, build and measure
sh tools/face-spike/run-linux.sh assets/demo/source-photo.jpg 256

# Or build both benchmarks manually
g++ -O2 -fopenmp -D_ENABLE_NEON -Ilibfacedetection/src -Ilibfacedetection/build \
    tools/face-spike/bench-fdt.cpp libfacedetection/build/libfacedetection.a \
    $(pkg-config --cflags --libs opencv4) -o bench-fdt
g++ -O2 tools/face-spike/bench-yunet.cpp \
    $(pkg-config --cflags --libs opencv4) -o bench-yunet
```

SHA-256 of the files used by the spike:

| File | SHA-256 |
|---|---|
| `yunet.onnx` (2023mar) | `8f2383e4dd3cfbb4553ea8718107fc0423210dc964f9f4280604804ed2552fa4` |
| `face_landmarker.task` | `64184e229b263107bc2b804c6625db1341ff2bb731874b0bcc2fe6544e0bc9ff` |
| `blaze_face_short_range.tflite` | `b4578f35940bf5a1a655214a1cce5cab13eba73c1297cd78e1a04c2380b0152f` |
| libfacedetection `master` @ `acf7b2541219` | downloaded from GitHub, see the script |
