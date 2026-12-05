# Face Assist: offline face detection

**[Tiếng Việt](FACE-ASSIST.md) | English**

> **Status:** available in the plugin since **1.14.0**, **off by default**. It is
> an optional feature: it does not replace the GPU pipeline and never sends data
> off the machine.

## 1. What Face Assist does

Face Assist runs a small face-detection model locally to obtain:

- the face box;
- the centre of both eyes;
- the mouth centre and width.

When **Face-aware zones** is on, these replace the ellipse positions estimated
from the face box alone. Eye, mouth and under-eye zones then follow the person
more closely, especially when the face is off-centre or slightly turned.

With Face Assist off, the plugin keeps the previous behaviour: the face box is
estimated from the skin mask. If the detector finds no face for a few frames, it
also falls back to that path instead of disabling the effect.

## 2. How to enable it

1. Open the **Beauty Filter** properties.
2. In **Face & eyes**, keep **Face-aware zones** on.
3. Turn on **Offline face assist**.
4. Turn on **Show face zones** to check the box, eyes and mouth.

Face Assist is inactive while **Manual face box** is on, because the manual box
always wins.

## 3. Offline and privacy

- The model and its weights are **embedded in the library**. There is no file
  download, no network connection and no telemetry.
- Frames are read back from the GPU at a small size (at most **320 px on the long
  edge**), converted to BGR in memory and queued for a dedicated worker thread.
- No frame, landmark or image log is written to disk. The diagnostics report
  still contains only versions, GPU, video mode and log folder.
- The result buffer lives in OBS process memory and is freed when the filter is
  removed.

## 4. Cost and performance

| Item | Value |
|---|---|
| Extra static library in the package | about **300 KB** (weights embedded) |
| External runtime | **none** |
| Licence | BSD-3-Clause (see `src/third_party/libfacedetection/LICENSE`) |
| Rate | about **twice per second**, never blocking render |
| Measured on an Alpine aarch64 VM, 1 thread | 26–53 ms at 320 px; ~10 ms at 160 px |
| Published desktop x86 AVX2 figures | 3.6–13 ms |

SIMD is selected per architecture at build time:

- ARM64/aarch64: NEON;
- x86/x86_64: AVX2, with a **runtime CPU check**. An older CPU without AVX2
  falls back to the heuristic instead of crashing.

Inference runs on its own worker thread. The render thread only copies a small
frame and reads the latest result; if inference is still busy, that frame is
simply skipped.

## 5. Limitations

- It tracks **one face at a time**: the one with the highest confidence score.
  With several people in frame, only one is tracked; the other faces are not
  processed individually.
- The output is **5 landmarks** (two eyes, nose, two mouth corners). There is no
  eyelid contour, lip contour or head pose. Eye and mouth zones remain ellipses,
  but with a better centre and scale.
- The skin mask is still colour-based. The face prior reduces skin-coloured
  background false positives but does not remove them entirely.
- Very small faces, heavily occluded faces or faces turned away may not pass the
  confidence threshold. The plugin then uses the heuristic again; **Manual face
  box** remains the most reliable fallback.

## 6. Why "GPU-only" still holds

The beauty pipeline (smoothing, complexion, teeth/eye, HDR, split view) still
runs entirely on the GPU. Face Assist is an **optional CPU pre-pass**, off by
default, which only reads a small image and does not take part in per-pixel
colouring. The plugin does not use an AI model to render and needs no external
AI runtime.

## 7. Reproducing the measurement

The numbers and benchmark code live in
[`tools/face-spike/`](../tools/face-spike/README.md); the full report is in
[AI-FACE-SPIKE.en.md](AI-FACE-SPIKE.en.md). That document remains a survey;
Face Assist is the implementation of its option A.
