# Hướng dẫn tinh chỉnh

**[English](TUNING.en.md) | Tiếng Việt**

## 1. Thứ tự thiết lập nên theo

1. **Ánh sáng và white balance trước.** Beauty filter không sửa được ánh sáng tím/xanh.
2. **Denoise trước Beauty** nếu webcam noise nhiều. Smoothing trên nền noise sẽ tạo vệt.
3. **Skin mask**: bật **Show skin mask**, chỉnh **Skin sensitivity** cho đến khi vùng da (mặt, cổ, tay) trắng gần như hoàn toàn, còn mắt/môi/tóc/nền đen. Sau đó tăng **Độ mềm viền mask** nếu viền gắt, hoặc **Độ tương phản mask** nếu mask lem sang tóc/nền.
4. **Face-aware zones**: bật vài giây, bật **Show face zones** để chắc face box, hai mắt và miệng nằm đúng. Nếu sai, dùng **Manual face box**.
5. **Amount + Radius**: tăng đến khi vừa ý, sau đó giảm 10–20%.
6. **Detail preservation**: tăng nếu da bệt; giảm nếu vẫn còn mụn/texture.
7. **Clarity**: tăng nhẹ để mắt/tóc nét.
8. **Complexion**: chỉnh sáng/ấm/hồng ở mức nhỏ.
9. **Màu sắc**: thêm **Độ tươi màu** (`10–20`) cho ảnh sống động mà da không bị cam, rồi tinh chỉnh **Độ tương phản** (`4–10`) cho look pro. **Sắc lệch** nên để gần 0 trừ khi white balance nguồn bị lệch.
10. **Đều màu da**: thêm 0.15–0.35 khi vẫn còn mảng đỏ/loang màu sau khi làm mịn; control chỉ dịch chroma nên lỗ chân lông vẫn còn.
11. **Cân bằng sáng tự động**: để 0.35 cho hầu hết cảnh, tăng khi phòng quá tối hoặc ngược sáng mạnh.
12. **Temporal mask stability**: tăng nếu mask nhấp nháy; giảm nếu thấy bóng mờ khi đầu quay nhanh.
13. **Giảm quầng mắt / Teeth / Eyes**: bật sau cùng, ở mức nhỏ, và kiểm tra bằng **Hiện vùng mặt** (quầng mắt màu tím).
14. **Cường độ tổng**: khi look đã vừa ý, dùng thanh này để hạ toàn bộ hiệu ứng cho một cảnh cụ thể mà không sửa preset (`1` = giữ nguyên preset, `0` = ảnh gốc).
15. **So sánh ảnh gốc** để kiểm tra: chọn **Split layout** (trái/phải/trên/dưới), kéo **Split position** nếu cần nhìn kỹ một vùng, rồi tắt trước khi lên sóng.
16. Trong nhóm **Chẩn đoán**, bấm **Cập nhật thống kê chỉnh** để xem vùng da đo được, trạng thái khóa mặt, gain cân bằng sáng và luma khung; dùng số liệu này để kiểm tra độ nhạy mask và face tracking.

## 2. Preset gợi ý

Bảng điều khiển bắt đầu bằng menu **Preset khởi đầu**. Chọn mục gần với camera và ánh sáng của bạn, sau đó tinh chỉnh các nút bên dưới. Chỉnh bất kỳ thông số sáng tạo nào sẽ đánh dấu lựa chọn là **Tùy chỉnh (giữ thông số hiện tại)**; các con số trong mục này là giá trị chính xác mà mỗi preset áp dụng.

**Mặc định** khôi phục thiết lập gốc của plugin (Amount 0.35, Radius 6, Detail 0.35, sensitivity 0.50, Vibrance 12, Tint 0, Contrast 6, Rosy 0.15, Clarity 0.10, Glow 0.05, cân bằng sáng 0.35, temporal 0.60, chất lượng Balanced, bật chống dải màu). Dùng preset này làm mốc sạch trước khi chọn preset theo camera.

Nếu chỉ một nhóm đi quá xa, **Đặt lại nhóm** ở cuối nhóm đó trả riêng nhóm về mặc định, giữ nguyên phần còn lại. **Đặt lại mặc định** vẫn là nút reset toàn bộ.

### Natural — webcam 1080p, đèn trong nhà

