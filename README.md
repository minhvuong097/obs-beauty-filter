<p align="center">
  <img src="assets/brand/png/icon-256.png" alt="OBS Beauty Filter" width="140" height="140">
</p>

<h1 align="center"><picture><source media="(prefers-color-scheme: dark)" srcset="assets/brand/png/wordmark-obs-dark.png"><source media="(prefers-color-scheme: light)" srcset="assets/brand/png/wordmark-obs-light.png"><img alt="OBS" src="assets/brand/png/wordmark-obs-dark.png" width="61" height="23"></picture> Beauty Filter</h1>

<p align="center">
  <a href="README.en.md">English</a> | <strong>Tiếng Việt</strong>
</p>

<p align="center">
  <a href="https://github.com/minhvuong097/obs-beauty-filter/actions/workflows/build.yml"><img alt="Build" src="https://github.com/minhvuong097/obs-beauty-filter/actions/workflows/build.yml/badge.svg?style=flat-square"></a>
  <a href="https://github.com/minhvuong097/obs-beauty-filter/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/minhvuong097/obs-beauty-filter?display_name=tag&style=flat-square"></a>
  <a href="https://obsproject.com"><img alt="OBS Studio 30.2+" src="https://img.shields.io/badge/OBS-30.2%2B-6b46c1?style=flat-square"></a>
  <br>
  <a href="LICENSE"><img alt="License: GPL-2.0-or-later" src="https://img.shields.io/badge/license-GPL--2.0--or--later-blue?style=flat-square"></a>
  <a href="#cài-đặt"><img alt="Platform: Windows | Linux | macOS" src="https://img.shields.io/badge/Windows%20%7C%20Linux%20%7C%20macOS-0078d4?style=flat-square"></a>
  <br>
  <a href="#kiến-trúc-kỹ-thuật"><img alt="Renderer: GPU pipeline, optional offline face assist" src="https://img.shields.io/badge/GPU%20pipeline%20%C2%B7%20offline%20face%20assist-success?style=flat-square"></a>
  <a href="https://github.com/minhvuong097/obs-beauty-filter/releases"><img alt="Total downloads" src="https://img.shields.io/github/downloads/minhvuong097/obs-beauty-filter/total?style=flat-square"></a>
  <br>
  <a href="https://en.wikipedia.org/wiki/C_(programming_language)"><img alt="C" src="https://img.shields.io/badge/C-A8B9CC?logo=c&logoColor=white&style=flat-square"></a>
  <a href="https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/dx-graphics-hlsl"><img alt="HLSL" src="https://img.shields.io/badge/HLSL-5C2D91?style=flat-square"></a>
  <a href="https://cmake.org"><img alt="CMake" src="https://img.shields.io/badge/CMake-064F8C?logo=cmake&logoColor=white&style=flat-square"></a>
  <a href="https://microsoft.com/powershell"><img alt="PowerShell" src="https://img.shields.io/badge/PowerShell-5391FE?logo=powershell&logoColor=white&style=flat-square"></a>
  <a href="https://www.python.org"><img alt="Python" src="https://img.shields.io/badge/Python-3776AB?logo=python&logoColor=white&style=flat-square"></a>
</p>

<p align="center">
  <a href="#demo">Demo</a> ·
  <a href="#tính-năng">Tính năng</a> ·
  <a href="#cài-đặt">Cài đặt</a> ·
  <a href="#sử-dụng-nhanh">Sử dụng nhanh</a> ·
  <a href="#thông-số">Thông số</a> ·
  <a href="#kiến-trúc-kỹ-thuật">Kiến trúc</a> ·
  <a href="#hiệu-năng">Hiệu năng</a> ·
  <a href="#kiểm-thử">Kiểm thử</a> ·
  <a href="#changelog-và-tương-thích">Changelog</a> ·
  <a href="#giấy-phép">Giấy phép</a>
</p>

Plugin bộ lọc làm đẹp cho **OBS Studio** trên Windows, Linux và macOS. Windows/Linux được kiểm thử đầy đủ; gói macOS arm64 được build và đóng gói trong CI, ký ad-hoc nhưng **chưa notarize** và chưa kiểm thử runtime. Phiên bản **1.17.4** xử lý làm đẹp hoàn toàn trên GPU, hòa vào pipeline filter tiêu chuẩn của OBS, không đọc ngược frame full-resolution về CPU và không phụ thuộc runtime bên thứ ba. **Face Assist** là tùy chọn ngoại tuyến, mặc định tắt: một model nhỏ chạy trên CPU để đặt vùng mắt/miệng chính xác hơn.

Mục tiêu: làn da mịn tự nhiên cho livestream/webcam **và camera độ phân giải cao** mà vẫn giữ chi tiết mắt, lông mày, tóc, lỗ chân lông và viền khuôn mặt; đồng thời xử lý đúng nguồn HDR.

### Tài liệu

| Tài liệu | Nội dung |
|---|---|
| [docs/TUNING.md](docs/TUNING.md) | Công thức chỉnh theo từng tình huống: webcam, cinema, close-up, da sẫm màu, HDR |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | Luồng multi-pass, công thức shader và các quyết định thiết kế |
| [docs/TESTING.md](docs/TESTING.md) | Test matrix, cách đọc output, benchmark và chẩn đoán |
| [docs/COMPATIBILITY.md](docs/COMPATIBILITY.md) | Ma trận OBS, nền tảng và không gian màu đã kiểm thử |
| [docs/AI-FACE-SPIKE.md](docs/AI-FACE-SPIKE.md) | Spike nhận diện khuôn mặt AI cục bộ: số đo, license, chi phí, khuyến nghị |
| [docs/FACE-ASSIST.md](docs/FACE-ASSIST.md) | Face Assist ngoại tuyến: cách bật, quyền riêng tư, hiệu năng và giới hạn |
| [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) | Giấy phép thành phần bên thứ ba (libfacedetection, BSD-3-Clause) |
| [docs/SIGNING.md](docs/SIGNING.md) | Trạng thái ký số Windows/macOS và cách bật SignPath miễn phí |
| [CONTRIBUTING.md](CONTRIBUTING.md) | Build, test, style và quy trình phát hành |
| [SECURITY.md](SECURITY.md) | Báo lỗi bảo mật, xác minh SHA-256 và build provenance |
| [CHANGELOG.md](CHANGELOG.md) | Ghi chú phát hành theo từng phiên bản |

## Demo

<img src="assets/demo/before-after.jpg" alt="Ảnh gốc và ảnh sau khi qua Beauty Filter">

Đây là **kết quả thật của plugin**, không phải mock-up: khung 1024×683 được render
qua libobs headless với Amount 0.62, Radius 9 px, Detail 0.40, Light balance 0.45,
Rosy 0.12 và Clarity 0.08.

<p align="center">
  <img src="assets/demo/amount-slider.gif" alt="Quét Amount từ 0.00 đến 0.90" width="640">
</p>

Crop 100% phóng 200% — lỗ chân lông, lông mày và tóc vẫn còn, chỉ mảng da phẳng
màu hơn:

<img src="assets/demo/skin-detail.png" alt="Crop cận da trước và sau khi lọc">

<p align="center">
  <img src="assets/demo/obs-panel.png" alt="Trang thuộc tính Beauty Filter trong OBS" width="740">
</p>

Biểu tượng **?** cạnh mỗi nhãn là tooltip hướng dẫn (EN/VI). Ảnh gốc là ảnh CC0
của jonas.svidras; ghi công, miễn trừ và cách tạo lại nằm trong
[`assets/demo/README.md`](assets/demo/README.md).

## Tính năng

- **Frequency separation cho da**: pass base bilateral ở 1/2–1/4 độ phân giải (25 mẫu Vogel disk), tái tạo chi tiết full-resolution — làm mịn mảng da lớn mà vẫn giữ texture và giảm halo ở 1440p/4K.
- **Làm mịn edge-preserving**: bilateral filter 9/13/25 mẫu, giảm mụn nhẹ và se khít lỗ chân lông nhưng không làm mất cạnh.
- **Skin mask nhiều tầng**: nhận diện tông da trong YCbCr, thêm **neighbourhood coherence**, **loại gradient/texture** (tóc, vân gỗ) và **temporal stabilisation** để giảm nhấp nháy. **Độ mềm viền mask** và **Độ tương phản mask** tinh chỉnh riêng phần chuyển tiếp ở quai hàm/cổ mà không đổi ngưỡng nhận diện.
- **Face region heuristic**: ước lượng khung mặt từ connected component của skin mask trên grid nhỏ 64×N, có temporal smoothing và **khung mặt thủ công** khi tự nhận diện sai. Không cần ONNX/MediaPipe.
- **Face Assist (tùy chọn, ngoại tuyến)**: model nhỏ nhúng sẵn trong plugin lấy khung mặt, tâm hai mắt và miệng; chạy 2 lần/giây trên thread riêng, không mạng, không telemetry, tự quay về heuristic khi không thấy mặt. Xem [docs/FACE-ASSIST.md](docs/FACE-ASSIST.md).
- **Face prior**: giảm nhận nhầm tường/gỗ/quần áo màu da bằng ellipse mặt + cổ.
- **Teeth whitening**: làm trắng vùng răng trong ellipse miệng, chỉ trên pixel sáng, ít bão hòa và trung tính.
- **Eye brightening**: làm sáng lòng trắng và nâng nhẹ iris/pupil trong hai ellipse mắt.
- **Đều màu da**: chỉ lấy trung bình kênh chroma trên vùng lân cận rộng, làm phẳng mảng đỏ và vết loang màu nhưng vẫn giữ texture luma (lỗ chân lông); da vốn đã đều thì gần như không đổi.
- **Giảm quầng mắt**: hai vùng mềm dưới mắt nâng bóng tối và trung hòa màu, trọng số theo độ tối để mí dưới vẫn giữ được form.
- **Giữ chi tiết**: tách high-frequency, ưu tiên giữ luma (lỗ chân lông) hơn chroma (mảng đỏ), làm nét vùng không phải da.
- **Tinh chỉnh sắc tố da**: sáng kiểu phơi sáng, ấm giữ luma, bão hòa, sắc hồng — cân theo skin mask.
- **Màu pro toàn ảnh**: **Độ tươi màu** nâng vùng màu nhạt nhưng bảo vệ da và vùng đã đậm, **Sắc lệch** cân xanh lá/hồng tím mà không đổi luma, **Độ tương phản** thêm đường cong S nhẹ và an toàn HDR. Mặc định (`12 / 0 / 6`) cho look pro ngay; mỗi preset có giá trị riêng.
- **Cân bằng sáng tự động**: đo độ sáng khung hình trên grid 64 px (ưu tiên vùng da) rồi nâng hoặc hạ phơi sáng về mức trung tính, kèm shoulder giữ highlight — hết cháy sáng hoặc tối om mà da vẫn đều màu. Slider 0 = tắt, 0.35 = mặc định, 1 = mạnh.
- **Soft glow**: ánh sáng mềm chỉ trên highlight, vùng tối vẫn sạch.
- **Chống dải màu**: triangular dithering cho ngõ ra 8-bit, tránh banding khi da mịn trên nền gradient.
- **HDR-safe**: xử lý `GS_CS_709_EXTENDED`, `GS_CS_709_SCRGB` và `GS_CS_SRGB_16F` trong linear light, giữ highlight > mức trắng SDR (không bypass, không clip).
- **Preview**: skin mask, split view với vạch chia kéo được từ 5% đến 95% và chọn phía ảnh gốc (trái/phải/trên/dưới), cùng face/eye/mouth/under-eye zones.
- **Cường độ tổng**: một thanh trượt nhân toàn bộ hiệu ứng mà không đổi giá trị từng control; preset vẫn giữ nguyên look, thanh này chỉ kéo nhanh cho từng cảnh quay.
- **Đặt lại từng nhóm**: mỗi nhóm có nút reset riêng, trả nhóm đó về mặc định mà không mất phần chỉnh còn lại.
- **Preset khởi đầu**: Natural, Cinema, Studio, Soft, Beard, Dark skin, HDR và Default. Chọn preset rồi tinh chỉnh; mọi thay đổi tay sẽ được đánh dấu là **Tùy chỉnh**.
- **Preset tùy chỉnh**: lưu, ghi đè, **đổi tên**, **nhân bản**, **sắp xếp theo tên**, tải lại và xóa phong cách của bạn. Dữ liệu nằm trong `custom-presets.json` ở thư mục cấu hình module OBS, tồn tại qua thay đổi scene collection và khởi động lại.
- **Xuất/nhập preset**: ghi toàn bộ preset tùy chỉnh ra tệp JSON để backup hoặc chuyển máy, rồi nhập lại; preset trùng tên được thay thế, mục không hợp lệ bị bỏ qua. Nút **Kiểm tra tệp nhập** báo trước số mục hợp lệ, số tên đã tồn tại và số mục lỗi mà không ghi gì. Tùy chọn **Thay thế toàn bộ preset tùy chỉnh hiện có** khôi phục đúng bản backup thay vì gộp, và tự bỏ qua nếu tệp không có mục hợp lệ.
- **Hotkey**: gán phím trong **Cài đặt → Phím tắt** để bật/tắt filter, chuyển **preset kế tiếp/trước**, hoặc **giữ để so sánh** ảnh gốc mà không cần mở bảng thuộc tính.
- **Đặt lại mặc định**: đưa toàn bộ thông số về preset Default mà không cần xóa và thêm lại filter.
- **Lỗi an toàn**: nếu effect hoặc texture GPU không tạo được, trang thuộc tính hiện thông báo lỗi và nguồn đi qua nguyên vẹn thay vì ra frame đen.
- **3 mức hiệu năng**: Fast / Balanced / High.
- **Hỗ trợ alpha**, SDR 8-bit và SDR 16-bit.
- **Song ngữ**: English và Tiếng Việt.
- **Tooltip đầy đủ**: nhãn ngắn giữ các control thẳng cột, còn hướng dẫn một câu hiện trong tooltip (biểu tượng **?**) cho từng control.
- **Readback bất đồng bộ**: grid phân tích 64 px được map ở frame kế tiếp, không chặn pass render; scene nặng không còn giật vì CPU chờ GPU.
- **Chẩn đoán thời gian GPU (tuỳ chọn)**: bật **Đo thời gian GPU** trong nhóm Chẩn đoán để đo các pass làm đẹp bằng timestamp GPU hoãn lại. Query được đọc sau 30 khung hình nên không chặn render; thống kê chỉnh hiện tổng cùng trung bình mask/base/final, còn báo cáo chẩn đoán ghi tổng. Mặc định tắt.
- **Chẩn đoán ngoại tuyến**: nút trong nhóm **Chẩn đoán** tạo khối báo lỗi gồm phiên bản plugin/OBS, GPU, chế độ video, preset và thư mục log. Trên Windows báo cáo được sao chép vào clipboard; trên Linux/macOS được ghi thành `obs-beauty-filter-diagnostics.txt` trong thư mục cấu hình OBS. Không gửi dữ liệu qua mạng.
- **Thống kê chỉnh trực tiếp**: nút **Cập nhật thống kê chỉnh** hiện vùng da đo được, trạng thái khóa mặt, gain cân bằng sáng và luma khung từ pass phân tích mask gần nhất, giúp chọn độ nhạy/viền mask và kiểm tra face tracking mà không cần đọc log.
- **Phiên bản trong OBS**: log và cuối trang thuộc tính ghi rõ bản build, tiện đối chiếu khi báo lỗi.

