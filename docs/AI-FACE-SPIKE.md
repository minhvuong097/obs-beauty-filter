# Spike: nhận diện khuôn mặt bằng AI chạy cục bộ

**Tiếng Việt | [English](AI-FACE-SPIKE.en.md)**

> **Trạng thái:** spike khảo sát. Phương án **A (libfacedetection)** đã được
> triển khai từ **1.14.0** dưới dạng **Face Assist** tùy chọn; xem
> [FACE-ASSIST.md](FACE-ASSIST.md). Tài liệu này giữ nguyên số đo và so sánh
> ban đầu để làm căn cứ thiết kế, không thay đổi hành vi mặc định của plugin.
>
> Ngày đo: 2026-12-04. Mã nguồn benchmark và cách tái lập nằm trong
> [`tools/face-spike/`](../tools/face-spike/README.md).

## 1. Vấn đề

Các giới hạn trong [README](../README.md#giới-hạn-đã-biết) đều xuất phát từ một
điểm: face box được ước lượng từ **component da lớn nhất**, không có landmark.
Hệ quả là face box, vùng mắt, vùng răng và vùng quầng mắt đều là hình ellipse
suy ra từ tỉ lệ của box. Cách này nhanh, không phụ thuộc model, nhưng sai khi:

- nền/gỗ/tường/quần áo cùng màu da;
- mặt bị che một phần, đội mũ, đeo kính, nghiêng hoặc quay đi;
- nhiều người trong khung;
- da sẫm màu hoặc ánh sáng mạnh làm mask da co lại.

Spike này khảo sát việc thêm một detector khuôn mặt nhẹ, chạy **hoàn toàn cục
bộ** (không mạng, không telemetry), để lấy face box và 5 landmark (2 mắt, mũi,
2 khóe miệng) ổn định hơn. Đây là mức thấp nhất có thể cải thiện đáng kể mà
không phải viết lại toàn bộ pipeline.

## 2. Ba ứng viên

| | A. libfacedetection | B. YuNet + runtime | C. MediaPipe Face Landmarker |
|---|---|---|---|
| Đầu ra | box + 5 landmark | box + 5 landmark | 478 landmark + iris + blendshape |
| Model | nhúng trong mã nguồn (435 KB) | ONNX 227 KB | `.task` 3.6 MB (4 model) |
| Runtime | không cần, C++ thuần | cần ONNX Runtime/ncnn/OpenCV DNN | cần TFLite/MediaPipe Tasks |
| Giấy phép | BSD-3-Clause | model MIT, runtime MIT/BSD/Apache | Apache-2.0 |
| Build Windows/Linux/macOS | dễ (CMake, chỉ thêm C++) | trung bình (pin runtime, model) | khó (cross-compile MediaPipe) |
| Đo trong spike | có | có (qua OpenCV DNN) | không (xem mục 4.4) |

Điểm quan trọng: **A và B cho cùng một lượng thông tin** (box + 5 landmark).
B chỉ hơn nếu dùng thêm runtime tối ưu, nhưng vẫn không có contour mắt/miệng.
C mới thật sự vượt trội về chất lượng, đổi lại là runtime và độ phức tạp lớn
hơn nhiều.

## 3. Cách đo

- Máy: VM Alpine Linux 3.21, **aarch64**, 8 vCPU, không GPU. Đây là máy yếu
  hơn desktop phổ thông, nên số tuyệt đối là **cận trên thận trọng** cho
  Windows/Linux x86; dùng để so sánh tương đối A với B.
- Biên dịch: GCC 14.2 `-O3`, libfacedetection bật NEON; OpenCV 4.10 DNN cho
  YuNet.
- Ảnh: ba ảnh có sẵn trong `assets/demo/` (1 mặt, 2 mặt, 2 mặt close-up),
  resize về chiều rộng 320/256/160 bằng `INTER_AREA` trước khi đo, đúng bằng
  kích thước plugin sẽ dùng.
- Mỗi cấu hình chạy 5 vòng warm-up + 20–30 vòng tính giờ, lấy trung bình.
- libfacedetection đo với **1 thread**: OpenMP nhiều thread còn **chậm hơn**
  ở ảnh nhỏ (35 ms → 85 ms khi tăng 1 → 4 thread) vì chi phí đồng bộ lớn hơn
  việc tính. Đây là bài học tích hợp, không phải lỗi đo.

## 4. Kết quả

### 4.1 Tốc độ (ms/khung, 1 thread)

| Chiều rộng | libfacedetection | YuNet + OpenCV DNN |
|---|---:|---:|
| 320 px | 26–53 | 33–47 |
| 256 px | 18–36 | 25–28 |
| 160 px | 10 | 11–14 |

Số dao động vì VM chia sẻ CPU; xu hướng rõ ràng: hai lựa chọn tương đương,
libfacedetection nhỉnh hơn ở ảnh nhỏ và không cần runtime.

Tham chiếu chính thức của libfacedetection trên Intel i7-7820X (AVX2, 1 thread):
**13,1 ms** ở 320×240 và **3,6 ms** ở 160×120. Trên desktop thật, chạy mỗi 0,5 s
gần như không đáng kể.

### 4.2 Chất lượng trên ảnh mẫu

Hai detector độc lập cho box và landmark **lệch nhau 1–2 px** trên cùng ảnh,
kể cả ảnh 2 mặt và close-up:

| Ảnh | libfacedetection | YuNet |
|---|---|---|
| `source-photo.jpg` | 1 mặt, score 92 | 1 mặt, score 0,92 |
| `before-after.jpg` | 2 mặt thật (84, 84) + 1 false positive (22) | 2 mặt (0,85, 0,84) |
| `skin-detail.png` | 2 mặt (90, 90) | 2 mặt (0,91, 0,90) |

False positive của libfacedetection có score rất thấp (22–40) và bị loại sạch
với ngưỡng **score ≥ 60**. Không thấy bỏ sót mặt thật nào trong 5 mặt của bộ
ảnh mẫu.

Độ chính xác công bố trên WIDER Face cũng tương đương:

| Model | Easy AP | Medium AP | Hard AP |
|---|---:|---:|---:|
| libfacedetection | 0,887 | 0,871 | 0,768 |
| YuNet | 0,884 | 0,866 | 0,750 |

Bộ ảnh mẫu chỉ có 5 mặt nên **không đủ** để kết luận thay cho WIDER; đây là
kiểm tra "có chạy đúng và khớp nhau", không phải benchmark độ chính xác.

### 4.3 Kích thước và phụ thuộc

| | A. libfacedetection | B. YuNet + ncnn | C. MediaPipe |
|---|---|---|---|
| Thêm vào gói | ~300 KB (static lib) | ~227 KB model + 1–2 MB runtime | ~3,6 MB model + vài MB runtime |
| File model rời | không | có | có |
| Thư viện C++ | có (libstdc++/libc++) | có | có |
| Build hiện tại (C) | thêm C++ vào CMake | thêm C++ + runtime | thêm C++ + MediaPipe |

### 4.4 Vì sao không đo MediaPipe tại đây

Máy đo là Alpine/musl aarch64; wheel `mediapipe` và `onnxruntime` không có bản
cho nền tảng này. Cố cài sẽ phải tự build TFLite/MediaPipe từ source, tốn thời
gian và không phản ánh đường build Windows/macOS thật. Vì vậy C được đánh giá
bằng tài liệu chính thức và kích thước model thực tế, **không** có số FPS đo
tại chỗ. Nếu chọn C, bước tiếp theo bắt buộc là spike trên Windows + macOS.

## 5. Nếu tích hợp A vào plugin

### 5.1 Luồng đề xuất

```
source texture
   └─(1) downscale 256 px, copy sang stagesurface      [GPU, mỗi ~30 frame]
          └─(2) map async, copy RGBA → BGR             [CPU, ~0,2 ms]
                 └─(3) worker thread: facedetect_cnn   [CPU, 3–13 ms desktop]
                        └─(4) box + 5 landmark, ngưỡng score ≥ 60
                               └─(5) làm mượt 0,35 + giữ 5 update
                                      └─(6) face/eye/mouth uniforms
```

- **Không chạy trên render thread.** Worker riêng, double-buffer; render thread
  chỉ đọc kết quả mới nhất. Nếu worker chưa xong, dùng kết quả cũ (đã có cơ chế
  `FACE_HOLD_UPDATES`).
- **Chu kỳ 0,5 s** đủ cho khuôn mặt người ngồi livestream; không cần mỗi frame.
- **Fallback:** không có mặt, score thấp, hoặc detector lỗi → dùng heuristic da
  hiện tại. Không được để filter mất face box hoàn toàn.
- **Chọn mặt:** ưu tiên score × diện tích, sau đó ưu tiên gần tâm; giữ mặt đang
  track nếu vẫn còn trong khung để tránh nhảy giữa hai người.
- **Landmark mới:** tâm mắt trái/phải, tâm miệng, nửa chiều rộng miệng. Dùng
  để đặt vùng quầng mắt và vùng răng thay cho tỉ lệ cố định của box. Không cần
  đổi cấu trúc shader nhiều, chỉ thêm uniform và nhánh.
- **Độ xoay:** 5 landmark đủ để ước lượng góc nghiêng đầu; có thể thêm xoay
  ellipse ở giai đoạn sau, nhưng nên tách khỏi spike này.

### 5.2 Thay đổi gói / build

- Thêm `src/third_party/libfacedetection/` (giữ nguyên LICENSE BSD-3) và một
  wrapper C nhỏ. Plugin hiện là C; CMake phải bật C++11 cho thư mục này.
- Linux: link tĩnh `libstdc++`/`libgcc` để tarball vẫn chạy trên distro khác.
- Windows: MSVC cùng runtime với OBS; macOS: libc++ hệ thống.
- Không thêm file model rời, không đọc/ghi mạng, không telemetry.

### 5.3 Cấu hình và UX

- Thêm toggle **Face Assist (offline)** dưới nhóm Face-aware, mặc định **tắt**
  để không đổi kết quả của scene đã lưu và không phá golden test.
- Tooltip ghi rõ: chạy CPU cục bộ, ~1–2% CPU, không gửi dữ liệu đi đâu.
- Diagnostics hiển thị nguồn face box: `Face: AI (0.92)` hoặc `Face: heuristic`.
- Khi tắt, toàn bộ pipeline giống hệt hiện tại.

### 5.4 Kiểm thử cần có

1. Fixture raw 256×171 (một mặt) → box/landmark trong dung sai ±3 px.
2. Ảnh không có mặt → không trả box, fallback heuristic.
3. Score thấp/false positive → bị loại.
4. Tắt assist → golden matrix không đổi từng byte.
5. Bật assist → uniform mắt/miệng khác 0 và nằm trong face box.
6. Create/destroy 100 lần → không rò thread, không treo khi OBS thoát.
7. Chạy dưới ASan/UBSan và TSan cho phần worker.

## 6. Chi phí và rủi ro

| Hạng mục | A (libfacedetection) | C (MediaPipe) |
|---|---|---|
| Công sức tích hợp | 1–2 ngày | 1–2 tuần |
| Tăng kích thước gói | ~0,3 MB | 5–10 MB |
| Rủi ro build đa nền tảng | thấp | cao |
| Chất lượng face box | tốt | rất tốt |
| Contour mắt/miệng/răng | không | có |
| Blendshape (nhắm mắt, mở miệng) | không | có |
| Thay đổi tuyên bố sản phẩm | có (không còn "no AI model") | có |
| Rủi ro hiệu năng | thấp (chạy 2 lần/giây) | trung bình–cao |

Rủi ro chung:

- **Tuyên bố "GPU-only / no AI" phải sửa.** Đề xuất câu mới: "Xử lý ảnh
  GPU-only; face assist tùy chọn chạy CPU cục bộ, không mạng." Nếu giữ tuyên bố
  cũ tuyệt đối thì không nên tích hợp.
- **CNN khác nhau giữa SIMD** (NEON/AVX2) có thể lệch 1–2 px; test phải dùng
  dung sai, không so pixel tuyệt đối.
- **CPU yếu** (laptop cũ) có thể thấy spike 5–15 ms mỗi 0,5 s; worker thread
  và chu kỳ thích nghi xử lý được, nhưng phải đo trên máy thật.
- **Thread teardown** trong OBS dễ gây treo nếu không join đúng lúc; cần test
  create/destroy nhiều lần.

## 7. Kết luận

- **B (YuNet + runtime) không đáng:** cho cùng box + 5 landmark như A nhưng
  thêm model rời và runtime. Chỉ hơn nếu tương lai muốn thay bằng model khác
  mà không đổi wrapper.
- **A là bước "pro" rẻ nhất:** giảm mạnh lỗi face box/mắt/miệng, thêm ~300 KB,
  không runtime, không mạng, build ba nền tảng vẫn đơn giản. Vẫn **không** xóa
  hết giới hạn: không có contour mí mắt/răng, không segmentation da.
- **C mới là "không còn giới hạn" gần nhất:** 478 landmark + blendshape cho
  vùng mắt/miệng chính xác, nhưng đổi lại gói lớn hơn nhiều lần và rủi ro
  cross-compile. Chỉ nên làm nếu ưu tiên chất lượng tuyệt đối hơn đơn giản.

**Khuyến nghị:** làm **A** ở phiên bản kế tiếp (1.14.0) dưới dạng tùy chọn
"Face Assist", mặc định tắt; giữ C trong roadmap cho bản 2.x nếu người dùng
thật sự cần contour. Không làm B.

## 8. Quyết định

Phương án **2 (làm A)** đã được chọn: Face Assist phát hành trong **1.14.0**,
mặc định tắt, kèm test và tài liệu. Các lựa chọn dưới đây được giữ lại để tham
khảo:

1. **Giữ nguyên** tuyên bố "no AI model" → không tích hợp, đóng spike.
2. **Làm A** → triển khai Face Assist theo mục 5.
3. **Làm C** → cần spike riêng trên Windows/macOS trước, thời gian dài hơn.

Tài liệu này chỉ ghi lại khảo sát và lý do thiết kế; nó không tạo tag hay
release.

## 9. Tái lập

```bash
# Linux/Alpine: cài OpenCV dev + toolchain
apk add build-base cmake opencv-dev

# Chạy script tải đúng phiên bản, kiểm SHA-256, build và đo
sh tools/face-spike/run-linux.sh assets/demo/source-photo.jpg 256

# Hoặc tự build hai benchmark
g++ -O2 -fopenmp -D_ENABLE_NEON -Ilibfacedetection/src -Ilibfacedetection/build \
    tools/face-spike/bench-fdt.cpp libfacedetection/build/libfacedetection.a \
    $(pkg-config --cflags --libs opencv4) -o bench-fdt
g++ -O2 tools/face-spike/bench-yunet.cpp \
    $(pkg-config --cflags --libs opencv4) -o bench-yunet
```

SHA-256 của các file dùng trong spike:

| File | SHA-256 |
|---|---|
| `yunet.onnx` (2023mar) | `8f2383e4dd3cfbb4553ea8718107fc0423210dc964f9f4280604804ed2552fa4` |
| `face_landmarker.task` | `64184e229b263107bc2b804c6625db1341ff2bb731874b0bcc2fe6544e0bc9ff` |
| `blaze_face_short_range.tflite` | `b4578f35940bf5a1a655214a1cce5cab13eba73c1297cd78e1a04c2380b0152f` |
| libfacedetection `master` @ `acf7b2541219` | tải từ GitHub, xem script |