| Thông số | Giá trị |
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
| Đều màu da | 0 |
| Clarity | 0.10 |
| Glow | 0.05 |
| Face-aware zones | On |
| Temporal stability | 0.60 |
| Teeth / Eyes | 0 / 0 |
| Giảm quầng mắt | 0 |
| Quality | Balanced |

### Cinema — camera cao cấp 1440p/4K

| Thông số | Giá trị |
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
| Đều màu da | 0 |
| Clarity | 0.08 |
| Glow | 0.04 |
| Face-aware zones | On |
| Temporal stability | 0.65 |
| Teeth / Eyes | 0.20 / 0.12 |
| Giảm quầng mắt | 0 |
| Quality | High |
| Anti-banding | On |

Cảm biến cao cấp đã có nhiều texture, nên dùng Detail cao hơn và Amount thấp hơn preset webcam 1080p. Base 1/2 độ phân giải giữ lỗ chân lông, nếp nhăn nhỏ trong khi làm đều các mảng da lớn. Nếu GPU không đủ headroom, hạ Quality xuống `Balanced` thay vì giảm Detail.

### Studio — close-up, GPU rời

| Thông số | Giá trị |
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
| Đều màu da | 0 |
| Clarity | 0.12 |
| Glow | 0.10 |
| Face-aware zones | On |
| Temporal stability | 0.55 |
| Teeth / Eyes | 0.35 / 0.20 |
| Giảm quầng mắt | 0 |
| Quality | High |

### Soft — da khô, ánh sáng mềm

| Thông số | Giá trị |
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
| Đều màu da | 0 |
| Clarity | 0.08 |
| Glow | 0.18 |
| Face-aware zones | On |
| Temporal stability | 0.65 |
| Teeth / Eyes | 0.25 / 0.15 |
| Giảm quầng mắt | 0 |
| Quality | Balanced |

### Nam giới / có râu

| Thông số | Giá trị |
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
| Đều màu da | 0 |
| Clarity | 0.12 |
| Glow | 0 |
| Face-aware zones | On |
| Temporal stability | 0.50 |
| Teeth / Eyes | 0.20 / 0.10 |
| Giảm quầng mắt | 0 |
| Quality | Balanced |

### Da sẫm màu

| Thông số | Giá trị |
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
| Đều màu da | 0 |
| Clarity | 0.10 |
| Glow | 0.05 |
| Face-aware zones | On |
| Temporal stability | 0.60 |
| Teeth / Eyes | 0.30 / 0.15 |
| Giảm quầng mắt | 0 |
| Quality | Balanced |

Luôn kiểm tra **Show skin mask**: nếu vùng da tối không trắng, tăng Sensitivity; nếu tóc/nền cũng trắng, giảm.

### HDR — Rec.709 extended / scRGB

| Thông số | Giá trị |
|---|---:|
| Amount | 0.25–0.40 |
| Radius | 4–7 |
| Detail | 0.40–0.55 |
| Vibrance | 10 |
| Tint | 0 |
| Contrast | 4 |
| Glow | 0–0.05 |
| Đều màu da | 0 |
| Giảm quầng mắt | 0 |
| Face-aware zones | On |
| Temporal stability | 0.50–0.65 |
| Quality | High (hoặc Balanced nếu GPU yếu) |

HDR có dải sáng rộng hơn, nên Glow và Rosy dễ trông quá tay. Bắt đầu thấp hơn preset SDR, kiểm tra highlight (đèn, cửa sổ) để chắc không bị cháy. `GS_CS_SRGB_16F` dùng cùng đường xử lý với Rec.709 extended; scRGB được xử lý theo thang 80 nit.

### Lưu preset của riêng bạn

1. Tinh chỉnh filter cho khớp camera và ánh sáng.
2. Nhập tên vào **Tên preset**.
3. Bấm **Lưu preset**. Preset xuất hiện trong menu dưới
   dạng `Tùy chỉnh: <tên>` và được chọn ngay.
4. Muốn cập nhật, chọn preset, chỉnh thông số rồi bấm Lưu lần nữa. Tên không
   phân biệt hoa thường: lưu `My Look` đè lên `my look` sẽ thay thế mục cũ.