## Cấu trúc project

```
obs-beauty-filter/
├── .github/
│   ├── workflows/build.yml  # CI: build, test, release + checksum
│   ├── scripts/             # build-linux/windows, release-notes, check-version
│   └── release-notes/       # nội dung release theo từng tag
├── CHANGELOG.md
├── CMakeLists.txt
├── CONTRIBUTING.md          # quy ước build/test/style/phát hành
├── SECURITY.md              # báo lỗi bảo mật, xác minh checksum
├── src/
│   ├── beauty-filter.c      # filter lifecycle, resources, presets/hotkeys
│   ├── beauty-render.c      # multi-pass render (capture, mask, base, main)
│   ├── beauty-filter.h
│   ├── beauty-filter-internal.h # shared state, macros and cross-unit prototypes
│   ├── beauty-analysis.c    # mask/light analysis + Face Assist readback
│   ├── beauty-properties.c  # properties page, tooltips and status line
│   ├── beauty-properties-presets.c  # custom preset button and file callbacks
│   ├── beauty-properties-internal.h # shared status and property helpers
│   ├── beauty-timing.c      # deferred GPU timing for diagnostics
│   ├── beauty-custom-presets.c # lưu preset người dùng dạng JSON
│   ├── beauty-custom-presets.h
│   ├── beauty-presets.c     # preset khởi đầu có sẵn
│   ├── beauty-presets.h
│   ├── beauty-settings.h    # tên setting obs_data dùng chung
│   ├── face-detect.cpp      # Face Assist: worker thread + libfacedetection wrapper
│   ├── face-detect.h
│   ├── face-region.c        # heuristic face-box estimation (CPU, tiny grid)
│   ├── face-region.h
│   ├── third_party/
│   │   └── libfacedetection/ # model nhúng, BSD-3-Clause
│   └── plugin-main.c        # module entry point
├── data/
│   ├── beauty_filter.effect # OBS effect: MaskPass / MaskAnalysis / DetectCopy / BlurBase / Draw*
│   └── locale/
│       ├── en-US.ini
│       └── vi-VN.ini
├── tests/
│   ├── load-test.c          # load + render + mask/face/light/HDR integration test
│   ├── render-matrix-test.c # 8 preset x 4 độ phân giải + golden 16F
│   ├── preset-test.c        # unit test preset có sẵn, tùy chỉnh, quản lý và xuất/nhập
│   ├── face-region-test.c   # unit test cho face detector
│   ├── face-detect-test.cpp # stress test worker Face Assist
│   ├── face-detect-tsan.sh  # chạy stress test dưới ThreadSanitizer
│   └── golden/
│       └── render-matrix.txt # golden image dạng lấy mẫu cho CI Linux
├── docs/
│   ├── ARCHITECTURE.md      # + ARCHITECTURE.en.md
│   ├── TUNING.md            # + TUNING.en.md
│   ├── TESTING.md           # + TESTING.en.md
│   └── COMPATIBILITY.md     # + COMPATIBILITY.en.md
├── installer/
│   └── obs-beauty-filter.iss # script Inno Setup cho bộ cài Windows
├── assets/
│   ├── brand/                # logo, icon, lockup, banner
│   └── demo/                 # ảnh/GIF demo, ảnh gốc CC0, credit
├── tools/
│   ├── brand/gen.py          # sinh lại bộ nhận diện
│   └── demo/                 # renderer offline + build-assets.sh
└── scripts/
    ├── build-linux.sh
    └── build-windows.ps1
```

## Yêu cầu hệ thống

| Thành phần | Yêu cầu |
|---|---|
| OBS Studio | 30.2 trở lên, bản 64-bit; layout plugin mới (OBS 33+) được khuyến nghị |
| Windows | Windows 10/11 x64, GPU hỗ trợ D3D11 |
| Linux | x86_64, driver OpenGL 3.3, X11 hoặc XWayland |
| macOS | macOS 13+ trên Apple Silicon (arm64), OBS Studio 33+; gói `.plugin` ký ad-hoc, **chưa notarize** và chưa kiểm thử runtime |
| Runtime | Không cần Python, .NET hay ONNX runtime; chỉ cần `libobs` của OBS. Face Assist dùng model nhúng sẵn, không tải file |
| Build từ source | CMake 3.28, trình biên dịch C99 + C++11, OBS SDK 30.2+ |

Ma trận đầy đủ theo từng phiên bản OBS và không gian màu: [docs/COMPATIBILITY.md](docs/COMPATIBILITY.md).

## Cài đặt

### Windows

#### Cách A — bộ cài `.exe` (khuyến nghị)

