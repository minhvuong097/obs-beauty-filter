# Changelog

All notable changes to this project are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/)
and this project adheres to [Semantic Versioning](https://semver.org/).

## [Unreleased]

### Changed

- The preset-file and preset-management callbacks moved to
  `src/beauty-properties-presets.c`; the property page is unchanged.

## [1.17.4] - 2026-12-11

### Changed

- The render passes moved to `src/beauty-render.c`; no behaviour or pixel
  change.

## [1.17.3] - 2026-12-10

### Changed

- `beauty_render` is split into per-pass helpers (capture, mask, readback,
  base, main, final); no behaviour or pixel change.

## [1.17.2] - 2026-12-08

### Fixed

- **GPU timing restarts when the configuration changes.** Changing any setting
  or the render size clears the history, and a sample that was in flight at
  that moment is discarded, so the average no longer mixes readings from the
  previous configuration. The tuning readout buffer can no longer truncate the
  GPU figures, and the timing comments now state the real sampling interval.

## [1.17.1] - 2026-12-08

### Changed

- **Face Assist's worker thread is created on first use** instead of when the
  filter is created, so filters with Face Assist off no longer hold an idle
  thread.

## [1.17.0] - 2026-12-08

### Added

- **Per-pass GPU timing breakdown.** The optional **Measure GPU time**
  diagnostic now times the mask, low-resolution base and final pass separately
  in addition to the total, and the tuning readout shows the breakdown. The
  queries stay deferred, so the render thread still never waits for the frame
  it just submitted.

## [1.16.0] - 2026-12-08

### Added

- **Optional GPU timing diagnostics.** **Measure GPU time** in the Diagnostics
  group times the beauty passes with a `gs_timer`/`gs_timer_range` pair that is
  read 30 rendered frames after it is submitted, so the render thread never
  waits on the frame it just queued. The average of the last 30 samples appears
  in the tuning stats and as a `gpu timing` line in the diagnostics report.
  The control is off by default, is not part of presets, and a backend without
  timer support logs once and keeps rendering.

### Security

- GitHub Actions are pinned to full commit SHAs with version comments, and CI
  fails if a workflow uses an unpinned action.

## [1.15.1] - 2026-12-07

### Fixed

- Custom presets now save and restore Vibrance, Tint and Contrast. Presets
  saved before 1.15.0 load with all three at 0 so they keep their original
  look; the built-in default values are not applied to them.

### Changed

- Existing filters saved before 1.15.0 pick up the new Color defaults
  (Vibrance 12, Contrast 6); set both to 0 for the previous look.

## [1.15.0] - 2026-12-07

### Added

- **Studio color controls.** A new **Color** group adds three global controls
  after the skin work: **Vibrance** lifts muted colours while backing off on
  already-rich areas and skin, **Tint** balances green against magenta without
  changing luma, and **Contrast** applies a gentle display-space S-curve.
  All three are HDR-safe and land before the teeth/eye cleanup so sclera and
  teeth stay neutral. Defaults are Vibrance `12`, Tint `0`, Contrast `6`.

### Changed

- The eight built-in presets now carry modest vibrance and contrast values
  (`8–22` and `4–14`) for a more vivid, professional starting look. Preset
  ids, count and the rest of the tuning are unchanged.
- Split `src/beauty-filter.c` into core, analysis and properties units; no
  behaviour change.

## [1.14.1] - 2026-12-06

### Fixed

- **Face Assist: data race between filter instances.** libfacedetection fills
  its process-wide filter tables on first use without a lock, and every filter
  instance owns its own worker thread, so two instances could initialise those
  tables at once. All inference now goes through one mutex that is never held
  together with the detector lock, so the render thread still never waits.
- **Face Assist: C++ exceptions can no longer escape.** A `std::bad_alloc` in
  the worker or in `beauty_face_detector_submit()` (called from C on the
  render thread) used to reach `std::terminate()` or cross the `extern "C"`
  boundary. The worker now reports "no face" and `submit()` drops the frame.

### Added

- **`beauty-face-detect-test`** runs four detectors concurrently without
  libobs. `tests/face-detect-tsan.sh` builds and runs it under ThreadSanitizer.
  Against the previous `face-detect.cpp` it reported the race at
  `param_initialized` in most runs.
- **Stronger CI coverage.** The worker test runs on Linux, Windows and macOS and
  under ASan/UBSan on Linux. A dedicated Ubuntu job runs the ThreadSanitizer
  script with `TSAN_REQUIRED=1`, so a missing TSan runtime fails the job
  instead of skipping it; the Alpine job still skips that script. The test now
  releases its start barrier when a detector cannot be created, reporting a
  failure instead of hanging.

## [1.14.0] - 2026-12-05

### Added

- **Face Assist (offline, optional).** A small libfacedetection model is now
  vendored as a static library (BSD-3-Clause) and runs on a worker thread at
  about 2 Hz on a copy of the frame capped at 320 px on the long edge. It
  returns the face box, both eye centres and the mouth, so the teeth, eye and
  under-eye zones follow the real landmarks instead of ellipses derived from
  the box. It is **off by default**, uses no network or telemetry, never blocks
  render, and falls back to the heuristic after 4 missed updates. SIMD is chosen
  per architecture (NEON on ARM64, AVX2 on x86 with a runtime CPU check).
  Documented in `docs/FACE-ASSIST.md` and its English twin.
- **Local AI face-detection spike.** `docs/AI-FACE-SPIKE.md` and its English
  twin compare libfacedetection, YuNet and MediaPipe Face Landmarker on licence,
  package size, latency and integration cost, with measured numbers from the
  demo images. `tools/face-spike/` contains the reproducible benchmarks. The
  measurements led to the Face Assist implementation above.
- **Locale lint in CI.** `check-locale.py` compares `en-US.ini` and
  `vi-VN.ini`: identical key sets, no duplicate or empty entries, and the same
  printf placeholder sequence. It also ensures every
  `obs_module_text("...")` and tooltip key referenced by the sources exists in
  both files, so a translation cannot drop or reorder format arguments.
- **Import-cap test.** `beauty-preset-test` now inspects a 257-entry file and
  checks that the dry-run reports 256 valid entries plus one invalid overflow.
- **Split-default test.** `beauty-load-test` asserts that a new filter still
  defaults to `left`, a `0.5` divider and split off.

### Changed

- **Face-aware zones use landmarks when Face Assist is locked**, including the
  under-eye and mouth ellipses. Without a lock the previous heuristic is used
  unchanged, and the manual box still wins over both.
- **Build:** the plugin now links a small C++ static library, so a standalone
  build needs a C++11 compiler in addition to the C compiler.
- **Release verification.** After publishing, the release job downloads every
  public asset again and runs `sha256sum -c SHA256SUMS.txt`, so a truncated or
  missing upload fails the workflow instead of shipping silently.
- **Test documentation.** The VI/EN testing guides describe the locale gate,
  the import-cap test, the split defaults and the post-publish verification.

### Notes

- The beauty pipeline remains GPU-only. Face Assist is an optional CPU
  pre-pass, off by default, which only reads a small image and does not take
  part in per-pixel rendering. No model is downloaded at runtime.

## [1.13.0] - 2026-12-03

### Added

- **Split-compare layout modes.** The split preview can now keep the original
  frame on the left, right, top or bottom of the divider through a new **Split
  layout** list. The shader receives `split_axis` and `split_flip` uniforms, so
  the divider works on both axes while anti-banding and previews still skip the
  untouched side. Existing scenes default to the original left/right behaviour.
- **Preset import preview.** A new **Check import file** button reads the
  selected JSON and reports valid entries, names that already exist and invalid
  entries without writing anything. The count reflects the **Replace all
  existing custom presets** choice, so a backup can be reviewed before it is
  restored.
- **Live tuning stats.** The **Diagnostics** group gains **Refresh tuning
  stats**, which shows skin coverage, face-tracking state, auto gain and frame
  luma measured from the latest mask analysis pass. The readout reuses the same
  tiny GPU readback as auto light balance, so no extra pass or network access is
  added.
- **Test coverage.** `beauty-load-test` now renders top and bottom split
  layouts, and `beauty-preset-test` checks the import preview counts and that
  inspecting a file leaves the store unchanged.

## [1.12.0] - 2026-12-02

### Added

- **Preset export and import.** The new **Preset files** group writes every
  custom preset to a standalone JSON document and merges one back on another
  machine. Import replaces same-name presets case-insensitively, skips invalid
  names, caps a file at 256 entries and reports imported/skipped counts in the
  status line. The file uses the same `version` + `presets` schema as
  `custom-presets.json`. A **Replace all existing custom presets** checkbox
  restores an exact backup instead of merging, and is ignored when the file has
  no valid entry so a bad file cannot empty the store.
- **Advanced preset management.** Custom presets can now be renamed without
  changing their values, duplicated under a new name, and sorted by name
  (case-insensitively). Renames and duplicates reject built-in/reserved names,
  collisions and write failures with distinct status messages.
- **Mask feather and mask contrast.** Two new skin-mask controls refine the
  transition without changing the detection threshold. Feather widens the
  boundary with a small nine-tap average; contrast tightens it around the mask
  midpoint. Both default to 0, so existing presets and saved scenes render
  exactly as before.
- **Toggle, cycling and compare hotkeys.** Each filter registers **Toggle Beauty
  Filter**, **Next preset**, **Previous preset** and **Hold to compare** under
  OBS **Settings → Hotkeys**. Toggle flips the source's enabled state, so the
  hotkey and the eye icon in the filter list stay in sync. Cycling follows menu
  order (built-in presets, then custom presets) and wraps at both ends. Compare
  disables the filter only while the key is held and restores the previous
  state on release.
- **`beauty-preset-test` coverage.** The test round-trips two presets through a
  fresh store, checks case-insensitive replacement, reserved names, missing
  files and safe-save `.bak` hygiene. It also covers rename/duplicate results,
  sorting, replace-all import, invalid-only files and mask feather/contrast
  round-tripping through custom presets.
- **Code signing policy and Windows version metadata.** The README now carries
  the policy SignPath Foundation requires, and the DLL embeds its product name
  and version from `BEAUTY_FILTER_VERSION`. The Windows job can sign the
  installer and the DLL through SignPath once the repository variables are
  configured; see `docs/SIGNING.md`.

### Fixed

- `SECURITY.md` lists the current supported line, the issue template offers
  the macOS download, and `check-version.sh` now guards both from drifting
  again.

## [1.11.0] - 2026-12-02

### Added

- **Offline diagnostics for bug reports.** A new **Diagnostics** group ends the
  properties page with a **Copy diagnostics** button (labelled **Save
  diagnostics** where no clipboard is available). It builds a compact report
  with the plugin and OBS versions, platform, GPU, graphics API, video mode,
  colour space, active preset, quality level and OBS log folder. On Windows the
  report goes to the clipboard; on Linux and macOS it is written to
  `obs-beauty-filter-diagnostics.txt` in the OBS config directory and the
  status line shows the exact path. The plugin still opens no socket and sends
  nothing anywhere.
- **macOS arm64 package.** CI now assembles a real OBS 33 `.plugin` bundle
  (`Contents/MacOS/obs-beauty-filter` + `Contents/Resources`), normalises the
  `libobs` dependency to `@rpath/libobs.framework/Versions/A/libobs`, ad-hoc
  signs the binary and publishes
  `obs-beauty-filter-1.11.0-macos-arm64.zip`. It is **not notarized** because
  that needs a paid Apple Developer Program; Gatekeeper bypass steps are in the
  README.
- **`beauty-diagnostics-test`** covers the report layout, unknown/empty fields
  and truncation, and runs on Linux (including ASan/UBSan), Windows and macOS.

### Changed

- macOS CI is no longer a compile-only check: it still builds libobs 33.0.3
  from source with `obs-deps`, but now also packages, signs and hashes the
  arm64 bundle, and rejects any binary that still references the CI workspace.
- Both READMEs, the compatibility matrix, testing guide, distribution guide,
  contribution guide and issue template document the diagnostics button, the
  macOS package and the Gatekeeper limitation.

## [1.10.1] - 2026-11-27

### Changed

- **Built and tested against OBS Studio 33.0.3**, the current stable Windows
  release, instead of 33.0.1. No plugin code changed: this release ships the
  same features rebuilt and verified on the newer OBS patch, and the version
  string in the OBS log now matches the artifact.
- Windows CI, the installer, both READMEs, the issue template, the testing
  guide and the compatibility matrix now reference 33.0.3.

## [1.10.0] - 2026-11-24

### Added

- **Master intensity** (`strength`) above the groups. One slider scales every
  effect together without touching the stored controls: `1` keeps the preset as
  saved and `0` returns the source. It is deliberately not part of the preset
  schema, so saved looks stay identical and the slider is free to move per
  shot.
- **Split position** (`split_position`) in **Performance & preview**. The split
  compare divider is no longer pinned to the centre; it can be dragged from 5%
  to 95% of the frame width, measured from the left edge.
- **Per-group reset.** Every property group now ends with a **Reset group**
  button that restores only that group's registered defaults, so a single
  experiment can be undone without losing the rest of the tuning.
- **Tests** for master intensity (`0` restores the source, `1` applies the
  effect) and for the moved split divider (`split_position = 0.25` keeps the
  left 10% untouched and processes the right side). The property-coverage test
  now also checks the new keys and reset buttons.

### Changed

- **Build provenance.** Release assets are attested with
  `actions/attest-build-provenance`, so anyone can run
  `gh attestation verify <file> --repo minhvuong097/obs-beauty-filter` and
  confirm the file came from this repository's workflow. Documented in
  `SECURITY.md` next to the `SHA256SUMS.txt` check.
- All three new controls are neutral at their defaults (`strength = 1`,
  `split_position = 0.5`, reset buttons unclicked), so existing scenes and the
  render-matrix goldens stay bit-identical.

## [1.9.0] - 2026-11-21

### Added

- **Even skin tone** (`even_tone`) in **Complexion**. It averages only the
  chroma component over a wide neighbourhood (13 taps, luma restored
  afterwards), so redness and blotches flatten while pores and fine luma
  texture stay intact. A smooth complexion produces no shift at all, and `0`
  keeps the old output bit-for-bit.
- **Under-eye correction** (`under_eye`) in **Face & eyes**. Two elliptical
  zones below the eyes lift the shadow and pull the colour toward neutral,
  weighted by how dark the pixel is, so the lower lid keeps its shape instead
  of receiving a flat brightness. The zones follow the automatic face box or
  the manual box and are disabled when face zones are off.
- **Under-eye zone preview** uses violet, next to the existing green prior,
  blue eyes and yellow mouth.
- **Preset schema 2.** Custom presets now persist **Auto light balance**,
  **Even skin tone** and **Under-eye**. Version 1 files still load; keys that
  are missing fall back to the built-in Default preset.
- **Defensive settings clamping.** Every numeric control is clamped to its
  documented range when settings are applied, so a hand-edited scene
  collection or an older custom preset cannot feed an out-of-range uniform to
  the shader. Turning light balance off also resets the measured gain.
- **Shader uniform audit.** Creation now logs the exact missing uniform names
  once, instead of silently rendering with a dead control.
- **Project tooling.** `.clang-format`, `.editorconfig`, `CMakePresets.json`,
  `BEAUTY_WERROR`, `format` / `format-check` targets, Dependabot, a pull
  request template and an automatic GitHub release job that publishes all
  packages plus `SHA256SUMS.txt`.
- **Expanded tests.** The preset test covers the new fields, a schema 2
  round-trip and a version 1 fallback. The load test checks that under-eye
  correction brightens only its zone, that even skin tone halves chroma
  contrast while preserving luma detail, and that every property key exists.

### Changed

- The Linux CI build now enables `-Werror`, adds `-Wshadow`,
  `-Wstrict-prototypes`, `-Wmissing-prototypes`, `-Wpointer-arith` and
  `-Wcast-qual`, and fails when `clang-format` would change a source file.
- Tooltips and labels for the new controls are translated in English and
  Vietnamese.

### Compatibility

- Built-in presets and their values are unchanged; the new controls default to
  `0`, so existing scenes and the render-matrix golden image are unaffected.

## [1.8.0] - 2026-11-13

### Added

- **Build identity in OBS.** The module now logs
  `[obs-beauty-filter] version 1.8.0 loaded (GPL-2.0-or-later)` and shows the
  same line at the bottom of the properties page, so a bug report can name the
  exact build. The version comes from `BEAUTY_FILTER_VERSION` in
  `CMakeLists.txt`; in-tree builds no longer inherit OBS' own version.
- **`SECURITY.md`** documents the supported versions, GitHub private
  vulnerability reporting, scope, and the checksum steps to verify a download.
- **`CONTRIBUTING.md`** collects the build/test commands, style rules, the
  tooltip/localisation workflow, the version-bump policy and the asset licence
  rules.

### Changed

- **The analysis readback is asynchronous.** The 64×N analysis grid is now
  staged on the frame that produces it and mapped on the next rendered frame,
  instead of mapping a copy queued in the same frame. One frame of latency is
  irrelevant for a face box or exposure measurement, and the render pass no
  longer waits for the GPU copy — the usual cause of stutter on a heavy scene.
  The bright/dark light-balance regression values are unchanged (161 → 117 and
  69 → 105).
- **Roadmap states what is paid.** Authenticode signing, macOS notarization and
  cloud ML inference are explicitly out of scope because they require a paid
  subscription; releases rely on public CI plus `SHA256SUMS.txt` instead.

### Fixed

- **The version in the demo captions** is read from `BEAUTY_FILTER_VERSION`
  rather than the `project()` line, which now expands a CMake variable.

## [1.7.0] - 2026-11-13

### Added

- **Demo images and GIF made with the plugin itself.** The README now shows a
  before/after still, a 100% crop at 200% zoom, a ping-pong GIF of the
  **Amount** slider and a real OBS properties screenshot. Every pixel comes from
  `tools/demo/render-demo.c`, a small offline renderer that starts a headless
  libobs graphics context, loads the built plugin and an `image_source`, and
  reads the processed frames back; ImageMagick and gifski only add captions.
  Build it with `-DBEAUTY_BUILD_DEMO_TOOLS=ON` and regenerate the set with
  `tools/demo/build-assets.sh`. The CC0 source photo, its credit and the
  regeneration steps live in [`assets/demo/README.md`](assets/demo/README.md).
- **Hover tooltips on every control.** OBS uses a property's description as the
  label, so the 1.6.0 layout shortened labels to keep the column aligned. The
  guidance is back as `long_description` (29 keys in English and Vietnamese),
  which OBS renders as a tooltip / help icon. Missing locale keys are skipped
  instead of displaying the raw key.
- **Dark-frame regression test.** `beauty-load-test` now also renders a dark
  skin tone through the light balance and requires the luma to rise, alongside
  the existing bright-frame check.
- **`BEAUTY_DEBUG_LIGHT=1`** prints the measured frame mean, skin mean, skin
  coverage, target and gain on the first analysis tick. It is off by default and
  only exists for field diagnostics.

### Fixed

- **Automatic light balance measured a luma of zero**, so the gain was pinned to
  the 2.5x clamp and bright frames were washed out. The analysis pass sampled
  the source through a uniform that reads back as 0 on the Mesa OpenGL driver,
  and it also only ran when skin detection or face tracking was on. Luma is now
  written into the **b** channel by the mask pass (where the sampled source is
  already bound), the analysis pass only averages it, and the mask pass runs
  whenever light balance is enabled. Verified on a real frame: gain converges to
  0.97 instead of 2.5, average luma 0.573 -> 0.571, a bright test frame goes
  161 -> 117 and a dark one 69 -> 105.
- **Wrong exposure target for portraits and dark scenes.** The measurement now
  uses two branches: when skin covers 2-90% of the frame the face sets the
  exposure (`0.85 * skin_mean + 0.15 * frame_mean`, target 0.30), otherwise the
  whole frame is used (target 0.18). A bright window behind the subject no
  longer darkens the face, and scenes without a clear subject are still lifted.
- **Slow recovery after a lighting change.** The gain ramp keeps its 0.25 rate
  for small corrections but adds 0.45 when the error exceeds 0.75, so walking
  into a dark room settles in a few frames instead of several seconds.

## [1.6.0] - 2026-11-12

### Added

- **Automatic light balance.** A new **Auto light balance** control in
  **Detail & light** measures scene brightness from the existing 64 px analysis
  readback (skin-weighted when a face is present) and lifts or lowers exposure
  toward a neutral level. A soft highlight shoulder protects SDR highlights,
  HDR sources are never clipped, and the measured gain is smoothed over several
  frames so lighting changes fade instead of pumping. `0` turns it off, `0.35`
  is the default and `1` is the strongest correction (gain capped at 2.5x).
- **New property page layout.** Controls are grouped as *Skin smoothing*,
  *Complexion*, *Detail & light*, *Face & eyes* and *Performance & preview*,
  with short labels that stay aligned instead of long sentences.
- **Brand identity.** A new mark — a six-petal aperture flower (pink, peach,
  gold, mint, blue, violet) on a deep-violet tile with an iris core and a white
  sparkle — paired with the full product name on a **single line**: `OBS` in
  Manrope Bold at a muted tone, `Beauty Filter` in Manrope ExtraBold. Ships an
  app icon, horizontal/stacked lockups (dark, light, mono) and a hero banner.
  Sources live in `assets/brand/svg`, exports in `assets/brand/png`, and
  `tools/brand/gen.py` regenerates everything. See
  [`assets/brand/README.md`](assets/brand/README.md) for the palette,
  clearspace and usage rules.
- **Installer branding.** The Windows setup now uses the app icon
  (`SetupIconFile`) and ships `obs-beauty-filter.ico` so the entry in **Apps &
  Features** and the uninstaller show the real logo.

### Changed

- Short, consistent property labels in English and Vietnamese. OBS uses a
  property's description as the slider label, so the previous long help text
  was truncated and pushed controls out of alignment; labels now fit on one
  line and the controls line up in a single column.
- Preset actions are labelled **Save preset**, **Delete preset** and
  **Reset to defaults**.

### Fixed

- Changing a slider could appear to do nothing because the property page was
  rebuilt on every modification callback. Manual edits now only mark the
  preset as *Custom* and leave the page (and the slider handle) alone.

## [1.5.0] - 2026-11-11

### Added

- **Windows `.exe` installer.** `obs-beauty-filter-1.5.0-windows-x64-setup.exe`
  detects the OBS Studio installation, closes a running OBS when needed, and
  installs the plugin into the OBS 33+ third-party plugin directory
  (`%ProgramData%\obs-studio\plugins\obs-beauty-filter`). It creates an entry in
  **Apps & Features** with a working uninstaller and offers to launch OBS when
  setup finishes.
- **Portable OBS support in the installer.** When a portable tree is detected
  (`portable_mode`, `portable_mode.txt`, `obs_portable_mode` or
  `obs_portable_mode.txt`), the plugin is installed into
  `<OBS>\plugins\obs-beauty-filter` instead.
- **Installer smoke test in Windows CI.** The workflow installs the generated
  setup silently into a temporary directory, verifies the DLL/effect/locales
  and uninstaller, then removes everything again.

### Changed

- The installer refuses to run on OBS 32 and older with a message that points
  to the ZIP package and the legacy layout instructions, so it can never
  install the new layout where an older OBS will not find it.
- Windows CI now publishes both the ZIP and the `.exe` in the
  `obs-beauty-filter-windows-x64` artifact.
- README installation instructions now lead with the `.exe` installer and keep
  the ZIP/manual layout as the fallback for older OBS and advanced setups.

## [1.4.0] - 2026-11-06

### Added

- **Custom presets.** Save the current creative settings under a name, reload
  them from the preset dropdown, overwrite an existing name, and delete them.
  Presets are stored in `custom-presets.json` inside the OBS module config
  directory, so they survive scene-collection changes and OBS restarts.
- **Reset button.** Restore every filter control to the built-in Default
  preset without removing and re-adding the filter.
- **GPU failure UI.** If the effect or a render target cannot be created, the
  properties page now shows an error message and the filter passes the source
  through unchanged instead of rendering black.
- **Render matrix test** (`beauty-render-matrix-test`): 8 presets at 360p,
  720p, 1080p and 1440p (opt-in 4K), opaque-alpha checks, 16F finite/range
  checks, and an optional sampled golden image at
  `tests/golden/render-matrix.txt`.
- **Sanitizer build.** `-DBEAUTY_SANITIZE=address,undefined` (or
  `undefined`) builds and tests with ASan/UBSan; Linux CI runs the complete
  suite under sanitizers.
- **Compatibility matrix** and **benchmark guide** for Intel i5-1235U at
  1080p/1440p/4K.
- GitHub issue templates and this changelog.

### Changed

- The property page now has a preset-name field plus Save/Delete/Reset buttons
  directly under the preset dropdown.
- The preset dropdown lists user presets as `Custom: <name>`.
- Manual control changes still switch the selection back to `Custom`, but the
  name field keeps the last saved name so it is easy to overwrite.
- `BEAUTY_SANITIZE` is now a string (`OFF`, `address,undefined` or
  `undefined`) and fails at configure time with a clear message when the
  compiler runtime is unavailable.
- Linux CI uses Clang + compiler-rt for the sanitizer job because Alpine's GCC
  does not ship libasan/libubsan.
- The load test also verifies that the preset/reset/error property controls
  exist.

### Fixed

- Custom preset names are validated case-insensitively against built-in
  presets, so a user preset can never shadow `Natural`, `Cinema`, etc.
- A missing custom preset file, an unreadable file or a hand-edited preset with
  missing keys falls back to the built-in Default preset.
- Saving a preset no longer duplicates an existing name that differs only in
  case.

## [1.3.0] - 2026-10-29

### Added

- Eight built-in starting presets: Default, Natural, Cinema, Studio, Soft,
  Beard, Dark skin and HDR.
- Preset unit test covering table integrity, lookup, apply and defaults.
- Documentation for every preset in English and Vietnamese.

### Changed

- Changing a creative control switches the preset selection to `Custom`.
- README, TUNING and TESTING documents updated for the preset workflow.

## [1.2.0] - 2026-10-20

### Added

- Frequency separation: a reduced-resolution bilateral base plus full-resolution
  detail reconstruction.
- HDR-safe analysis and output for `GS_CS_709_EXTENDED`, `GS_CS_709_SCRGB` and
  `GS_CS_SRGB_16F`.
- Anti-banding triangular dithering for 8-bit output.
- Fast / Balanced / High quality levels.
- D3D11 effect-compilation coverage in Windows CI.

### Fixed

- D3D11 shader compilation failure caused by scalar vector constructors.
- HDR double-scaling when the source was scRGB.
- Windows effect include paths now use forward slashes.

## [1.1.0] - 2026-10-06

### Added

- Initial public release: edge-preserving skin smoothing, layered skin mask,
  heuristic face region, teeth/eye zones, complexion controls, previews,
  opacity and alpha support.
- OBS 33+ plugin layout on Windows, legacy layout for OBS 32 and older.
- Linux and Windows CI builds with packaged artifacts.

[Unreleased]: https://github.com/minhvuong097/obs-beauty-filter/compare/v1.17.4...HEAD
[1.17.4]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.17.4
[1.17.3]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.17.3
[1.17.2]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.17.2
[1.17.1]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.17.1
[1.17.0]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.17.0
[1.16.0]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.16.0
[1.15.1]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.15.1
[1.15.0]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.15.0
[1.14.1]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.14.1
[1.14.0]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.14.0
[1.13.0]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.13.0
[1.12.0]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.12.0
[1.11.0]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.11.0
[1.10.1]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.10.1
[1.10.0]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.10.0
[1.9.0]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.9.0
[1.8.0]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.8.0
[1.7.0]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.7.0
[1.6.0]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.6.0
[1.5.0]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.5.0
[1.4.0]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.4.0
[1.3.0]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.3.0
[1.2.0]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.2.0
[1.1.0]: https://github.com/minhvuong097/obs-beauty-filter/releases/tag/v1.1.0