5. Sửa **Tên preset** thành tên mới rồi bấm **Đổi tên preset** để đổi tên
   preset đang chọn mà giữ nguyên thông số; **Nhân bản preset** tạo bản sao dưới
   tên đang nhập. **Sắp xếp preset** sắp lại toàn bộ danh sách theo tên, không
   phân biệt hoa thường.
6. Bấm **Xóa preset** để xóa preset đang chọn. Nếu preset đó đang
   dùng, lựa chọn quay về Tùy chỉnh.

Tên phải dài 1–64 ký tự, không rỗng, không chứa ký tự điều khiển và không được
trùng `custom` hoặc preset có sẵn (`Default`, `Natural`, `Cinema`, `Studio`,
`Soft`, `Beard`, `Dark skin`, `HDR`). Sau mỗi thao tác, filter hiện một dòng
trạng thái ngay dưới các nút.

Preset tùy chỉnh nằm trong `custom-presets.json` ở thư mục cấu hình module của
OBS (trên Windows:
`%APPDATA%\obs-studio\plugin_config\obs-beauty-filter\custom-presets.json`).
File dạng JSON dễ đọc và có thể backup; khóa nào thiếu sẽ fallback về preset
Default, riêng Vibrance, Tint và Contrast fallback về `0` với preset lưu trước
1.15.0 để giữ đúng look ban đầu.

**Đặt lại mặc định** khôi phục mọi thông số về preset Default, không
xóa preset tùy chỉnh.

### Chia sẻ preset và hotkey bật/tắt

Nhóm **Tệp preset** ngay dưới các nút preset có bốn mục:

1. **Tệp xuất** + **Xuất preset** ghi toàn bộ preset tùy chỉnh ra một tệp
   JSON. Mặc định tệp nằm trong thư mục cấu hình module OBS, nhưng bạn có thể
   chọn bất kỳ thư mục nào.
2. **Tệp nhập** + **Kiểm tra tệp nhập** đọc tệp và báo số mục hợp lệ, số tên
   đã tồn tại và số mục không hợp lệ mà không thay đổi preset nào. Dùng nút này
   trước khi nhập một tệp lạ.
3. **Nhập preset** gộp preset từ tệp JSON. Preset trùng tên (không phân biệt
   hoa thường) được thay thế; mục sai tên hoặc vượt quá 256 mục bị bỏ qua và
   dòng trạng thái cho biết số lượng.
4. Bật **Thay thế toàn bộ preset tùy chỉnh hiện có** trước khi nhập nếu muốn
   khôi phục đúng bản backup thay vì gộp. Nếu tệp không có mục hợp lệ nào,
   thao tác bị bỏ qua để không làm rỗng danh sách.

Tệp xuất dùng cùng schema với `custom-presets.json` (`version` + `presets`),
nên có thể backup hoặc trao đổi trực tiếp. Preset có sẵn không nằm trong tệp
xuất.

Để bật/tắt nhanh filter khi đang phát, mở **Cài đặt → Phím tắt** của OBS, tìm
mục **Beauty Filter** và gán phím cho **Bật/tắt Beauty Filter**. Phím này đổi
trạng thái hiển thị của filter giống biểu tượng con mắt trong danh sách filter,
nên trạng thái luôn đồng bộ với giao diện.

Cùng chỗ đó có **Preset kế tiếp** và **Preset trước**. Hai phím này đi theo
đúng thứ tự menu: 8 preset có sẵn trước, rồi preset tùy chỉnh, và quay vòng ở
hai đầu. Nếu đang ở trạng thái **Tùy chỉnh** (thông số sửa tay), **Preset kế
tiếp** bắt đầu từ preset đầu tiên còn **Preset trước** bắt đầu từ preset cuối
cùng.

**Giữ để so sánh** tạm tắt filter trong lúc giữ phím rồi khôi phục đúng trạng
thái trước đó khi nhả. Dùng phím này để kiểm tra nhanh da có bị bệt, mất
texture hoặc lệch màu so với ảnh gốc mà không phải mở bảng thuộc tính.

Nếu effect hoặc texture GPU không tạo được, trang thuộc tính hiện thông báo lỗi
màu đỏ và nguồn đi qua nguyên vẹn (không ra frame đen). Xem log OBS để biết lỗi
cấp phát hoặc shader cụ thể, rồi mở lại filter hoặc khởi động lại OBS.

### Cân bằng sáng tự động

