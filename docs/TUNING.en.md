# Tuning Guide

**English | [Tiếng Việt](TUNING.md)**

## 1. Recommended setup order

1. **Lighting and white balance first.** A beauty filter cannot fix purple/green lighting.
2. **Denoise before Beauty** if the webcam is noisy. Smoothing noisy footage creates smears.
3. **Skin mask**: enable **Show skin mask** and adjust **Skin sensitivity** until skin (face, neck, hands) is almost fully white while eyes/lips/hair/background stay black. Then raise **Mask feather** if the edge is harsh, or **Mask contrast** if the mask leaks onto hair/background.
4. **Face-aware zones**: keep it on, then enable **Show face zones** for a few seconds to confirm the face box, eyes and mouth are aligned. If not, use **Manual face box**.
5. **Amount + Radius**: raise until it looks right, then back off 10–20%.
6. **Detail preservation**: raise if skin looks flat; lower if blemishes/texture remain.
7. **Clarity**: add a little to keep eyes and hair sharp.
8. **Complexion**: adjust brightness/warmth/rosy in small amounts.
9. **Color**: add a little **Vibrance** (`10–20`) for a livelier image without turning skin orange, then fine-tune **Contrast** (`4–10`) for a professional pop. **Tint** should stay near zero unless the source white balance is off.
10. **Even skin tone**: add 0.15–0.35 when redness or blotches survive the smoothing; it moves chroma only, so pores stay.
11. **Auto light balance**: keep 0.35 for most scenes; raise it in very dark rooms or strong backlight.
12. **Temporal mask stability**: raise if the mask flickers; lower if fast head turns produce ghosting.
13. **Under-eye correction / Teeth / Eyes**: enable last, at small values, and verify with **Show face zones** (under-eye is violet).
14. **Master intensity**: once the look is right, use this slider to soften the whole effect for one shot without editing the preset (`1` = preset as saved, `0` = source).
15. **Split compare** to check: choose **Split layout** (left/right/top/bottom), drag **Split position** when you need a closer look at one area, then turn it off before going live.
16. In the **Diagnostics** group, press **Refresh tuning stats** to see measured skin coverage, face-tracking state, auto gain and frame luma; use it to check mask sensitivity and face detection.

## 2. Suggested presets

The filter panel starts with a **Starting preset** dropdown. Pick the entry closest to your camera and lighting, then fine-tune the controls below. Changing any creative control marks the selection as **Custom (use current settings)**; the numbers in this section are the exact values each preset applies.

**Default** restores the plugin defaults (Amount 0.35, Radius 6, Detail 0.35, sensitivity 0.50, Vibrance 12, Tint 0, Contrast 6, Rosy 0.15, Clarity 0.10, Glow 0.05, light balance 0.35, temporal 0.60, Balanced quality, anti-banding on). Use it as a clean baseline before choosing a camera-specific preset.

If only one group drifts too far, **Reset group** at the bottom of that group restores just that group and leaves the rest of the tuning alone. **Reset to defaults** still resets everything.

### Natural — 1080p webcam, indoor lighting

| Parameter | Value |
|---|---:|
| Amount | 0.35 |
| Radius | 6 |
| Detail | 0.40 |
| Sensitivity | 0.50 |
| Brightness | 0 |
| Warmth | 3 |
| Saturation | 0 |
| Vibrance | 10 |
| Tint | 0 |
| Contrast | 4 |
| Rosy | 0.12 |
| Even tone | 0 |
| Clarity | 0.10 |
| Glow | 0.05 |
| Face-aware zones | On |
| Temporal stability | 0.60 |
| Teeth / Eyes | 0 / 0 |
| Under-eye | 0 |
| Quality | Balanced |

### Cinema — 1440p/4K high-end camera

| Parameter | Value |
|---|---:|
| Amount | 0.28 |
| Radius | 8 |
| Detail | 0.55 |
| Sensitivity | 0.50 |
| Brightness | 0 |
| Warmth | 2 |
| Saturation | 0 |
| Vibrance | 18 |
| Tint | 2 |
| Contrast | 14 |
| Rosy | 0.10 |
| Even tone | 0 |
| Clarity | 0.08 |
| Glow | 0.04 |
| Face-aware zones | On |
| Temporal stability | 0.65 |
| Teeth / Eyes | 0.20 / 0.12 |
| Under-eye | 0 |
| Quality | High |
| Anti-banding | On |

