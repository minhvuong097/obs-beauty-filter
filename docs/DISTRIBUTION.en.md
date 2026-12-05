# Release and distribution

**[Tiếng Việt](DISTRIBUTION.md) | English**

This document collects everything needed to make the plugin discoverable and
updatable at **zero cost**: GitHub Releases, OBS Forums Resources and log-based
bug reports.

## 1. Official release channel

GitHub Releases is the only source. Every `v*` tag runs the full CI matrix and
publishes:

- `obs-beauty-filter-<version>-windows-x64-setup.exe` (not Authenticode signed
  until the SignPath Foundation application is approved)
- `obs-beauty-filter-<version>-windows-x64.zip`
- `obs-beauty-filter-linux-x86_64.tar.gz`
- `obs-beauty-filter-<version>-macos-arm64.zip` (ad-hoc signed, not notarized)
- `SHA256SUMS.txt` + Sigstore build provenance

Never upload binaries by hand. The tagging procedure lives in
[CONTRIBUTING.md](../CONTRIBUTING.md#versioning-and-releases).

Windows signing status and the switch-on procedure are in
[SIGNING.md](SIGNING.en.md). The workflow skips signing when it is not
configured, so current releases remain unsigned and must be verified with
`SHA256SUMS.txt`.

The macOS arm64 package is built as an `obs-beauty-filter.plugin` bundle and
ad-hoc signed, **not notarized**, because that needs a paid Apple Developer
Program membership. When announcing it, always include the Gatekeeper steps
(`Open Anyway` or `xattr -dr com.apple.quarantine`) and state that the
signature is ad-hoc.

Every release body must include a **Code signing policy** section with the exact
sentence "Free code signing provided by SignPath.io, certificate by SignPath
Foundation", the committer/reviewer/approver roles and the privacy policy. This
is a SignPath Foundation requirement, not a choice; see
[SIGNING.md](SIGNING.en.md).

## 2. Listing on the OBS Plugin Directory

OBS has no paid store; the directory most users rely on is **OBS Forums →
Resources**:

<https://obsproject.com/forum/resources/>

Submission is **free** but goes through moderator review. Prepare the content
below and paste it into the form.

### 2.1. Metadata

| Field | Value |
|---|---|
| Title | `OBS Beauty Filter` |
| Category | Plugins |
| License | GPL-2.0-or-later |
| Source | <https://github.com/minhvuong097/obs-beauty-filter> |
| Download | <https://github.com/minhvuong097/obs-beauty-filter/releases/latest> |
| OBS version | 30.2+ (tested 33.0.3) |
| Platforms | Windows x64, Linux x86_64, macOS arm64 (not notarized) |
| Tagline | Natural GPU skin smoothing for OBS Studio, with HDR support. |

English description to paste:

> OBS Beauty Filter is a GPU-accelerated beauty filter for OBS Studio 30.2+. It
> smooths skin while preserving eyes, eyebrows, hair, pores and the face
> outline, with HDR-safe processing and a split-compare preview. Eight starting
> presets cover natural, cinema, studio, soft, beard, dark skin and HDR looks;
> custom presets are saved per user. An optional offline face assist improves
> eye and mouth placement with an embedded model, off by default. Windows x64,
> Linux x86_64 and macOS arm64 builds are provided; the macOS bundle is ad-hoc
> signed and not notarized. GPL-2.0-or-later, no telemetry and no third-party
> runtime.

### 2.2. Images and attachments

| Item | File in this repository |
|---|---|
| Icon | `assets/brand/png/icon-256.png` |
| Banner | `assets/brand/png/banner.png` |
| Before/after | `assets/demo/before-after.jpg` |
| Skin detail | `assets/demo/skin-detail.png` |
| OBS panel | `assets/demo/obs-panel.png` |
| Demo GIF | `assets/demo/amount-slider.gif` |
| Installer | asset of the latest release |

Images must be real plugin output, not mock-ups.

### 2.3. Submission steps

1. Sign in to OBS Forums and open **Resources → Add resource**.
2. Pick the **Plugins** category and paste the title, tagline and description.
3. Upload the installer or ZIP from the latest release.
4. State the requirements: OBS 30.2+, Windows 10/11, Linux x86_64 or macOS 13+
   on Apple Silicon, and a GPU with D3D11/OpenGL 3.3+.
5. Attach screenshots, the source link and the GPL-2.0-or-later license.
6. Submit and answer moderator questions.
7. After approval, add the resource link to the README download section and set
   it as the repository homepage.

### 2.4. Review notes

- Do not bundle OBS Studio or OBS libraries.
- Provide a public source link and a clear license.
- No advertising and no unrelated bundled software.
- State only the OBS versions actually tested; say explicitly that the macOS
  package is ad-hoc signed, not notarized and not runtime-tested inside a real
  OBS.app.

## 3. Updates

The plugin **does not check the network**: the project rules forbid network
access and telemetry. Users update manually:

1. Open <https://github.com/minhvuong097/obs-beauty-filter/releases>.
2. Download the latest build and run the installer (or unpack the ZIP).
3. Verify `SHA256SUMS.txt` when needed.

To be notified automatically, use **Watch → Custom → Releases** on GitHub.
In-plugin auto-update should only be enabled after Windows code signing is in
place; otherwise SmartScreen will block the downloaded build.

## 4. Bug reports and crashes

There is no automatic crash reporting. Users send logs through GitHub Issues:

| OS | Log directory |
|---|---|
| Windows | `%APPDATA%\obs-studio\logs\` |
| Linux | `~/.config/obs-studio/logs/` |
| macOS | `~/Library/Application Support/obs-studio/logs/` |

Include:

- the `[obs-beauty-filter] version ... loaded` line from the OBS log;
- OBS version, OS, GPU and driver;
- the preset and settings in use;
- steps to reproduce.

The issue form is at
[.github/ISSUE_TEMPLATE/bug-report.yml](../.github/ISSUE_TEMPLATE/bug-report.yml).
Do not attach private images or unredacted personal information.