**Cân bằng sáng tự động** nằm trong nhóm **Chi tiết & ánh sáng**. Mỗi 6 frame
filter đo độ sáng trên grid 64 px và chọn một trong hai cách tính:

- **Da chiếm 2–90% khung** — phơi sáng bám theo da:
  `0.85 × độ sáng da + 0.15 × độ sáng toàn khung`, target 0.30. Cửa sổ sáng phía
  sau không còn làm tối mặt, và da luôn đều màu.
- **Còn lại** (ít hoặc quá nhiều da) — dùng độ sáng toàn khung với target 0.18,
  nhờ vậy phòng tối không có chủ thể rõ vẫn được nâng sáng.

Gain bị kẹp trong 0.5–2.5×, sau đó làm mượt có thích nghi: sai lệch nhỏ đi từng
bước 0.25 để ảnh không "thở", sai lệch lớn (vừa bật/tắt đèn, bước vào phòng tối)
đi thêm 0.45 nên bám kịp trong vài frame. Khi nâng sáng, một shoulder mềm giữ
highlight SDR khỏi cháy; nguồn HDR không bị clip.

- `0` — tắt hoàn toàn, giữ nguyên phơi sáng nguồn.
- `0.35` — mặc định, xử lý vừa phải cho webcam trong nhà.
- `0.7–1.0` — cảnh rất tối hoặc ngược sáng mạnh; gain tối đa 2.5×.

Slider này độc lập với preset: đổi preset không ghi đè mức cân bằng sáng bạn đã
đặt. Nếu da bị bệt hoặc mất chi tiết vùng tối, hạ slider xuống trước khi tăng
**Độ sáng** trong nhóm **Sắc tố da**. Cần xem số đo thật thì chạy OBS với biến
môi trường `BEAUTY_DEBUG_LIGHT=1` (xem `docs/TESTING.md`).

## 3. Tinh chỉnh face zones

### Khi nào cần bật?

- Bật **Face-aware zones** nếu dùng **Teeth whitening**, **Eye brightening** hoặc **Giảm quầng mắt**.
- Face prior cũng giúp giảm tường/gỗ màu da bị nhận nhầm.
- Tắt nếu không dùng teeth/eye và muốn giảm chi phí GPU.

### Kiểm tra face box

1. Bật **Show face zones**.
2. Màu mong đợi:
   - **xanh lá**: face prior (vùng mặt + cổ),
   - **xanh dương**: hai ellipse mắt,
   - **tím**: hai ellipse quầng mắt,
   - **vàng**: ellipse miệng.
3. Nếu box lệch:
   - Bật **Manual face box**.
   - Chỉnh **Face center X/Y** để đưa tâm vào giữa mặt.
   - Chỉnh **Face width/height** cho vừa mặt. Đây là **kích thước đầy đủ**, không phải bán kính.
4. Tắt **Show face zones** sau khi chỉnh.

### Liều lượng khuyến nghị

- **Teeth whitening**: `0.2–0.5`. Trên `0.6` dễ làm môi/nướu bị nhạt màu.
- **Eye brightening**: `0.1–0.3`. Trên `0.4` dễ tạo mắt "trắng bệch" hoặc quầng sáng quanh mắt.
- **Giảm quầng mắt**: `0.2–0.4`. Trên `0.6`, mí dưới có thể bị bệt hoặc xám; hiệu ứng có trọng số theo độ tối nên quầng thâm đậm cần cao hơn bóng nhẹ.
- **Temporal stability**: `0.4–0.7` là vùng an toàn. Trên `0.8` có thể thấy bóng mờ khi đầu quay nhanh; dưới `0.3` mask dễ nhấp nháy.
- Nếu da quanh mắt/miệng cũng sáng lên: giảm Teeth/Eyes trước, sau đó thu nhỏ face box.

## 4. Xử lý sự cố