Tải `obs-beauty-filter-1.17.4-windows-x64-setup.exe` tại
**[GitHub Releases](https://github.com/minhvuong097/obs-beauty-filter/releases/latest)**
rồi chạy. Bộ cài sẽ:

1. Tự tìm bản cài OBS Studio 33+ qua registry Windows.
2. Yêu cầu đóng OBS nếu đang chạy để thay DLL an toàn.
3. Cài `obs-beauty-filter.dll` và thư mục `data\` vào
   `C:\ProgramData\obs-studio\plugins\obs-beauty-filter\` — đúng layout plugin
   bên thứ ba của OBS 33+ — đồng thời tạo mục **OBS Beauty Filter** trong
   **Apps & Features** kèm uninstaller.
4. Có tùy chọn mở OBS khi cài xong. Thêm **Beauty Filter** vào source qua
   **Filters** → dấu **+**.

Với **OBS portable**, bộ cài nhận diện file `portable_mode`, `portable_mode.txt`,
`obs_portable_mode` hoặc `obs_portable_mode.txt` và cài vào
`<thư-mục-OBS-portable>\plugins\obs-beauty-filter\`. Nếu không tự nhận diện
được, chạy installer với `/OBSDIR=<thư-mục-OBS-portable>` hoặc chọn
`<thư-mục-OBS-portable>\plugins\obs-beauty-filter` ở trang chọn thư mục.

> Bộ cài `.exe` yêu cầu **OBS Studio 33 trở lên**. Trên OBS 32 trở xuống, bộ
> cài dừng lại và hướng dẫn dùng gói ZIP với layout legacy bên dưới. Plugin
> chưa được ký số nên Windows SmartScreen có thể hiện "Windows protected your
> PC" — chọn **More info** → **Run anyway** sau khi đối chiếu SHA-256 của bản
> tải với checksum trong release.

Gỡ cài đặt trong **Settings → Apps → Installed apps** (hoặc **Add or remove
programs**). Quá trình gỡ chỉ xóa file plugin, không đụng tới scene, profile
hay custom preset của OBS.

#### Cách B — gói ZIP build sẵn (cài thủ công)

- Windows x64: `obs-beauty-filter-1.17.4-windows-x64.zip`
- Mỗi release có kèm `SHA256SUMS.txt` để kiểm tra tệp tải về.

**OBS Studio 33+ — layout mới:**

1. Đóng OBS Studio.
2. Tạo thư mục:
   `C:\ProgramData\obs-studio\plugins\obs-beauty-filter\`
3. Copy `obs-beauty-filter.dll` vào thư mục đó.
4. Copy nguyên thư mục `data` vào:
   `C:\ProgramData\obs-studio\plugins\obs-beauty-filter\data\`
   Kết quả phải có:
   - `...\obs-beauty-filter\obs-beauty-filter.dll`
   - `...\obs-beauty-filter\data\beauty_filter.effect`
   - `...\obs-beauty-filter\data\locale\vi-VN.ini`
5. Mở OBS → chọn source camera → **Filters** → dấu **+** → **Beauty Filter**.

> `%ProgramData%` thường là thư mục ẩn. Với OBS portable, dùng
> `<thư-mục-OBS-portable>\plugins\obs-beauty-filter\` thay cho
> `C:\ProgramData\obs-studio\plugins\obs-beauty-filter\`.

**OBS 32 trở xuống — layout legacy:**

1. Copy `obs-beauty-filter.dll` vào:
   `C:\Program Files\obs-studio\obs-plugins\64bit\`
2. Copy nội dung thư mục `data` vào:
   `C:\Program Files\obs-studio\data\obs-plugins\obs-beauty-filter\`

> OBS 33 vẫn load layout legacy nhưng sẽ gắn nhãn **Legacy** trong Plugin
> Manager; OBS 34 sẽ ngừng load layout này. Vì vậy nên dùng layout mới ở trên.
>
> Nếu OBS 33 khởi động ở **Safe Mode**, plugin bên thứ ba sẽ không được load.
> Hãy thoát Safe Mode rồi mở lại OBS.

#### Cách C — build từ source (khuyến nghị khi phát triển)

**Build in-tree** (đơn giản nhất nếu đã build OBS từ source):

```powershell
# Copy thư mục này vào obs-studio/plugins/obs-beauty-filter
# Thêm dòng sau vào obs-studio/plugins/CMakeLists.txt:
#   add_core_module(obs-beauty-filter)
```

Sau đó build OBS như bình thường (CMake preset + Visual Studio 2026 hoặc
toolchain mà bản OBS 33 của bạn yêu cầu). Plugin và data sẽ được copy vào thư
mục build của OBS theo layout core-module của OBS. Cách này chỉ dành cho môi
trường phát triển: trên OBS 33, thư mục `core` chỉ dành cho plugin chính thức.
Bản phát hành cho người dùng nên build standalone để cài vào thư mục `plugins`.

**Build standalone** (cần OBS SDK/build tree có `libobsConfig.cmake`):

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 `
  -DCMAKE_PREFIX_PATH="C:\obs-studio\build_x64;C:\obs-deps\x64"
cmake --build build --config RelWithDebInfo
cmake --install build --config RelWithDebInfo `
  --prefix "$env:ProgramData\obs-studio\plugins"
```

Nếu dùng Visual Studio 2022, thay generator bằng
`"Visual Studio 17 2022"`. Với layout mới, `--prefix` phải trỏ tới **thư mục
plugins**, không phải thư mục cài OBS:

- OBS thường: `%ProgramData%\obs-studio\plugins`
- OBS portable: `<thư-mục-OBS-portable>\plugins`

Muốn đóng gói theo layout cũ cho OBS 32 trở xuống, thêm
`-DBEAUTY_OBS33_PLUGIN_LAYOUT=OFF` và dùng prefix `C:\Program Files\obs-studio`.

Hoặc dùng script:

```powershell
# Build + cài vào layout OBS 33+
.\scripts\build-windows.ps1 -ObsBuild "C:\obs-studio\build_x64" `
  -ObsSdk "C:\obs-deps\x64" `
  -InstallPrefix "$env:ProgramData\obs-studio\plugins"

# Build + tạo zip phân phối (root zip là thư mục obs-beauty-filter\)
.\scripts\build-windows.ps1 -ObsBuild "C:\obs-studio\build_x64" `
  -ObsSdk "C:\obs-deps\x64" -Package

# Layout legacy cho OBS 32 trở xuống
.\scripts\build-windows.ps1 -Layout legacy `
  -InstallPrefix "C:\Program Files\obs-studio"
```

> Script tự chọn generator Visual Studio 2026 khi cả CMake và VS 2026 đều có
> trên máy, ngược lại dùng Visual Studio 2022. File zip tạo trong `dist\`; giải
> nén vào đúng thư mục `plugins` ở trên (hoặc `...\plugins\` của bản portable).

Để tạo cả ZIP và bộ cài `.exe` trong một bước, cài
[Inno Setup 6](https://jrsoftware.org/isinfo.php) (script có thể tự cài qua
Chocolatey) rồi thêm `-Installer`:

```powershell
.\scripts\build-windows.ps1 -ObsBuild "C:\obs-studio\build_x64" `
  -ObsSdk "C:\obs-deps\x64" -Package -Installer
```

Cả hai file được ghi vào `dist\`. Quy tắc nhận diện OBS, portable mode và gỡ
cài đặt nằm trong `installer/obs-beauty-filter.iss`.

> Nếu chỉ có OBS đã cài mà không có OBS SDK/source, hãy dùng bộ cài hoặc gói
> ZIP ở Cách A/B. Muốn tự build thì cần OBS source (in-tree) hoặc OBS
> SDK/CMake package (standalone).

### Linux

Gói build sẵn: tải `obs-beauty-filter-linux-x86_64.tar.gz` từ GitHub Releases rồi
giải nén vào prefix của OBS (thường là `/usr`):

```bash
sudo tar -C /usr -xzf obs-beauty-filter-linux-x86_64.tar.gz
```

Hoặc build từ source:

```bash
sudo apt install cmake build-essential libobs-dev   # hoặc package tương đương
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build -j"$(nproc)"
sudo cmake --install build
```

- **Debian/Ubuntu:** thêm `-DCMAKE_INSTALL_LIBDIR="lib/$(dpkg-architecture -qDEB_HOST_MULTIARCH)"`
  để plugin vào đúng `/usr/lib/<triplet>/obs-plugins`.
- **Fedora/Arch:** kiểm tra thư mục `obs-plugins` của OBS và đặt `CMAKE_INSTALL_LIBDIR`
  tương ứng nếu cần.
- Không nên dùng prefix mặc định `/usr/local` trừ khi OBS của bạn có tìm kiếm đường dẫn đó.

Hoặc `./scripts/build-linux.sh` rồi `sudo cmake --install build` (mặc định prefix `/usr`;
đặt `INSTALL_LIBDIR=...` nếu dùng Debian/Ubuntu multiarch).

### macOS

Gói macOS là bản **arm64** cho Apple Silicon, yêu cầu macOS 13+ và OBS Studio 33+.
Tải `obs-beauty-filter-1.17.4-macos-arm64.zip` tại
**[GitHub Releases](https://github.com/minhvuong097/obs-beauty-filter/releases/latest)**,
đóng OBS rồi giải nén thẳng vào thư mục plugin của người dùng:

```bash
unzip obs-beauty-filter-1.17.4-macos-arm64.zip \
  -d "$HOME/Library/Application Support/obs-studio/plugins"
```

Sau khi giải nén, cây thư mục phải có dạng:

```text
~/Library/Application Support/obs-studio/plugins/obs-beauty-filter.plugin/
├── Contents/
│   ├── Info.plist
│   ├── MacOS/obs-beauty-filter
│   └── Resources/locale/
```

Gói được **ký ad-hoc, chưa notarize** vì dự án không có Apple Developer Program
trả phí, nên lần đầu Gatekeeper có thể chặn. Chọn một trong hai cách:

1. Mở **System Settings → Privacy & Security**, kéo xuống mục **Security**, bấm
   **Open Anyway** cho `obs-beauty-filter` rồi xác nhận.
2. Hoặc chạy một lần trong Terminal để bỏ cờ quarantine:

   ```bash
   xattr -dr com.apple.quarantine \
     "$HOME/Library/Application Support/obs-studio/plugins/obs-beauty-filter.plugin"
   ```

Khởi động lại OBS và thêm **Beauty Filter** vào source camera. Nếu tự build
trên macOS, chạy `bash .github/scripts/build-macos-ci.sh` để tạo đúng bundle và
ZIP (script tự tải OBS 33.0.3 + `obs-deps`), hoặc tự đóng gói theo layout
`.plugin`; xem [docs/TESTING.md](docs/TESTING.md).

## Sử dụng nhanh

1. Thêm **Beauty Filter** vào source camera (hoặc scene chứa camera).
2. Chọn **Preset khởi đầu** phù hợp camera (`Natural` cho webcam 1080p, `Cinema` cho 1440p/4K, `Studio` cho cận mặt), hoặc bắt đầu với preset mặc định:
   - **Amount** `0.35`
   - **Radius** `6`
   - **Detail preservation** `0.35`
   - **Skin detection** bật, **Skin sensitivity** `0.50`
   - **Face-aware zones** bật, **Temporal mask stability** `0.60`
   - **Rosy tint** `0.15`
   - **Độ tươi màu** `12`, **Sắc lệch** `0`, **Độ tương phản** `6`
   - **Cân bằng sáng tự động** `0.35`
   - **Teeth whitening / Eye brightening** `0` (bật khi cần)
   - **Cường độ tổng** `1.0` (hạ xuống để giảm toàn bộ hiệu ứng cho cảnh đó mà không đổi preset)
3. Khi đã vừa ý, nhập tên vào **Tên preset** và bấm **Lưu preset**; preset xuất hiện trong menu dưới dạng `Tùy chỉnh: <tên>`. **Đặt lại mặc định** đưa mọi thông số về Default, còn **Đặt lại nhóm** chỉ trả riêng nhóm đó về mặc định.
4. Bật **Show skin mask** để kiểm tra mask da. Nếu tường/gỗ màu da cũng trắng, giữ **Face-aware zones** bật và giảm **Skin sensitivity**. Nếu viền mask bị gắt, tăng **Độ mềm viền mask**; nếu mask lem sang tóc/nền, tăng **Độ tương phản mask**.
5. Bật **Show face zones** để kiểm tra khung mặt, hai mắt và miệng. Nếu khung sai, bật **Offline face assist** để lấy landmark thật; nếu vẫn sai (mặt bị che, quay đi), bật **Manual face box** rồi chỉnh `Face center X/Y`, `Face width/height`.
6. Tăng **Teeth whitening** `0.2–0.5` và **Eye brightening** `0.1–0.3`. Nếu vùng da quanh mắt/miệng bị sáng theo, giảm hai thông số này.
7. Bật **Split preview** để so sánh ảnh gốc với ảnh đã xử lý, chọn **Split layout** (trái/phải/trên/dưới) và kéo **Split position** để đặt vạch chia đúng chỗ cần xem; sau đó tắt. Nếu cần kiểm tra mask/face tracking, bấm **Cập nhật thống kê chỉnh** trong nhóm **Chẩn đoán**.
8. Nếu da bị bệt: tăng **Detail preservation**, giảm **Amount** hoặc **Radius**.
9. Nếu mask nhấp nháy khi đầu chuyển động: tăng **Temporal mask stability** (`0.6–0.75`). Nếu bị bóng mờ (ghosting), giảm xuống `0.3–0.5`.
10. Để mang look sang máy khác, dùng **Xuất preset** / **Nhập preset** trong nhóm **Tệp preset**. Để bật/tắt, chuyển preset hoặc so sánh nhanh khi đang phát, gán phím cho **Bật/tắt Beauty Filter**, **Preset kế tiếp**, **Preset trước** và **Giữ để so sánh** trong **Cài đặt → Phím tắt**.

## Thông số

| Thông số | Mặc định | Khoảng | Ý nghĩa |
|---|---:|---:|---|
| Amount | 0.35 | 0–1 | Mức làm mịn da |
| Radius (px @1080p) | 6 | 0–24 | Bán kính lấy mẫu, tự scale theo chiều cao frame |
| Detail preservation | 0.35 | 0–1 | Giữ lại texture/chi tiết da |
| Skin detection | On | On/Off | Chỉ xử lý vùng da |
| Skin sensitivity | 0.50 | 0–1 | Mở rộng/thu hẹp mask da |
| Độ mềm viền mask | 0 | 0–1 | Làm mềm phần chuyển tiếp của mask ở quai hàm/cổ |
| Độ tương phản mask | 0 | 0–1 | Siết viền mask trong khi vẫn phủ đủ vùng da |
| Show skin mask | Off | On/Off | Xem mask trắng/đen để tinh chỉnh |
| Brightness | 0 | -50..50 | Sáng da (theo mask) |
| Warmth | 0 | -50..50 | Ấm/ngả vàng da |
| Saturation | 0 | -50..50 | Bão hòa màu da |
| Độ tươi màu | 12 | -50..50 | Nâng màu nhạt toàn ảnh, bảo vệ da và vùng đã đậm |
| Sắc lệch | 0 | -50..50 | Xanh lá (âm) đến hồng tím (dương), giữ nguyên luma |
| Độ tương phản | 6 | -50..50 | Đường cong S ở không gian hiển thị; âm làm mềm |
| Rosy tint | 0.15 | 0–1 | Sắc hồng tự nhiên |
| Đều màu da | 0 | 0–1 | Làm phẳng mảng đỏ/loang màu bằng cách chỉ làm mịn chroma; giữ texture luma |
| Clarity | 0.10 | 0–1 | Làm nét vùng không phải da |
| Soft glow | 0.05 | 0–1 | Ánh sáng mềm |
| Cân bằng sáng tự động | 0.35 | 0–1 | Nâng/hạ phơi sáng theo độ sáng đo được; 0 = tắt, 1 = mạnh nhất |
| Face-aware zones | On | On/Off | Bật face prior + teeth/eye zones |
| Offline face assist | Off | On/Off | Model nhỏ chạy cục bộ để đặt mắt/miệng; không mạng, tự fallback |
| Temporal mask stability | 0.60 | 0–1 | Trộn mask với history; cao = ổn định hơn, ít nhấp nháy hơn |
| Teeth whitening | 0 | 0–1 | Làm trắng răng trong vùng miệng |
| Eye brightening | 0 | 0–1 | Làm sáng mắt trong vùng mắt |
| Giảm quầng mắt | 0 | 0–1 | Nâng và trung hòa bóng dưới mắt; cần bật face zones |
| Show face zones | Off | On/Off | Hiện face prior (xanh), mắt (xanh dương), quầng mắt (tím), miệng (vàng) |
| Manual face box | Off | On/Off | Dùng khung mặt thủ công thay vì auto |
| Face center X / Y | 0.50 / 0.45 | 0–1 | Tâm mặt, tọa độ chuẩn hóa |
| Face width / height | 0.32 / 0.42 | 0.05–1 | Kích thước **đầy đủ** của khung mặt, chuẩn hóa |
| Quality | Balanced | Fast/Balanced/High | Base 1/4, 1/3 hoặc 1/2 độ phân giải; High khuyến nghị cho 1440p/4K |
| Anti-banding | On | On/Off | Triangular dithering cho ngõ ra 8-bit |
| Split preview | Off | On/Off | Hiện ảnh gốc ở một bên vạch chia |
| Split layout | Left | Left/Right/Top/Bottom | Phía hiển thị ảnh gốc |
| Split position | 0.5 | 0.05–0.95 | Vị trí vạch chia, tính từ mép trái hoặc mép trên |
| Overall opacity | 1.0 | 0–1 | Trộn tổng với ảnh gốc |
| Cường độ tổng | 1.0 | 0–1 | Nhân cho toàn bộ hiệu ứng mà không đổi từng control; 0 = ảnh gốc |

Ghi chú: `Face width/height` là kích thước đầy đủ (full width/height), không phải bán kính. Ví dụ mặt chiếm 32% chiều rộng và 42% chiều cao khung hình.

Mỗi nhóm có nút **Đặt lại nhóm** để trả riêng nhóm đó về mặc định, không mất phần chỉnh còn lại. **Cường độ tổng** không nằm trong preset đã lưu: preset giữ nguyên "look", thanh này chỉ kéo nhanh toàn bộ hiệu ứng lên/xuống cho từng cảnh quay.

### Gợi ý theo tình huống

- **Webcam 1080p, đèn trong nhà**: Amount `0.35–0.5`, Radius `5–8`, Detail `0.3–0.5`, Clarity `0.05–0.15`.
- **Camera cao cấp 1440p/4K**: Quality `High`, Amount `0.20–0.35`, Radius `6–12`, Detail `0.45–0.65`, Clarity `0.05–0.10`, Skin sensitivity `0.45–0.55`. Base pass giữ chi tiết full-resolution nên da mịn nhưng không bệt.
- **Close-up / da có khuyết điểm**: Amount `0.55–0.7`, Radius `8–12`, Detail `0.25`, Quality `High`, Teeth `0.3–0.5`, Eyes `0.2–0.4`.
- **Nam giới / có râu**: Amount `0.2–0.3`, Detail `0.5–0.7`, Radius `4–6`, Clarity `0.1`; giảm Teeth/Eyes.
- **Da sẫm màu**: Sensitivity `0.6–0.75`, Amount `0.25–0.4`; luôn kiểm tra bằng **Show skin mask**.
- **Thiếu sáng / noise**: Beauty Filter không khử noise. Hãy thêm **Denoise** trước, rồi Amount `0.2–0.35`, Glow `0.1`.
- **4K / nhiều filter xếp chồng**: Quality `High` nếu GPU rời còn dư; nếu tụt frame chuyển `Balanced` (base 1/3) trước khi hạ `Fast`. Radius tự động scale theo độ phân giải.
- **Nguồn HDR (Rec.709 extended / scRGB / 16F)**: dùng cùng thông số; filter xử lý trong linear và giữ highlight. Kiểm tra lại Amount/Glow vì HDR có dải sáng rộng hơn.

Xem thêm [docs/TUNING.md](docs/TUNING.md).

## Kiến trúc kỹ thuật

```
Camera frame (SDR 8-bit / SDR 16F / Rec.709 extended / scRGB)
   │
   ▼
[Custom capture]
   │  gs_texrender_begin_with_color_space(output_space)
   ▼
Source texture
   │
   ├─► MaskPass (half-res RGBA8, ping-pong)
   │      ├─ YCbCr skin probability
   │      ├─ neighbourhood coherence (8 mẫu)
   │      ├─ gradient/texture guard
   │      ├─ temporal blend với history
   │      └─ face prior (ellipse mặt + cổ)
   │      Output: R = raw mask, G = stabilized mask
   │
   ├─► MaskAnalysis (64×N)  ──► CPU readback nhỏ, map ở frame sau (mỗi 6 frame)
   │                              └─► face-region.c: connected component
   │                                  + upper-band → face box
   │
   ├─► BlurBase (1/2–1/4 res, RGBA16F)
   │      └─ 25-tap Vogel disk bilateral → base tần số thấp
   │
   └─► DrawFast / DrawBalanced / DrawHigh
          ├─ frequency separation: base + detail tái tạo
          ├─ detail reconstruction + clarity
          ├─ complexion + glow (HDR-safe)
          ├─ teeth/eye zones (chỉ khi có face box)
          ├─ anti-banding dither
          ├─ opacity / split / previews
          └─ HDR scale restore
   │
   ▼
Output (giữ alpha, giữ giá trị > SDR white trên HDR)
```

- **Không còn một pass duy nhất**: mask pass chạy ở nửa resolution, analysis pass ở 64×N, base pass ở 1/2–1/4 resolution, main pass ở full resolution.
- **Frequency separation**: base pass làm mờ mảng da lớn ở độ phân giải thấp với 25 mẫu Vogel disk; pass cuối lấy lại chi tiết full-resolution, ưu tiên luma hơn chroma. Cách này giữ lỗ chân lông, giảm halo và tránh kernel quá thưa ở 1440p/4K.
- **Không readback full frame**: chỉ đọc grid 64×N (tối đa 64×64 RGBA = 16 KB) mỗi 6 frame, map ở frame kế tiếp để không chặn GPU, và chỉ khi cần face box hoặc đang bật **Cân bằng sáng tự động**. Khi bật **Face Assist**, thêm một bản copy tối đa 320 px cạnh dài mỗi 15 frame (~0,5 giây), cũng map ở frame sau và xử lý trên worker thread.
- **Ping-pong mask texture** cung cấp history cho temporal stabilisation mà không cấp phát mỗi frame.
- **Base texture RGBA16F** ngay cả với SDR để tránh lượng tử hoá linear 8-bit trong vùng tối trước khi encode sRGB.
- Bán kính được chuẩn hóa theo chiều cao frame (1080p là mốc), giúp cùng một bộ thông số cho kết quả tương đương ở 720p/1080p/4K.
- **HDR**: `GS_CS_709_EXTENDED` và `GS_CS_SRGB_16F` dùng `hdr_scale = 1.0`; `GS_CS_709_SCRGB` dùng `80 / obs_get_video_sdr_white_level()`. Frame được capture trực tiếp vào **output space** để OBS tự chuyển đổi/tonemap nguồn; shader quy đổi sample về linear tương đối SDR đúng một lần, không `saturate` output HDR và chia lại scale trước khi ghi ra.
- Chi tiết toán học và quyết định thiết kế: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Hiệu năng

Chi phí chính là fragment shader full-resolution, cộng thêm mask pass nửa resolution, base pass 1/2–1/4 resolution (25 mẫu) và readback nhỏ:

| Quality | Base | Ghi chú |
|---|---|---|
| Fast | 1/4 res | iGPU, 4K, hoặc nhiều filter xếp chồng |
| Balanced | 1/3 res | Mặc định cho 1080p60 |
| High | 1/2 res | Close-up, GPU rời, 1440p/4K — khuyến nghị cho camera cao cấp |

- `MaskPass` chạy ở nửa resolution với 8 mẫu coherence + 4 mẫu gradient; rẻ hơn nhiều so với full-res.
- `MaskAnalysis` chỉ chạy mỗi 6 frame khi face-aware auto hoặc cân bằng sáng tự động bật; bản copy sang staging surface được map ở frame sau nên không chặn pass render.
- `BlurBase` luôn rẻ hơn một bilateral full-res cùng bán kính vì chỉ chạy trên 1/4–1/16 số pixel.
- Tắt **Face-aware zones** nếu không dùng teeth/eye để bỏ mask pass khi `Skin detection` cũng tắt.
- **Đều màu da** thêm 12 mẫu texture mỗi pixel và chỉ chạy khi slider lớn hơn `0`; mọi preset có sẵn đều để 0 nên chi phí mặc định không đổi.
- **Giảm quầng mắt** dùng lại face/eye zones, không thêm pass. Nó chỉ hoạt động khi bật Face-aware zones và có face box hợp lệ.
- Nếu tụt frame: hạ Quality trước, sau đó giảm Radius, tắt Glow.

## Giới hạn đã biết

- **Face detection mặc định là heuristic**, không phải ML landmark/segmentation. Detector tìm component da lớn nhất và ước lượng mặt từ dải trên; có thể sai khi có nhiều người, mặt bị che, đội mũ, ánh sáng mạnh hoặc nền cùng màu da. Bật **Offline face assist** để dùng landmark thật, hoặc **Manual face box** khi detector vẫn sai. Chi tiết và số đo: [docs/FACE-ASSIST.md](docs/FACE-ASSIST.md), [docs/AI-FACE-SPIKE.md](docs/AI-FACE-SPIKE.md).
- **Face Assist chỉ bám một khuôn mặt** (điểm tin cậy cao nhất) và chỉ cho 5 landmark, không có contour mí mắt/môi hay head pose. Vùng mắt/miệng vẫn là ellipse đặt theo landmark.
- **Teeth/eye zones là ellipse ước lượng**, không bám theo landmark từng răng/mí mắt. Kết quả tốt nhất khi mặt nhìn thẳng, chiếm phần lớn khung hình.
- Skin mask vẫn dựa trên màu; coherence + face prior giảm nhưng không loại bỏ hoàn toàn gỗ/tường/quần áo màu da.
- **Vùng quầng mắt là ellipse ước lượng** theo vị trí mắt; với khuôn mặt khác thường, vùng này có thể chạm gò má. Hạ giá trị hoặc dùng khung mặt thủ công nếu gặp.
- **Đều màu da là low-pass chroma**, không phải tẩy sắc tố: nó làm phẳng vết loang, nhưng vết sẫm màu mạnh hoặc bóng đổ cứng vẫn cần ánh sáng/trang điểm.
- Không khử noise.
- HDR được xử lý nhưng không tone-map; filter giữ nguyên dải động của nguồn.
- Kết quả phụ thuộc tông da và điều kiện ánh sáng; nên test với nhiều tông da trước khi dùng cho production.
- Đường D3D11 trên Windows được CI build và chạy test mỗi commit, nhưng tổ hợp GPU/driver thực tế vẫn khác nhau; nên xác nhận render/HDR trên máy đích trước khi dùng production.

## Roadmap

1. Compute shader (D3D11/OpenGL) cho radius lớn ở 4K.
2. MediaPipe Face Landmarker cho contour mắt/miệng, blink và head pose (roadmap 2.x); xem số đo và khuyến nghị trong [docs/AI-FACE-SPIKE.md](docs/AI-FACE-SPIKE.md).
3. ~~Tự động chọn face box bằng landmark thay vì upper-band heuristic~~ — đã có trong 1.14.0 dưới dạng **Face Assist** tùy chọn.
4. ~~Chẩn đoán thời gian GPU tuỳ chọn, tránh kiểu đọc timer đồng bộ của `gs_timer`~~ — đã có dưới dạng **Đo thời gian GPU** với truy vấn hoãn 30 khung hình.

### Đang chờ dịch vụ miễn phí

- **Ký số Authenticode cho bộ cài Windows** — dự án đang chuẩn bị hồ sơ
  [SignPath Foundation](https://signpath.org/), nơi cấp chứng chỉ miễn phí cho
  dự án mã nguồn mở đủ điều kiện. Workflow đã nối sẵn và chỉ bật khi được
  duyệt; xem [docs/SIGNING.md](docs/SIGNING.md). Trong lúc chờ, mỗi bản phát
  hành vẫn có `SHA256SUMS.txt` và attestation.

### Không nằm trong kế hoạch (cần trả phí)

Dự án chỉ dùng dịch vụ miễn phí: GitHub Actions, runner Alpine/Windows/macOS và phát hành qua GitHub Releases. Các hạng mục sau cần trả phí nên **không** thực hiện:

- **Notarize cho macOS** — cần Apple Developer Program trả phí. Gói macOS arm64 vẫn được phát hành với chữ ký ad-hoc; Gatekeeper sẽ cảnh báo lần đầu và cần làm theo hướng dẫn cài đặt ở trên.
- **Suy luận ML trên cloud** — model ONNX/MediaPipe chạy cục bộ vẫn miễn phí và vẫn ở roadmap; dịch vụ trả tiền theo request thì không.

## Kiểm thử

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBEAUTY_BUILD_TESTS=ON
cmake --build build -j"$(nproc)"

# Unit test cho face detector, preset, chẩn đoán và render matrix
./build/beauty-face-region-test
./build/beauty-preset-test
./build/beauty-diagnostics-test
xvfb-run -a ./build/beauty-render-matrix-test \
  ./build/obs-beauty-filter.so \
  ./build/rundir/share/obs/obs-plugins/obs-beauty-filter

# Load + render + mask/face/light/HDR integration test
xvfb-run -a ./build/beauty-load-test \
  ./build/obs-beauty-filter.so \
  ./build/rundir/share/obs/obs-plugins/obs-beauty-filter \
  /usr/lib/obs-plugins/image-source.so \
  /usr/share/obs/obs-plugins/image-source

# Toàn bộ suite dưới ASan/UBSan (Clang trên musl/Alpine)
cmake -S . -B build-sanitize -DCMAKE_BUILD_TYPE=Debug \
  -DBEAUTY_BUILD_TESTS=ON -DBEAUTY_SANITIZE=address,undefined
cmake --build build-sanitize -j"$(nproc)"
```

Kỳ vọng các dòng cuối:

```text
OK: built-in and custom presets, lookup, apply, defaults and NULL handling verified
OK: diagnostics report layout, unknown fields and truncation verified
OK: render matrix verified 4 resolutions x 8 presets, opaque alpha, 16F range and finite output
OK: module loaded, filter created, effect compiled, filter rendered, mask/opacity/face zones/texture/even tone/under-eye/light balance/master intensity/split compare/HDR verified
```

Test integration kiểm tra: filter mặc định, skin mask, opacity 0, **cường độ tổng** (`0` trả lại ảnh gốc, `1` xử lý thật), **split position** (vạch chia dời khỏi 0.5), teeth/eye zones (có mặt thủ công), zone preview, **frequency separation trên pattern da có texture** (contrast giảm khi Detail thấp và quay lại khi Detail cao), **cân bằng sáng tự động** (khung sáng bị hạ xuống sau readback tick), HDR Rec.709 extended và scRGB (giữ giá trị > 1, thực sự được xử lý và không bị scale hai lần), và các control preset/lưu/xóa/reset có tồn tại. Render matrix chạy cả 8 preset ở 360p, 720p, 1080p và 1440p (4K tùy chọn), kiểm tra alpha đục, ngõ ra 16F hữu hạn và so golden image dạng lấy mẫu trên Linux. Không được có lỗi shader trong log. Xem [docs/TESTING.md](docs/TESTING.md) cho test matrix đầy đủ và hướng dẫn benchmark i5-1235U.

> **Trạng thái kiểm thử:** GitHub Actions build và chạy test tự động trên ba nền tảng. Linux (Alpine 3.21, OBS 30.2.3, OpenGL/Mesa llvmpipe) chạy đầy đủ `beauty-face-region-test`, `beauty-preset-test`, `beauty-render-matrix-test` (kèm golden image) và `beauty-load-test` (render, mask, texture, HDR), sau đó lặp lại dưới ASan/UBSan. Windows x64 build trực tiếp với source OBS 33.0.3 + `obs-deps`, chạy cùng bộ test trên đường D3D11 thật (render matrix invariant, load module + compile effect), rồi đóng gói theo layout plugin mới, tạo bộ cài `.exe` và chạy smoke test cài/gỡ silent. macOS arm64 build libobs 33.0.3 từ source với `obs-deps`, biên dịch plugin với `-Werror` trên `macos-26`, chạy `beauty-face-region-test`, `beauty-preset-test` và `beauty-diagnostics-test`, rồi đóng gói `.plugin` theo layout OBS 33, ký ad-hoc và tạo ZIP. Job này chưa dựng graphics module nên không chạy render, và gói tải về **chưa notarize** nên Gatekeeper sẽ cảnh báo lần đầu. Vẫn nên xác nhận render/HDR thủ công trong OBS trên phần cứng thật; xem [docs/TESTING.md](docs/TESTING.md) và [ma trận tương thích](docs/COMPATIBILITY.md).

## Changelog và tương thích

Xem [CHANGELOG.md](CHANGELOG.md) cho ghi chú phát hành và
[docs/COMPATIBILITY.md](docs/COMPATIBILITY.md) cho ma trận OBS, nền tảng và
không gian màu đã kiểm thử.

## Bộ nhận diện

Logo hoa khẩu độ sáu cánh và tên đầy đủ "OBS Beauty Filter" trên một dòng nằm
trong [`assets/brand`](assets/brand), kèm hướng dẫn dùng ngắn
([`assets/brand/README.md`](assets/brand/README.md)) về màu, tỉ lệ, khoảng trống,
kích thước tối thiểu và các biến thể mono/sáng/tối. Bộ nhận diện **không** thuộc
GPL — đọc hướng dẫn trước khi dùng lại.

## Code signing policy

Free code signing provided by [SignPath.io](https://about.signpath.io), certificate by [SignPath Foundation](https://signpath.org).

- Committers and reviewers: [@minhvuong097](https://github.com/minhvuong097)
- Approvers: [@minhvuong097](https://github.com/minhvuong097)

Mọi thay đổi từ bên ngoài đều đi qua pull request và được review trước khi
merge; mỗi yêu cầu ký cần approver duyệt thủ công. Quyền truy cập repository và
SignPath yêu cầu MFA.

**Privacy:** chương trình này không truyền thông tin nào sang hệ thống khác trừ
khi người dùng hoặc người cài đặt yêu cầu rõ ràng. Báo cáo chẩn đoán được tạo
cục bộ, không được tải lên, và plugin không mở kết nối mạng.

Trạng thái ký hiện tại và cách xác minh nằm trong
[docs/SIGNING.md](docs/SIGNING.md).

## Giấy phép

GPL-2.0-or-later. Xem [LICENSE](LICENSE).

Đây là project độc lập, không thuộc OBS Project. OBS Studio là phần mềm của OBS Project và các contributor.
