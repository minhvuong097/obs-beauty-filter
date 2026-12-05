# libfacedetection (vendored)

Upstream: <https://github.com/ShiqiYu/libfacedetection>

- Commit: `acf7b254121927e7dced30e233a2e03119f28ea2` (2026-06-28)
- Files: `facedetectcnn.{cpp,h}`, `facedetectcnn-data.cpp`,
  `facedetectcnn-model.cpp`, `LICENSE`
- Changes: none to the sources. `facedetection_export.h` is a local stub for a
  static build; upstream generates the same empty macros with CMake.
- Licence: BSD-3-Clause, see `LICENSE`. The model weights are embedded in
  `facedetectcnn-data.cpp`, so there is no separate model file to ship.

The library is built as a static target (`beauty-facedetection`) with SIMD
selected per architecture in `CMakeLists.txt`. It is called only from
`src/face-detect.cpp`; the rest of the plugin stays C.

Do not reformat or patch these files. Re-import the upstream commit and update
this note when upgrading.