| Hiện tượng | Nguyên nhân thường gặp | Cách sửa |
|---|---|---|
| Da bị bệt, mất texture | Amount/Radius quá cao, Detail quá thấp | Giảm Amount, giảm Radius, tăng Detail |
| Mắt/tóc mờ | Clarity thấp, Radius cao | Tăng Clarity, giảm Radius |
| Nền gỗ/tường cam bị mịn | Mask bắt nhầm màu da | Bật Show skin mask; giảm Sensitivity; bật Face-aware zones; dùng Manual face box nếu cần |
| Môi bị nhạt/mờ | Mask phủ môi | Giảm Sensitivity; giảm Amount; thêm Clarity |
| Da ngả đỏ/hồng quá | Rosy/Warmth cao | Giảm Rosy, Warmth |
| Da ngả vàng/xanh | White balance nguồn sai | Sửa white balance trước; dùng Warmth nhẹ |
| Nhấp nháy vùng da khi chuyển động | Temporal thấp hoặc mask per-pixel thay đổi | Tăng Temporal stability (0.6–0.75); giảm Amount; tăng Detail |
| Bóng mờ/ghosting khi quay đầu | Temporal quá cao | Giảm Temporal stability (0.3–0.5) |
| Teeth không có tác dụng | Chưa có face box, răng tối/ám màu, hoặc zone sai | Bật Face-aware zones; bật Show face zones; dùng Manual face box; tăng Teeth vừa phải |
| Teeth làm trắng cả môi | Zone miệng quá lớn hoặc Teeth quá cao | Thu nhỏ Face height/width; giảm Teeth |
| Eye brightening làm sáng cả da | Zone mắt quá lớn hoặc Eyes quá cao | Giảm Eyes; thu nhỏ Face width/height; kiểm tra zone preview |
| Quầng mắt bị bệt/xám | Giảm quầng mắt quá cao, hoặc vùng vốn đã trung tính | Hạ giá trị Giảm quầng mắt; xem preview tím; quầng thâm đậm dùng 0.2–0.4 |
| Quầng thâm không đổi | Chưa bật face zones, box sai, hoặc Giảm quầng mắt gần 0 | Bật Face-aware zones; chỉnh box; tăng giá trị Giảm quầng mắt |
| Vẫn còn mảng đỏ/loang | Đều màu da quá thấp | Tăng Đều màu da 0.15–0.35; giữ Detail đủ cao để còn lỗ chân lông |
| Da bị nhợt màu | Đều màu da quá cao | Giảm Đều màu da; thêm Rosy/Warmth nhẹ để lại sắc |
| Face box nhảy lung tung | Nhiều người, nền màu da, mặt bị che | Dùng Manual face box; giảm Sensitivity; tắt Face-aware nếu không dùng teeth/eye/quầng mắt |
| Tụt FPS | Quality/Radius cao, 4K, face-aware bật | Hạ Quality, giảm Radius, tắt Glow, tắt Face-aware nếu không dùng |
| Highlight HDR bị cháy | Glow/Rosy quá cao hoặc nguồn đã cháy | Giảm Glow/Rosy; kiểm tra nguồn; filter không tone-map |
| Không thấy tác dụng | Amount/Opacity = 0, hoặc source không hỗ trợ color space | Kiểm tra Amount/Opacity; xem log OBS |
| Filter không xuất hiện | Sai vị trí DLL/data | Kiểm tra layout cài đặt, xem log OBS |

## 5. Lưu ý khi làm việc với nhiều tông da

- Không dùng một preset duy nhất cho mọi người.
- Kiểm tra mask ở 3 điều kiện: sáng mạnh, thiếu sáng, và ngược sáng.
- Tránh đặt Amount > 0.6 cho da sẫm màu nếu chưa kiểm tra kỹ; dễ làm mất chi tiết.
- Với da rất sáng, giảm Brightness và Rosy để tránh cháy highlight.
- Với da sẫm, tăng Sensitivity nhưng kiểm tra face box; face prior có thể cắt mất vùng da ngoài ellipse nếu box quá nhỏ.
- Nếu stream có nhiều người, dùng filter riêng cho từng camera/source thay vì một filter chung cho cả scene. Detector hiện chỉ xử lý một face box.

## 6. Thứ tự filter khuyến nghị

```
Camera → Denoise → Color Correction (nếu cần) → Beauty Filter → Sharpen (rất nhẹ) → Scene
```

- Đặt Beauty **sau** denoise để không làm mờ noise thành mảng.
- Đặt Sharpen **sau** Beauty nếu muốn bù chi tiết, nhưng chỉ 0.05–0.15.
- Không stack nhiều filter làm mịn (Beauty + Blur + Sharpen) vì dễ tạo halo.
