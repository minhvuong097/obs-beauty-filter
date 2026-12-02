# Ký số và phân phối đáng tin cậy

**[English](SIGNING.en.md) | Tiếng Việt**

Trang này ghi lại chính xác bản phát hành được ký đến đâu, vì sao, và cách bật
ký số Windows miễn phí khi dự án được chấp thuận. Mục tiêu là để người dùng
kiểm tra được nguồn gốc mà không cần tin vào lời hứa của maintainer.

## Trạng thái hiện tại

| Hạng mục | Trạng thái | Ghi chú |
|---|---|---|
| Windows installer (`.exe`) | **Chưa ký Authenticode** | SmartScreen sẽ cảnh báo; xác minh bằng `SHA256SUMS.txt` |
| Windows ZIP | **Chưa ký** | DLL bên trong cũng chưa ký |
| macOS `.plugin` | **Ký ad-hoc, chưa notarize** | Gatekeeper cảnh báo lần đầu; cần Apple Developer Program trả phí để notarize |
| Checksum | `SHA256SUMS.txt` mỗi bản phát hành | Do job release tạo từ artifact CI |
| Build provenance | GitHub attestation + Sigstore | Kiểm tra bằng `gh attestation verify` |
| Reproducible build | Chưa | Cùng commit + cùng toolchain sẽ cho binary gần giống, chưa cam kết bit-for-bit |

Không có telemetry, không có auto-update, và plugin không mở kết nối mạng.

## 1. Ký số Windows miễn phí qua SignPath Foundation