High-end sensors already resolve a lot of texture, so use a higher Detail and a lower Amount than a 1080p webcam preset. The 1/2-resolution base keeps pores and fine lines while evening out broad blotches. If the GPU has no headroom, move Quality to `Balanced` rather than lowering Detail.

### Studio — close-up, discrete GPU

| Parameter | Value |
|---|---:|
| Amount | 0.60 |
| Radius | 10 |
| Detail | 0.28 |
| Sensitivity | 0.50 |
| Brightness | 4 |
| Warmth | 2 |
| Saturation | 2 |
| Vibrance | 22 |
| Tint | 0 |
| Contrast | 8 |
| Rosy | 0.18 |
| Even tone | 0 |
| Clarity | 0.12 |
| Glow | 0.10 |
| Face-aware zones | On |
| Temporal stability | 0.55 |
| Teeth / Eyes | 0.35 / 0.20 |
| Under-eye | 0 |
| Quality | High |

### Soft — dry skin, soft lighting

| Parameter | Value |
|---|---:|
| Amount | 0.45 |
| Radius | 8 |
| Detail | 0.30 |
| Sensitivity | 0.55 |
| Brightness | 3 |
| Warmth | 4 |
| Saturation | 4 |
| Vibrance | 16 |
| Tint | 1 |
| Contrast | 4 |
| Rosy | 0.20 |
| Even tone | 0 |
| Clarity | 0.08 |
| Glow | 0.18 |
| Face-aware zones | On |
| Temporal stability | 0.65 |
| Teeth / Eyes | 0.25 / 0.15 |
| Under-eye | 0 |
| Quality | Balanced |

### Men / beards

| Parameter | Value |
|---|---:|
| Amount | 0.22 |
| Radius | 5 |
| Detail | 0.60 |
| Sensitivity | 0.45 |
| Brightness | 0 |
| Warmth | 0 |
| Saturation | 0 |
| Vibrance | 8 |
| Tint | 0 |
| Contrast | 5 |
| Rosy | 0.05 |
| Even tone | 0 |
| Clarity | 0.12 |
| Glow | 0 |
| Face-aware zones | On |
| Temporal stability | 0.50 |
| Teeth / Eyes | 0.20 / 0.10 |
| Under-eye | 0 |
| Quality | Balanced |

### Deep skin tones

| Parameter | Value |
|---|---:|
| Amount | 0.30 |
| Radius | 6 |
| Detail | 0.45 |
| Sensitivity | 0.65–0.75 |
| Brightness | 3–6 |
| Warmth | 0–3 |
| Saturation | 2–5 |
| Vibrance | 12 |
| Tint | 0 |
| Contrast | 5 |
| Rosy | 0.05–0.10 |
| Even tone | 0 |
| Clarity | 0.10 |
| Glow | 0.05 |
| Face-aware zones | On |
| Temporal stability | 0.60 |
| Teeth / Eyes | 0.30 / 0.15 |
| Under-eye | 0 |
| Quality | Balanced |

Always check **Show skin mask**: if dark skin is not white, raise Sensitivity; if hair/background also turns white, lower it.

### HDR — Rec.709 extended / scRGB

| Parameter | Value |
|---|---:|
| Amount | 0.25–0.40 |
| Radius | 4–7 |
| Detail | 0.40–0.55 |
| Vibrance | 10 |
| Tint | 0 |
| Contrast | 4 |
| Glow | 0–0.05 |
| Even tone | 0 |
| Under-eye | 0 |
| Face-aware zones | On |
| Temporal stability | 0.50–0.65 |
| Quality | High (or Balanced on a slower GPU) |

HDR has a wider brightness range, so Glow and Rosy can easily look excessive. Start lower than the SDR presets and check highlights (lights, windows) for clipping. `GS_CS_SRGB_16F` uses the same path as Rec.709 extended; scRGB is handled with the 80-nit scale.

### Saving your own preset

1. Tune the filter until it matches your camera and lighting.
2. Type a name in **Preset name**.
3. Press **Save preset**. The preset appears in the
   dropdown as `Custom: <name>` and is selected immediately.
4. To update it later, select it, change the controls, and press Save again.
   Names are case-insensitive: saving `My Look` over `my look` replaces it.
5. Edit **Preset name** to the new name, then press **Rename preset** to rename
   the selected preset without touching its values; **Duplicate preset** copies
   it under the name currently typed. **Sort presets** reorders the whole list
   by name, case-insensitively.
6. Press **Delete preset** to remove the selected preset. If it was
   active, the selection falls back to Custom.

