# Face Assist: nhận diện khuôn mặt ngoại tuyến

**Tiếng Việt | [English](FACE-ASSIST.en.md)**

> **Trạng thái:** có trong plugin từ **1.14.0**, mặc định **tắt**. Đây là tính
> năng tùy chọn, không thay thế pipeline GPU và không gửi dữ liệu ra ngoài.

## 1. Face Assist là gì

Face Assist chạy một mô hình nhận diện khuôn mặt nhỏ ngay trên máy để lấy:

- khung mặt;
- tâm hai mắt;
- tâm và độ rộng miệng.

Các thông tin này thay cho ellipse ước lượng từ khung mặt khi bật **Face-aware
zones**. Kết quả là vùng mắt, vùng miệng và vùng quầng mắt bám đúng người hơn,
đặc biệt khi mặt không nằm chính giữa hoặc hơi nghiêng.

Khi tắt Face Assist, plugin giữ nguyên cách cũ: ước lượng khung mặt từ skin
mask. Nếu Face Assist không thấy mặt trong một số khung hình, nó cũng tự quay
về cách cũ thay vì tắt hiệu ứng.

## 2. Cách bật

1. Mở thuộc tính filter **Beauty Filter**.
2. Trong nhóm **Face & eyes**, bật **Face-aware zones**.
3. Bật **Offline face assist**.
4. Bật **Show face zones** để kiểm tra khung mặt, hai mắt và miệng.

Face Assist không hoạt động khi **Manual face box** đang bật, vì khung thủ công
luôn được ưu tiên.

## 3. Ngoại tuyến và quyền riêng tư

- Mô hình và trọng số được **nhúng trong thư viện**, không tải file, không mở
  kết nối mạng và không gửi telemetry.
- Ảnh chỉ được đọc từ GPU về CPU ở độ phân giải nhỏ (tối đa **320 px cạnh
  dài**), chuyển thành BGR trong bộ nhớ rồi đưa sang worker thread riêng.
- Không ghi frame, landmark hay log ảnh ra đĩa. Báo cáo chẩn đoán chỉ chứa
  thông tin phiên bản, GPU, chế độ video và thư mục log như trước.
- Bộ đệm kết quả chỉ nằm trong RAM của tiến trình OBS và bị giải phóng khi
  filter bị xóa.

## 4. Chi phí và hiệu năng

| Hạng mục | Giá trị |
|---|---|
| Thư viện tĩnh thêm vào gói | khoảng **300 KB** (trọng số nhúng sẵn) |
| Runtime ngoài | **không** |
| Giấy phép | BSD-3-Clause (xem `src/third_party/libfacedetection/LICENSE`) |
| Tần suất | khoảng **2 lần/giây**, không chặn render |
| Đo trên VM Alpine aarch64, 1 thread | 26–53 ms ở 320 px; ~10 ms ở 160 px |
| Số liệu công bố trên desktop x86 AVX2 | 3,6–13 ms |

Plugin chọn kernel SIMD theo kiến trúc lúc build:

- ARM64/aarch64: NEON;
- x86/x86_64: AVX2, đồng thời **kiểm tra CPU lúc chạy**. CPU cũ không có AVX2
  sẽ tự dùng lại heuristic, không bị crash.

Inference chạy trên worker thread riêng. Render thread chỉ chép một khung nhỏ
và đọc kết quả mới nhất; nếu inference chưa xong thì khung đó bị bỏ qua.

## 5. Giới hạn

- Chỉ bám **một khuôn mặt** mỗi lúc: khuôn mặt có điểm tin cậy cao nhất. Khi có
  nhiều người trong khung, chỉ một người được bám; các khuôn mặt khác không được
  xử lý riêng.
- Đầu ra là **5 landmark** (2 mắt, mũi, 2 khóe miệng), không có contour mí mắt,
  contour môi hay tư thế đầu. Vùng mắt/miệng vẫn là ellipse nhưng đặt đúng tâm
  và đúng tỉ lệ hơn.
- Skin mask vẫn dựa trên màu da. Face prior giảm nhận nhầm nền cùng màu da
  nhưng không loại bỏ hoàn toàn.
- Khuôn mặt quá nhỏ, bị che phần lớn hoặc quay hẳn đi có thể không vượt ngưỡng
  tin cậy. Khi đó plugin dùng lại heuristic; **Manual face box** vẫn là phương
  án chắc chắn nhất.

## 6. Vì sao tuyên bố "GPU-only" vẫn đúng

Pipeline làm đẹp (smooth, complexion, teeth/eye, HDR, split view) vẫn chạy
hoàn toàn trên GPU. Face Assist là một **bước tiền xử lý tùy chọn trên CPU**,
mặc định tắt, chỉ đọc một ảnh nhỏ và không tham gia vào việc tô màu từng pixel.
Plugin không dùng model AI để render và không cần runtime AI bên ngoài.

## 7. Tái lập phép đo

Số đo và mã benchmark nằm trong [`tools/face-spike/`](../tools/face-spike/README.md),
báo cáo đầy đủ ở [AI-FACE-SPIKE.md](AI-FACE-SPIKE.md). Tài liệu đó vẫn giữ
nguyên trạng thái khảo sát; Face Assist là kết quả triển khai của phương án A.