Chứng chỉ Authenticode thương mại có giá hằng năm, nhưng
[SignPath Foundation](https://signpath.org/) cấp chứng chỉ **miễn phí cho dự án
mã nguồn mở** đủ điều kiện. Chứng chỉ thuộc về quỹ, không thuộc cá nhân, và
khóa riêng nằm trong HSM của SignPath — máy CI không bao giờ giữ khóa.

### Điều kiện thường được xét

- Giấy phép OSI-approved (dự án dùng GPL-2.0-or-later) và repository công khai.
- Dự án đang hoạt động, có người dùng thật và quy trình phát hành rõ ràng.
- Binary phát hành được tạo từ CI công khai của chính repository, không phải
  upload tay từ máy cá nhân.
- Maintainer trả lời được câu hỏi về quy trình build và bảo mật.

### Điều kiện bắt buộc theo Terms

Theo [điều khoản của SignPath Foundation](https://signpath.org/terms), hồ sơ
chỉ được xét khi đáp ứng đủ:

- **Code signing policy** trên trang chủ và trang tải/phát hành, ghi đúng câu
  "Free code signing provided by SignPath.io, certificate by SignPath
  Foundation", vai trò committer/reviewer/approver và privacy policy. Repo đã
  có mục này trong README.
- **Metadata** trên binary được ký: product name và product version. DLL lấy
  hai giá trị này từ `src/beauty-version.rc.in`; installer đã có `AppName` và
  `AppVersion` trong Inno Setup.
- **Quy trình phát hành công khai**, mỗi bản ký cần approver duyệt thủ công.
- **MFA** cho tài khoản GitHub và SignPath của mọi maintainer.
- **Không có mã độc, không có thành phần độc quyền**, có hướng dẫn gỡ cài đặt.

Dự án đã đáp ứng phần license, release, tài liệu và gỡ cài đặt; phần còn lại
phụ thuộc vào tài khoản và thao tác của maintainer.

### Các bước nộp hồ sơ

1. Đọc trang Foundation và mở biểu mẫu đăng ký tại <https://signpath.org/>.
2. Gửi URL repository, giấy phép, mô tả ngắn về plugin và đường dẫn workflow
   phát hành (`.github/workflows/build.yml`).
3. Nêu rõ artifact cần ký: `obs-beauty-filter-<version>-windows-x64-setup.exe`
   và `obs-beauty-filter-<version>-windows-x64.zip` (DLL bên trong ZIP).
4. Chờ xét duyệt. Đây là quy trình thủ công của SignPath, không phải bước CI.

Nội dung có thể dùng trực tiếp trong biểu mẫu (tiếng Anh):

```text
Project: OBS Beauty Filter
Repository: https://github.com/minhvuong097/obs-beauty-filter
License: GPL-2.0-or-later
Artifacts to sign:
  - obs-beauty-filter-<version>-windows-x64-setup.exe (Inno Setup 6 installer)
  - obs-beauty-filter-<version>-windows-x64.zip, which contains
    obs-beauty-filter.dll and the locale/effect data files
Build: GitHub Actions on windows-2022. OBS Studio 33.0.3 is built from source;
  the plugin is compiled with MSVC and -Werror. Every release is produced by
  CI from a v* tag; binaries are never uploaded by hand.
Workflow: .github/workflows/build.yml (Windows job)
Users: OBS Studio users who stream or record with a webcam.
Signing policy: tags matching v* only, installer plus the DLL inside the ZIP.
Verification: CI calls Get-AuthenticodeSignature and fails the release unless
  the result is Valid.
```

### Sau khi được chấp thuận

Trong SignPath UI, tạo:

- **Project** cho `obs-beauty-filter`.
- **Signing policy** chỉ cho phép tag `v*` (ví dụ `release-signing`).
- **Artifact configuration** mô tả file nào trong artifact được ký: installer
  `.exe` và `obs-beauty-filter.dll` bên trong ZIP. SignPath sẽ ký rồi đóng gói
  lại ZIP; cấu trúc thư mục được giữ nguyên.

Sau đó thêm vào repository:

| Loại | Tên | Giá trị |
|---|---|---|
| Variable | `SIGNPATH_ORGANIZATION_ID` | ID tổ chức trên SignPath |
| Variable | `SIGNPATH_PROJECT_SLUG` | slug project |
| Variable | `SIGNPATH_SIGNING_POLICY_SLUG` | slug signing policy |
| Variable | `SIGNPATH_ARTIFACT_CONFIGURATION_SLUG` | slug artifact configuration |
| Secret | `SIGNPATH_API_TOKEN` | API token do SignPath cấp |

Workflow đã được nối sẵn: khi cả bốn variable có giá trị **và** ref là tag
`v*`, job Windows tải gói chưa ký lên, gọi
`signpath/github-action-submit-signing-request@v3`, thay gói đã ký vào chỗ cũ,
rồi kiểm tra `Get-AuthenticodeSignature` phải trả về `Valid`. Nếu chữ ký không
hợp lệ, job thất bại và bản phát hành không được tạo.

Nếu variable trống (fork, pull request, hoặc trước khi được duyệt), ba bước ký
được bỏ qua và pipeline giữ nguyên hành vi cũ: phát hành bản chưa ký kèm
checksum.

### Kiểm tra sau khi ký

```powershell
Get-AuthenticodeSignature .\obs-beauty-filter-1.11.0-windows-x64-setup.exe |
  Format-List Status, SignerCertificate
```

`Status` phải là `Valid`. Người dùng cuối có thể xem **Properties → Digital
Signatures** trên file `.exe`.

## 2. macOS

Notarize bắt buộc Apple Developer Program trả phí (99 USD/năm), nên dự án chưa
làm. Gói hiện tại là arm64, ký ad-hoc:

- Gatekeeper cảnh báo lần đầu; hướng dẫn **Open Anyway** và
  `xattr -dr com.apple.quarantine` nằm trong README.
- Chữ ký ad-hoc **không** chứng minh nguồn gốc; chỉ checksum và attestation làm
  được điều đó.
- Khi có điều kiện, bước tiếp theo là universal binary (arm64 + x86_64) và
  notarize; cả hai đều không miễn phí ở phần notarize.

## 3. Vì sao chưa bật auto-update

Auto-update tải và chạy binary từ mạng. Trước khi có chữ ký Windows hợp lệ,
một bản cập nhật bị chặn bởi SmartScreen sẽ khiến người dùng tải lại thủ công,
và tệ hơn là tạo thói quen bấm **Run anyway**. Vì vậy plugin cố ý không có
auto-update; người dùng theo dõi **Watch → Custom → Releases**.

## 4. Liên quan

- [SECURITY.md](../SECURITY.md) — báo lỗi bảo mật và xác minh bản tải.
- [DISTRIBUTION.md](DISTRIBUTION.md) — quy trình phát hành và listing.
- [COMPATIBILITY.md](COMPATIBILITY.md) — tổ hợp OBS/nền tảng đã kiểm thử.