Names must be 1–64 characters, cannot be empty or contain control characters,
and cannot match `custom` or a built-in preset (`Default`, `Natural`, `Cinema`,
`Studio`, `Soft`, `Beard`, `Dark skin`, `HDR`). The filter shows a short status
message under the buttons after each action.

Custom presets live in `custom-presets.json` in the OBS module configuration
directory (on Windows:
`%APPDATA%\obs-studio\plugin_config\obs-beauty-filter\custom-presets.json`).
The file is human-readable and safe to back up; a missing key falls back to the
Default preset, except Vibrance, Tint and Contrast, which fall back to `0` for
presets saved before 1.15.0 so they keep their original look.

**Reset to defaults** restores the whole filter to the Default preset. It does
not delete custom presets.

### Sharing presets and the toggle hotkey

The **Preset files** group just below the preset buttons has four controls:

1. **Export file** + **Export presets** writes every custom preset to a JSON
   file. The default location is the OBS module config directory, but you can
   choose any folder.
2. **Import file** + **Check import file** reads the file and reports valid
   entries, existing names and invalid entries without changing any preset. Use
   it before importing a file from someone else.
3. **Import presets** merges presets from a JSON file. A preset with the same
   name (case-insensitive) is replaced; invalid names and entries beyond 256 are
   skipped, and the status line reports the counts.
4. Enable **Replace all existing custom presets** before importing to restore an
   exact backup instead of merging. If the file has no valid entry the import is
   ignored, so a bad file cannot empty the list.

The exported file uses the same schema as `custom-presets.json` (`version` +
`presets`), so it is safe to back up or hand to another user. Built-in presets
are not included.

To toggle the filter during a stream, open **Settings → Hotkeys** in OBS, find
**Beauty Filter** and assign a key to **Toggle Beauty Filter**. The hotkey flips
the filter's enabled state exactly like the eye icon in the filter list, so the
UI and the hotkey never disagree.

The same page has **Next preset** and **Previous preset**. They follow the menu
order: the 8 built-in presets first, then custom presets, wrapping at both ends.
From a manually tuned **Custom** state, **Next preset** starts at the first
preset and **Previous preset** starts at the last one.

**Hold to compare** temporarily disables the filter while the key is held and
restores the previous state on release. Use it to check for flat skin, lost
texture or a colour shift against the original without opening the properties
page.

If the effect or a GPU texture cannot be created, the property page shows a red
error message and the source passes through unchanged (no black frame). Check
the OBS log for the exact allocation or shader error, then reopen the filter or
restart OBS.

### Automatic light balance

**Auto light balance** lives in the **Detail & light** group. Every 6 frames the
filter measures brightness on a 64 px grid and picks one of two branches:

- **Skin covers 2–90% of the frame** — exposure follows the skin:
  `0.85 × skin brightness + 0.15 × frame brightness`, target 0.30. A bright
  window behind the subject no longer darkens the face, and skin tones even out.
- **Otherwise** (little or no skin) — whole-frame brightness with target 0.18,
  so a dark room without a clear subject is still lifted.

Gain is clamped to 0.5–2.5× and then smoothed adaptively: small errors move 0.25
per tick so the image does not breathe, while large errors (a lamp switching on
or off, walking into a dark room) take an extra 0.45 and settle within a few
frames. When lifting, a soft shoulder keeps SDR highlights from clipping; HDR
sources are never clipped.

- `0` — off; the source exposure is untouched.
- `0.35` — default; a sensible correction for indoor webcams.
- `0.7–1.0` — very dark or strongly backlit scenes; gain is capped at 2.5×.

The slider is independent from presets: switching presets keeps the balance
level you set. If skin looks flat or shadows lose detail, lower the slider
before raising **Brightness** in **Complexion**. To see the actual numbers, run
OBS with `BEAUTY_DEBUG_LIGHT=1` (see `docs/TESTING.md`).

## 3. Tuning the face zones

### When to enable them

- Enable **Face-aware zones** when using **Teeth whitening**, **Eye brightening** or **Under-eye correction**.
- The face prior also reduces false positives on skin-coloured walls and furniture.
- Disable it when you do not need teeth/eye processing and want to save GPU time.

### Checking the face box

1. Enable **Show face zones**.
2. Expected colours:
   - **green**: face prior (face + neck),
   - **blue**: the two eye ellipses,
   - **violet**: the two under-eye ellipses,
   - **yellow**: the mouth ellipse.
