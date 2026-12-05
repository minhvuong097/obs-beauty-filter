# Phát hành và phân phối

**Tiếng Việt | [English](DISTRIBUTION.en.md)**

Tài liệu này gom mọi việc cần làm để người dùng tìm thấy và cập nhật plugin,
với chi phí **0đ**: GitHub Releases, OBS Forums Resources và báo lỗi qua log.

## 1. Kênh phát hành chính thức

GitHub Releases là nguồn duy nhất. Mỗi tag `v*` chạy toàn bộ matrix CI rồi
đăng:

- `obs-beauty-filter-<version>-windows-x64-setup.exe` (chưa ký Authenticode
  cho tới khi SignPath Foundation duyệt hồ sơ)
- `obs-beauty-filter-<version>-windows-x64.zip`
- `obs-beauty-filter-linux-x86_64.tar.gz`
- `obs-beauty-filter-<version>-macos-arm64.zip` (ký ad-hoc, chưa notarize)
- `SHA256SUMS.txt` + Sigstore build provenance

Không upload binary thủ công. Quy trình tag nằm trong
[CONTRIBUTING.md](../CONTRIBUTING.md#versioning-and-releases).

Trạng thái ký số Windows và cách bật sau khi được duyệt nằm trong
[SIGNING.md](SIGNING.md). Workflow tự bỏ qua bước ký khi chưa cấu hình, nên
bản phát hành hiện tại vẫn chưa ký và cần xác minh bằng `SHA256SUMS.txt`.

Gói macOS arm64 được CI dựng thành bundle `obs-beauty-filter.plugin` và ký
ad-hoc, **không notarize** vì cần Apple Developer Program trả phí. Khi công bố,
luôn kèm hướng dẫn Gatekeeper (`Open Anyway` hoặc `xattr -dr
com.apple.quarantine`) và ghi rõ đây là chữ ký ad-hoc.

Mỗi release body phải có mục **Code signing policy** với đúng câu "Free code
signing provided by SignPath.io, certificate by SignPath Foundation", vai trò
committer/reviewer/approver và privacy policy. Đây là điều kiện của SignPath
Foundation, không phải lựa chọn; xem [SIGNING.md](SIGNING.md).

## 2. Đưa lên OBS Plugin Directory

OBS không có cửa hàng trả phí; directory được người dùng dùng nhiều nhất là
**OBS Forums → Resources**:

<https://obsproject.com/forum/resources/>

Gửi resource **miễn phí**, nhưng phải qua moderator duyệt. Chuẩn bị sẵn nội
dung dưới đây để dán.

### 2.1. Metadata

| Trường | Giá trị |
|---|---|
| Title | `OBS Beauty Filter` |
| Category | Plugins |
| License | GPL-2.0-or-later |
| Source | <https://github.com/minhvuong097/obs-beauty-filter> |
| Download | <https://github.com/minhvuong097/obs-beauty-filter/releases/latest> |
| OBS version | 30.2+ (tested 33.0.3) |
| Platforms | Windows x64, Linux x86_64, macOS arm64 (chưa notarize) |
| Tagline | Natural GPU skin smoothing for OBS Studio, with HDR support. |

Mô tả tiếng Anh để dán:

> OBS Beauty Filter is a GPU-accelerated beauty filter for OBS Studio 30.2+. It
> smooths skin while preserving eyes, eyebrows, hair, pores and the face
> outline, with HDR-safe processing and a split-compare preview. Eight starting
> presets cover natural, cinema, studio, soft, beard, dark skin and HDR looks;
> custom presets are saved per user. An optional offline face assist improves
> eye and mouth placement with an embedded model, off by default. Windows x64,
> Linux x86_64 and macOS arm64 builds are provided; the macOS bundle is ad-hoc
> signed and not notarized. GPL-2.0-or-later, no telemetry and no third-party
> runtime.

### 2.2. Ảnh và tệp đính kèm

| Mục | Tệp trong repo |
|---|---|
| Icon | `assets/brand/png/icon-256.png` |
| Banner | `assets/brand/png/banner.png` |
| Trước/sau | `assets/demo/before-after.jpg` |
| Cận da | `assets/demo/skin-detail.png` |
| Panel OBS | `assets/demo/obs-panel.png` |
| GIF demo | `assets/demo/amount-slider.gif` |
| Gói cài đặt | asset của release mới nhất |

Ảnh phải là kết quả thật của plugin, không dùng mock-up.

### 2.3. Các bước gửi

1. Đăng nhập OBS Forums và mở **Resources → Add resource**.
2. Chọn category **Plugins**, dán title/tagline/mô tả ở trên.
3. Tải lên installer hoặc ZIP của release mới nhất.
4. Ghi rõ yêu cầu: OBS 30.2+, Windows 10/11, Linux x86_64 hoặc macOS 13+ trên
   Apple Silicon; GPU hỗ trợ D3D11/OpenGL 3.3+.
5. Đính kèm ảnh, link source và license GPL-2.0-or-later.
6. Gửi và trả lời moderator nếu họ hỏi thêm.
7. Sau khi được duyệt, thêm link resource vào phần Download của README và đặt
   làm homepage của repository.

### 2.4. Lưu ý khi duyệt

- Không bundle OBS Studio hoặc thư viện của OBS.
- Phải có link source công khai và license rõ ràng.
- Không quảng cáo, không bundle phần mềm không liên quan.
- Ghi đúng phiên bản OBS đã kiểm thử; nói rõ gói macOS chỉ ký ad-hoc, chưa
  notarize và chưa kiểm thử runtime trong OBS.app thật.

## 3. Cập nhật

Plugin **không tự kiểm tra mạng**: quy định dự án cấm network access và
telemetry. Người dùng cập nhật thủ công:

1. Mở <https://github.com/minhvuong097/obs-beauty-filter/releases>.
2. Tải bản mới nhất và chạy installer (hoặc giải nén ZIP).
3. Kiểm tra `SHA256SUMS.txt` nếu cần.

Muốn tự động nhận thông báo, bấm **Watch → Custom → Releases** trên GitHub.
Auto-update trong plugin chỉ nên bật sau khi có ký số Windows, nếu không
SmartScreen sẽ chặn bản tải về.

## 4. Báo lỗi và crash

Không có crash reporting tự động. Người dùng gửi log qua GitHub Issues:

| Hệ điều hành | Thư mục log |
|---|---|
| Windows | `%APPDATA%\obs-studio\logs\` |
| Linux | `~/.config/obs-studio/logs/` |
| macOS | `~/Library/Application Support/obs-studio/logs/` |

Kèm theo:

- dòng `[obs-beauty-filter] version ... loaded` trong log OBS;
- phiên bản OBS, hệ điều hành, GPU và driver;
- preset và thông số đang dùng;
- các bước tái hiện.

Mẫu issue đã có sẵn tại
[.github/ISSUE_TEMPLATE/bug-report.yml](../.github/ISSUE_TEMPLATE/bug-report.yml).
Không đính kèm ảnh riêng tư hoặc thông tin cá nhân chưa che.