3. If the box is wrong:
   - Enable **Manual face box**.
   - Adjust **Face center X/Y** to centre it on the face.
   - Adjust **Face width/height** to fit. These are **full dimensions**, not half-extents.
4. Disable **Show face zones** when finished.

### Recommended amounts

- **Teeth whitening**: `0.2–0.5`. Above `0.6`, lips/gums can look washed out.
- **Eye brightening**: `0.1–0.3`. Above `0.4`, eyes can look unnaturally white or glow around the socket.
- **Under-eye correction**: `0.2–0.4`. Above `0.6`, the lower lid can look flat or grey; the effect is shadow-weighted, so dark circles need a little more than mild shadows.
- **Temporal stability**: `0.4–0.7` is the safe range. Above `0.8` fast head turns can ghost; below `0.3` the mask may flicker.
- If skin around the eyes/mouth also brightens, lower Teeth/Eyes first, then shrink the face box.

## 4. Troubleshooting

| Symptom | Likely cause | Fix |
|---|---|---|
| Skin looks flat, texture lost | Amount/Radius too high, Detail too low | Lower Amount/Radius, raise Detail |
| Eyes/hair look soft | Low Clarity, high Radius | Raise Clarity, lower Radius |
| Skin-coloured wood/wall gets smoothed | Mask picks up skin colours | Show skin mask; lower Sensitivity; enable Face-aware zones; use Manual face box if needed |
| Lips look pale/blurred | Mask covers lips | Lower Sensitivity; lower Amount; add Clarity |
| Skin too red/pink | High Rosy/Warmth | Lower Rosy and Warmth |
| Skin looks yellow/green | Wrong source white balance | Fix white balance first; use a little Warmth |
| Mask flickers during motion | Low temporal value, per-pixel mask changes | Raise Temporal stability (0.6–0.75); lower Amount; raise Detail |
| Ghosting on fast head turns | Temporal too high | Lower Temporal stability (0.3–0.5) |
| Teeth whitening does nothing | No face box, teeth too dark/yellow, or wrong zone | Enable Face-aware zones; Show face zones; use Manual face box; raise Teeth moderately |
| Teeth whitening also whitens lips | Mouth zone too large or Teeth too high | Shrink Face height/width; lower Teeth |
| Eye brightening brightens skin | Eye zones too large or Eyes too high | Lower Eyes; shrink Face width/height; check zone preview |
| Under-eye area looks flat/grey | Under-eye too high, or the area was already neutral | Lower Under-eye; check the violet preview; use 0.2–0.4 for deep shadows |
| Under-eye shadows do not change | Face zones off, wrong box, or Under-eye near 0 | Enable Face-aware zones; fix the box; raise Under-eye |
| Redness/blotches remain | Even tone too low | Raise Even tone to 0.15–0.35; keep Detail high enough to retain pores |
| Skin looks washed out | Even tone too high | Lower Even tone; add a little Rosy/Warmth to restore colour |
| Face box jumps around | Multiple people, skin-coloured background, occluded face | Use Manual face box; lower Sensitivity; disable Face-aware if not using teeth/eye/under-eye |
| FPS drops | High Quality/Radius, 4K, face-aware on | Lower Quality, lower Radius, disable Glow, disable Face-aware if unused |
| HDR highlights clip | Glow/Rosy too high or source already clipped | Lower Glow/Rosy; check the source; the filter does not tone-map |
| No visible effect | Amount/Opacity = 0, or unsupported source colour space | Check Amount/Opacity; read the OBS log |
| Filter does not appear | Wrong DLL/data location | Check the install layout and OBS log |

## 5. Working with multiple skin tones

- Do not use one preset for everyone.
- Check the mask under three conditions: bright light, low light and backlight.
- Avoid Amount > 0.6 on deep skin tones unless you have verified it; detail can disappear.
- For very light skin, lower Brightness and Rosy to avoid clipping highlights.
- For deep skin tones, raise Sensitivity but check the face box; the face prior can cut off skin outside the ellipse if the box is too small.
- If a stream has multiple people, use a separate filter per camera/source rather than one shared filter. The detector currently handles one face box.

## 6. Recommended filter order

```
Camera → Denoise → Color Correction (if needed) → Beauty Filter → Sharpen (very light) → Scene
```

- Put Beauty **after** denoise so noise is not blurred into patches.
- Put Sharpen **after** Beauty if you need detail back, but only 0.05–0.15.
- Do not stack several smoothing filters (Beauty + Blur + Sharpen); it creates halos.
