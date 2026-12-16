# Kiến trúc OBS Beauty Filter

**[English](ARCHITECTURE.en.md) | Tiếng Việt**

Tài liệu này mô tả luồng xử lý, công thức shader và các quyết định thiết kế của plugin **1.13.0** để ổn định trong pipeline filter của OBS.

## 1. Vòng đời filter và pipeline render

Plugin đăng ký một `obs_source_info`:

```c
.id = "beauty_filter"
.type = OBS_SOURCE_TYPE_FILTER
.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_SRGB
```

Mỗi frame, `beauty_render()` thực hiện:

1. Lấy target/parent bằng `obs_filter_get_target()` / `obs_filter_get_parent()`.
2. Lấy kích thước và color space ưu tiên:

   ```c
   GS_CS_SRGB, GS_CS_SRGB_16F, GS_CS_709_EXTENDED, GS_CS_709_SCRGB
   ```

   Color space khác (ví dụ HLG/PQ không được map) sẽ được `obs_source_skip_video_filter()`.
3. Cấp phát (lazy) `src_texrender`, hai `mask_texrender`, `analysis_texrender`, `detect_texrender`, `base_texrender`, `analysis_stage`, `detect_stage` và `white_tex` nếu kích thước, color space hoặc quality thay đổi.
4. **Capture**: render target vào `src_texrender` bằng
   `gs_texrender_begin_with_color_space(..., gs_get_color_space())`. Dùng **output space** để OBS tự chuyển đổi/tonemap nguồn (kể cả scRGB) và tránh scale hai lần; dùng `obs_source_default_render()` cho input thông thường, hoặc `obs_source_video_render()` cho custom/async source.
5. **MaskPass** (nếu cần mask): render mask nửa resolution vào `mask_texrender[mask_index]`, lấy history từ texture còn lại.
6. **MaskAnalysis** (định kỳ): lấy trung bình mask và kênh luma (b) vào grid 64×N, stage lại rồi map ở frame kế tiếp để cập nhật face box và cân bằng sáng tự động. Khi bật **Face Assist**, **DetectCopy** cũng render bản sao tối đa 320 px vào `detect_texrender`, stage và đưa sang worker thread ở frame sau.
7. **BlurBase**: render base bilateral độ phân giải thấp vào `base_texrender` (1/2–1/4 độ phân giải, RGBA16F).
8. **Main pass**: chọn `DrawFast` / `DrawBalanced` / `DrawHigh`, set toàn bộ uniform rồi vẽ fullscreen quad, tái tạo chi tiết full-resolution trên base.
9. Khôi phục blend state, framebuffer sRGB và linear sRGB.

Không dùng `obs_source_process_filter_begin_with_color_space()` vì plugin cần kiểm soát texture capture, mask pass và color space riêng. Việc capture thủ công vẫn tương thích với filter chain vì target/parent được lấy đúng từ OBS.

Effect được tạo một lần trong `create()` bằng `gs_effect_create_from_file()` và hủy trong `destroy()`. Không có effect nào được tạo trong `render()`.

## 2. Skin mask pass

`MaskPass` chạy ở **nửa resolution** (`(width+1)/2 × (height+1)/2`), định dạng RGBA8:

- `R` = raw mask (dùng cho face detector, không phụ thuộc face prior).
- `G` = stabilized mask (dùng cho main pass).
- `B` = 0, `A` = 1.

### 2.1. YCbCr

```hlsl
Y  = 0.299R + 0.587G + 0.114B
Cb = -0.168736R - 0.331264G + 0.5B + 0.5
Cr =  0.5R - 0.418688G - 0.081312B + 0.5
```

Da người rơi quanh một ellipse chroma. Tâm ellipse **dịch theo luma** vì da sẫm màu có chroma lệch về phía Cb cao/Cr thấp hơn da sáng:

- da sẫm: tâm `(Cb 0.455, Cr 0.555)`, bán kính `(0.060, 0.065)`
- da sáng: tâm `(Cb 0.385, Cr 0.600)`, bán kính `(0.100, 0.090)`
- nội suy bằng `smoothstep(0.05, 0.55, Y)`

```hlsl
float t = smoothstep(0.05, 0.55, Y);
float2 center = lerp(float2(0.455, 0.555), float2(0.385, 0.600), t);
float2 radii  = lerp(float2(0.060, 0.065), float2(0.100, 0.090), t);
float2 d = (float2(cb, cr) - center) / radii;
float chroma = 1.0 - smoothstep(0.55, 1.30, length(d));
```

Mask được tính trên giá trị **sRGB** (`linear_to_srgb(...)`) vì shader chạy với `OBS_SOURCE_SRGB` và nhận sample ở linear-light. Các phép tone/glow vẫn thực hiện trên linear-light.

### 2.2. Luma gate và red dominance

```hlsl
luma_gate = smoothstep(0.015, 0.080, Y) * (1 - smoothstep(0.95, 1.0, Y));
red_dom   = smoothstep(-0.020, 0.060, R-B) * smoothstep(-0.035, 0.035, R-G);
```

- `luma_gate` loại pixel quá tối (tóc, mắt, nền đen) và highlight cháy.
- `red_dom` loại nền xanh/lục và giảm khả năng nhận nhầm môi đỏ đậm.

### 2.3. Sensitivity

```hlsl
p = saturate(chroma * luma_gate * red_dom);
mask = pow(p, lerp(1.70, 0.55, sensitivity));
```

- `sensitivity = 0`: mask chặt, ít nhận nhầm.
- `sensitivity = 1`: mask rộng, bao phủ tốt hơn nhưng dễ bắt cả gỗ/tường màu da.

### 2.4. Neighbourhood coherence

Mask ban đầu được kiểm tra với 8 mẫu quanh pixel (khoảng cách `1.5 texel`, mẫu chéo nhân `0.7071`):

```hlsl
support = average(skin_probability(uv + offset));
coherence = smoothstep(0.10, 0.45, support);
raw = center_p * lerp(0.55, 1.0, coherence) * texture_guard;
```

- Pixel da đơn lẻ (nhiễu, điểm ảnh lạc) bị giảm mạnh.
- Vùng da liên tục giữ gần như đầy đủ.
- Đây là bước quan trọng để loại các đốm màu da nhỏ trên nền.

### 2.5. Gradient/texture guard

Lấy luma của 4 pixel lân cận để tính gradient:

```hlsl
gx = Y(right) - Y(left);
gy = Y(up)    - Y(down);
gradient = sqrt(gx*gx + gy*gy);
texture_guard = 1.0 - 0.85 * smoothstep(0.035, 0.16, gradient);
```

Vân gỗ, sợi tóc, râu và cạnh vật thể có gradient cao nên mask bị giảm; da phẳng gần như không bị ảnh hưởng.

### 2.6. Temporal stabilisation

`MaskPass` đọc stabilized mask của frame trước từ `history_tex.g` (ping-pong giữa hai `mask_texrender`):

```hlsl
previous = history_tex.g;
motion   = smoothstep(0.10, 0.45, abs(raw - previous));
keep     = temporal_strength * (1.0 - motion) * history_valid;
stabilized = lerp(raw, previous, keep);
```

- Vùng đứng yên giữ history → giảm nhấp nháy.
- Vùng thay đổi mạnh (đầu quay, cắt cảnh) tin vào frame hiện tại → tránh bóng mờ.
- `history_valid = 0` ở frame đầu hoặc sau khi đổi kích thước/color space.
- `temporal_strength = 0` tắt hoàn toàn temporal.

### 2.7. Face prior

Khi có face box hợp lệ, stabilized mask được nhân với một ellipse mềm bao mặt + cổ:

```hlsl
center = face_center + float2(0.0, face_size.y * 0.22);
radii  = max(face_size * float2(1.15, 1.55), 0.0001);
prior  = 1.0 - smoothstep(0.85, 1.20, length((uv - center) / radii));
stabilized *= lerp(1.0, prior, 0.90 * face_valid * face_aware);
```

Face prior **chỉ áp lên stabilized mask**, không áp lên raw mask. Nhờ vậy detector face (đọc raw mask) không phụ thuộc vào output của chính nó và không bị "tự khoá" vào một khung sai.

## 3. Face region heuristic

### 3.1. Vì sao mặc định dùng heuristic?

Mục tiêu là plugin nhẹ, không dependency và không bắt người dùng chạy model. Một detector heuristic đủ tốt cho webcam một người, và luôn có **manual face box** làm fallback. Từ 1.14.0, **Face Assist** cung cấp tùy chọn model nhúng sẵn để lấy landmark thật; nó mặc định tắt và không thay đổi pipeline GPU. Chi tiết: [FACE-ASSIST.md](FACE-ASSIST.md).

### 3.2. Grid và readback

- `PSMask` ghi `r` = raw skin mask, `g` = mask đã ổn định và `b` = luma tuyến tính của texel nguồn.
- `MaskAnalysis` downsample `r` và `b` xuống grid **64 × N** (N tỉ lệ theo aspect, kẹp 16..64) bằng 4×4 box filter (16 tap); kênh `g` đã ổn định không cần xuống CPU.
- Grid được stage xuống một staging surface rồi **map ở frame kế tiếp**, nên `Map` không phải chờ bản copy vừa đưa vào hàng đợi GPU. Kích thước tối đa 64×64 RGBA = 16 KB.
  Kênh `r` = raw skin mask, `b` = luma tuyến tính dùng cho cân bằng sáng.
- Chạy mỗi `frame_counter % 6 == 0` → khoảng 5 lần/giây ở 30 fps, khi
  `face_aware` bật và `face_manual` tắt (để cập nhật face box) hoặc khi
  `light_balance > 0`.
- Không bao giờ đọc full-resolution frame.

> Ghi chú thiết kế: bản copy sang staging surface được đưa vào hàng đợi ở frame
> phân tích và chỉ map ở frame sau. Trễ một frame (~33 ms ở 30 fps) không đáng
> kể với face box hay cân bằng sáng, nhưng tránh được việc CPU chờ GPU ngay
> trong pass render — nguyên nhân gây giật khung khi scene nặng.

### 3.3. Connected component và face box

`face-region.c`:

1. Duyệt grid, flood-fill 4 láng giềng các pixel `R >= 64` thành component.
2. Bỏ component có diện tích < 8.
3. Với mỗi component, lấy dải trên từ **6% đến 34%** chiều cao component (trán + má trên).
4. Dải phải có:
   - chiều rộng 4%..80% chiều rộng frame,
   - mật độ pixel da ≥ 22%,
   - ít nhất 6 pixel,
   - tâm ngang trong 8%..92% frame.
5. Ước lượng:

   ```text
   face_w = band_w * 1.10
   face_h = face_w * 1.35          (kẹp ≤ 98% chiều cao frame, ≥ 10%)
   face_cx = tâm ngang của band
   face_cy = top của component + face_h / 2
   half_w = face_w * 0.5 * 1.12
   half_h = face_h * 0.5 * 1.12
   ```

6. Chọn component có score cao nhất:

   ```text
   score = area
         * smoothstep(0.22, 0.55, density)
         * (0.55 + 0.45 * smoothstep(0.12, 0.45, band_w / component_h))
         * (1 - 0.70 * |face_cx - 0.5|)
         * (1 - 0.35 * face_cy)
   ```

   Score ưu tiên component lớn, dày, có tỉ lệ hợp lý và gần trung tâm phía trên khung hình.

### 3.4. Temporal smoothing và hold

- Khi detect thành công, face box được làm mượt với box trước:

  ```c
  box += (new_box - box) * 0.35f;
  ```

- Khi detect thất bại, giữ box cũ tối đa **5 lần cập nhật** rồi mới vô hiệu hoá. Điều này tránh mất teeth/eye zones khi mặt quay nhẹ hoặc bị che tạm thời.
- Khi `face_manual` bật, auto detection không chạy; box thủ công (`face_cx`, `face_cy`, `face_w`, `face_h`) được dùng trực tiếp. `face_w/h` là kích thước đầy đủ, chuẩn hóa.

### 3.5. Face Assist (tùy chọn)

Khi bật `face_assist`, plugin thêm một pass `DetectCopy` render bản sao
display-referred của frame vào texrender tối đa **320 px cạnh dài** (RGBA8).
Bản copy được stage và map ở frame sau, rồi đưa vào worker thread:

1. `beauty_face_detector_submit()` chuyển RGBA → BGR và trả về ngay; nếu worker
   còn bận thì frame đó bị bỏ.
2. Worker chạy `facedetect_cnn()` với ngưỡng score **60** và lấy khuôn mặt có
   score cao nhất.
3. `beauty_face_detector_poll()` trả box + 5 landmark (2 mắt, mũi, 2 khóe
   miệng). Plugin làm mượt box/landmark và dùng chúng thay cho ellipse suy ra
   từ box.

Khi không có kết quả trong **4 lần cập nhật** liên tiếp, landmark bị vô hiệu
hoá và heuristic tiếp quản. `face_manual` luôn được ưu tiên hơn cả hai.
Inference chạy khoảng 2 lần/giây; readback thêm tối đa 320×180×4 ≈ 230 KB mỗi
0,5 giây và không bao giờ chặn render thread.

### 3.6. Giới hạn

Detector heuristic không phân biệt mặt với cánh tay/cổ áo cùng màu da, không
xử lý nhiều mặt, và có thể chọn nhầm component lớn hơn (ví dụ tường). Face
Assist chỉ bám một mặt và chỉ cho 5 landmark, không có contour. Vì vậy:

- Face prior chỉ nhân mềm (`90%`), không cắt cứng.
- Teeth/eye chỉ hoạt động khi có box hợp lệ.
- Manual box là fallback chính thức.

## 4. Teeth whitening và eye brightening

Hai vùng được suy ra từ face box (half-size `fh = face_size`):

```hlsl
face_ok = saturate(face_aware * face_valid);

eye_y   = face_center.y - 0.16 * fh.y;
eye_dx  = 0.40 * fh.x;
eye_l   = ellipse(uv, center - (eye_dx, 0), radii = (0.30fh.x, 0.22fh.y));
eye_r   = ellipse(uv, center + (eye_dx, 0), radii = (0.30fh.x, 0.22fh.y));
eye_zone = max(eye_l, eye_r) * face_ok;

mouth_zone = ellipse(uv, face_center + (0, 0.44fh.y),
                     radii = (0.55fh.x, 0.22fh.y)) * face_ok;
```

Khi `landmark_valid > 0.5` (Face Assist đang bám mặt), tâm hai mắt lấy từ
`eye_zones.xy/zw` và tâm miệng từ `mouth_zone.xy`, bán kính miệng lấy
`max(mouth_zone.z * 1.5, 0.28fh.x)`. Bán kính ellipse vẫn suy ra từ face size.

`ellipse_zone` dùng falloff mềm `1 - smoothstep(0.72, 1.0, length(d))`.

### 4.1. Teeth

Chỉ pixel trong mouth zone, sáng, ít bão hòa và trung tính:

```hlsl
display = linear_to_srgb(saturate(result));
chroma  = max(r,g,b) - min(r,g,b);
luma    = luminance(display);

neutral = 1 - smoothstep(0.020, 0.075, display.r - display.g);
teeth   = mouth_zone
        * smoothstep(0.42, 0.66, luma)
        * (1 - smoothstep(0.12, 0.28, chroma))
        * neutral
        * teeth_whiten;

white_target = lerp(result, float3(luminance(result)), 0.75) * 1.15;
result = lerp(result, white_target, teeth);
```

Mục tiêu là làm trắng và giảm ám vàng, không làm trắng cả môi hay da quanh miệng. Pixel tối (miệng mở, khoang miệng) không bị tác động.

### 4.2. Eyes

```hlsl
sclera = smoothstep(0.35, 0.65, luma) * (1 - smoothstep(0.10, 0.26, chroma));
dark   = (1 - smoothstep(0.35, 0.60, luma)) * 0.35;
eye_amount = saturate((sclera + dark) * eye_brighten * eye_zone);

eye_target = lerp(result, float3(luminance(result)), 0.20) * 1.40
           + float3(0.015, 0.015, 0.015) * sclera;
result = lerp(result, eye_target, eye_amount);
```

- Lòng trắng (`sclera`) được nâng sáng và giảm ám màu.
- Iris/pupil tối (`dark`) được nâng nhẹ để mắt có hồn hơn.
- Vùng da quanh mắt có thể bị ảnh hưởng nhẹ; giảm `eye_brighten` nếu thấy không tự nhiên.


### 4.3. Giảm quầng mắt

Hai ellipse mềm nằm dưới tâm mắt `0.28 * face_height`, rộng `0.34` và cao
`0.12` theo đơn vị khung mặt. Hiệu ứng có trọng số theo độ tối của pixel để mí
dưới giữ được form thay vì bị nâng phẳng:

```hlsl
float shadow = 1.0 - smoothstep(0.20, 0.68, display_luma);
float under  = saturate(under_eye * under_zone * mask * (0.25 + 0.75 * shadow));
float3 target = lerp(result, float3(luminance(result)), 0.35) * 1.12;
result = lerp(result, target, under * 0.60);
```

- Màu được kéo 35% về trung tính trước khi nâng 12%, nên vùng quầng vàng không
  chỉ đơn giản là sáng vàng hơn.
- Vùng nhân với `face_ok`, nên tự tắt khi face zones tắt hoặc không có box hợp lệ.
- **Show face zones** vẽ vùng này màu tím.

Các hiệu ứng vùng mặt **tắt hoàn toàn** khi `face_valid = 0`.

## 5. Base pass và frequency separation

Hai kernel phối hợp với nhau:

1. **`BlurBase`** render base tần số thấp ở **1/2–1/4 độ phân giải output** vào target RGBA16F. Ở độ phân giải thấp, một blur bán kính lớn chỉ cần 25 mẫu:

   ```hlsl
   fi    = i + 0.5;
   r     = sqrt(fi / 25.0);
   theta = fi * 2.39996323;             // golden angle
   offset = float2(cos(theta), sin(theta)) * r;
   w      = (1.0 - r * 0.55) * exp(-(d*d) / (2*sigma^2));
   ```

   - Bán kính dùng ở base = `radius / divisor`, nên bán kính full-resolution yêu cầu vẫn được giữ đúng.
   - 25 mẫu trải trên Vogel disk, phân bố đều theo góc, tránh alias do các vòng mẫu thưa ở 1440p/4K.
   - `sigma = lerp(0.020, 0.130, 1 - detail)` vẫn áp dụng trọng số bilateral theo chênh lệch màu.

2. **`Draw*`** tái tạo chi tiết ở full resolution: `high_freq = center - base`, tách luma và chroma (mục 6).

Quality chọn divisor: Fast `1/4`, Balanced `1/3`, High `1/2`. Base luôn là **RGBA16F kể cả với SDR** để ảnh linear bị blur không bị lượng tử hoá 8-bit ở vùng tối trước khi encode sRGB. Nếu không tạo được base target, main pass tự fallback về kernel full-resolution [`blur9/13/25`](#fallback-kernel), nên filter vẫn hoạt động trên GPU yếu.

### Vì sao không blur ở full resolution?

Bilateral bán kính lớn ở full resolution cần hàng chục mẫu mỗi pixel, hoặc các vòng mẫu thưa gây alias trên footage độ phân giải cao. Base pass chỉ chạm 1/4–1/16 số pixel, trong khi bước tái tạo vẫn giữ texture full-resolution.

### Vì sao dùng bilateral base thay vì Gaussian?

Gaussian base sẽ chảy qua mắt, môi và viền mặt. Trọng số bilateral giữ các cạnh đó rõ trong khi vẫn làm phẳng các mảng da.

### Fallback kernel

Nếu không có base target, `DrawFast` / `DrawBalanced` / `DrawHigh` dùng kernel full-resolution gốc:

- Fast: 1 vòng, 8 hướng (9 tap gồm center).
- Balanced: vòng trong 0.65r + vòng ngoài 1.35r (trục), 13 tap.
- High: 3 vòng 0.5r / 1.0r / 1.6r, 25 tap.

`step_px = (1/width, 1/height) * radius`; `radius` trong UI được tính ở mốc 1080p và nhân với `height/1080` trong C.

## 6. Tái tạo chi tiết, clarity và complexion

```hlsl
high_freq     = center - base;
luma_detail   = float3(luminance(high_freq));
chroma_detail = high_freq - luma_detail;
detail_gate   = smoothstep(0.0025, 0.0180, abs(luminance(high_freq)));
keep_luma     = lerp(0.12, 0.85, detail);
keep_chroma   = lerp(0.06, 0.50, detail);

smoothed = base + (luma_detail * keep_luma +
                   chroma_detail * keep_chroma) * detail_gate;

mask    = lerp(1.0, skin, skin_detect);
mask   *= lerp(1.0, edge_guard, skin_detect);
result  = lerp(center, smoothed, amount * mask);
```

- **Giữ luma nhiều hơn chroma**: lỗ chân lông, nếp nhăn nhỏ và râu lún phún được giữ, còn mảng đỏ và sắc tố không đều bị làm mịn.
- `detail = 0` giữ 12% chi tiết luma (làm mịn tối đa); `detail = 1` giữ 85%.
- `detail_gate` loại chi tiết dưới mức noise để không khuếch đại noise cảm biến.
- `edge_guard = 1 - smoothstep(0.03, 0.12, abs(luminance(high_freq)))` giảm mask ở vùng nhiều chi tiết.

Clarity dùng **microcontrast 4 láng giềng ở full resolution**, nên không thừa hưởng bán kính blur da lớn và ít halo hơn:

```hlsl
local   = (center + left + right + up + down) * 0.25;
result += (center - local) * clarity * 1.35 *
          (1.0 - mask * 0.85) * local_gate;
```

Complexion, tất cả cân theo `mask`:

```hlsl
result = lerp(result, lerp(float3(luma), result, 1.0 + saturation), mask);
result = lerp(result, result * exp2(brightness * 0.8), mask);

wb = float3(1.0 + warmth * 0.20, 1.0 + warmth * 0.02, 1.0 - warmth * 0.18);
wb /= max(luminance(wb), 0.0001);
result = lerp(result, result * wb, mask);

result += float3(0.080, 0.020, 0.035) * rosy * mask *
          (0.25 + 0.75 * smoothstep(0.05, 0.60, luma));
```

- `brightness` là **hệ số kiểu phơi sáng** thay vì cộng offset, giữ được đặc tính highlight của nguồn.
- `warmth` chuẩn hoá vector white-balance theo luma, nên làm ấm da không kéo theo tăng sáng.
- `rosy` thêm sắc hồng nhẹ, không làm đỏ môi vì đã nhân mask.

Soft glow chỉ lấy vùng sáng, nên vùng tối vẫn sạch:

```hlsl
glow_src = max(base - 0.50, 0.0);
result  += glow_src * (glow * (is_hdr ? 0.65 : 0.45) * mask);
```

Grade **Color** toàn ảnh chạy sau phần sắc tố da và trước bước dọn vùng mặt,
nên răng và lòng trắng mắt vẫn được kéo về trung tính sau đó. Phép grade làm
việc trong không gian hiển thị SDR-relative rồi nhân lại theo kênh lớn nhất,
giữ highlight HDR đúng tỉ lệ thay vì cắt:

```hlsl
scale = max(1.0, max_channel(color));
c     = linear_to_srgb(max(color, 0.0) / scale);
sat   = (max(c) - min(c)) / max(max(c), 0.0001);

c = lerp(luma(c), c, 1 + vibrance * (1 - sat) *
                            (1 - 0.45 * skin) * 1.6);
c *= luma_normalised_green_magenta_tint;
c  = c + c * (1 - c) * (c - 0.5) * (contrast * 2);
result = srgb_to_linear(c) * scale;
```

- `vibrance` nâng mạnh nhất ở pixel màu nhạt, giảm dần ở màu đã đậm và giảm tới 45% trên da, nên da không bị ngả cam.
- `tint` là cân bằng xanh lá/hồng tím đã chuẩn hoá luma; dương = hồng tím, âm = xanh lá.
- `contrast` neo ở đen, xám giữa và trắng, nên tăng độ đanh mà không đổi phơi sáng tổng hay cắt vùng tối/sáng.
- C clamp cả ba về `-50..50` rồi chia 100 trước khi đưa xuống shader.

### 6.1 Cân bằng sáng tự động

`PSMask` ghi luma tuyến tính của từng texel vào kênh **b** của mask (**r** là
skin mask thô, **g** là mask đã ổn định). `PSMaskAnalysis` chỉ lấy trung bình
**r** và **b** trên footprint 4×4 vào grid 64×N, nên phép đo không tốn thêm
pass hay readback full-resolution. CPU đọc grid đó mỗi 6 frame:

```c
frame_mean = sum(luma) / count;
target = 0.18;
if (skin_coverage > 2% && skin_coverage < 90%) {
    /* chân dung phơi sáng theo mặt, không theo cửa sổ phía sau */
    mean   = 0.85 * skin_mean + 0.15 * frame_mean;
    target = 0.30;
}
gain = clamp(target / max(mean, 0.004), 0.50, 2.50);

step = 0.25 + (fabs(gain - auto_gain) > 0.75 ? 0.45 : 0.0);
auto_gain += (gain - auto_gain) * step;   /* làm mượt thích nghi */
```

Da trong một chân dung phơi sáng đúng nằm trên mức xám trung bình, nên nhánh ưu
tiên da dùng target cao hơn; cảnh không có chủ thể rõ ràng quay về target 0.18
để phòng tối vẫn được nâng sáng. Bước thích nghi giúp bám kịp khi ánh sáng đổi
thật (bước vào phòng tối, tắt đèn) trong vài frame, còn sai lệch nhỏ vẫn chậm để
ảnh không bị "thở".

> Ghi chú thiết kế: luma được ghi trong pass mask vì các uniform float
> (`opacity`, `hdr_scale`) đọc ra 0 bên trong technique `MaskAnalysis` trên driver
> Mesa dùng cho renderer offline, trong khi literal và texture sample vẫn đúng.
> Đặt phép đo trong pass đã bind sẵn mask texture tránh phụ thuộc vào trạng thái
> uniform của từng pass.

Trong `beauty_finish`, gain được trộn theo slider để không bao giờ vượt quá mức
người dùng chọn, và shoulder chỉ bật khi đang nâng sáng (SDR):

```hlsl
float gain = lerp(1.0, auto_gain, saturate(light_balance));
result *= gain;
float3 over = max(result - 0.80, 0.0);
result -= over * (0.55 * light_balance * saturate(gain - 1.0));
```

Ưu tiên vùng da giúp mặt không bị tối đi chỉ vì phía sau có cửa sổ sáng. Vì
gain được đo từ ảnh đã qua tone-mapping của OBS, cùng một công thức áp dụng cho
SDR 8-bit, SDR 16-bit và HDR; nguồn HDR không đi qua shoulder.

### 6.2. Đều màu da

Vết loang trên da chủ yếu là biến thiên chroma trên nền luma gần như không đổi.
Frequency separation chính đã loại chroma tần số cao qua base bilateral, nhưng
base cố ý giữ chroma qua cạnh mạnh (môi, lông mày), nên cần một low-pass chroma
riêng và rộng hơn:

```hlsl
tap = texel_size * clamp(radius, 4.0, 40.0) * 1.5;
acc = center + 12 mẫu theo +/-x và +/-y ở 1x, 2x và 3x tap;
chroma_shift = acc / 13.0 - center;
chroma_shift -= float3(luminance(chroma_shift));   // trung tính theo luma
evened  = result + chroma_shift * (even_tone * mask);
evened += luminance(result) - luminance(evened);   // trả lại luma chính xác
result  = evened;
```

Dùng ba khoảng cách thay vì một vòng vì một offset duy nhất dễ alias với texture
chu kỳ (sọc, vân vải); kernel trộn rộng hơn sẽ hội tụ về trung bình cục bộ. Chỉ
chroma dịch chuyển nên lỗ chân lông và nếp nhăn nhỏ không bị ảnh hưởng, còn
`even_tone = 0` bỏ qua toàn bộ khối (giữ nguyên golden output của render matrix).
Khoảng cách mẫu đi theo `radius`, nên control nhất quán ở 720p, 1080p và 4K sau
khi C scale bán kính.

### 6.3. Cường độ tổng

`strength` là một multiplier cho toàn bộ kết quả, đặt sau khi xử lý màu và trước
`opacity`:

```hlsl
if (strength < 0.999)
	result = lerp(center, result, saturate(strength));
result = lerp(center, result, saturate(opacity));
```

Nó không ghi vào preset và không thay đổi giá trị từng control, nên preset vẫn
giữ đúng "look". Nhánh `if` giữ output của scene cũ giống từng bit: ở
`strength = 1` phép trộn không chạy, tránh sai số làm tròn của `lerp` với hệ số 1.

## 7. Alpha, color space và HDR

- Texture OBS thường là premultiplied alpha. Helper `sample_linear()` vừa unpremultiply vừa quy đổi về linear tương đối SDR:

  ```hlsl
  float4 src = image.Sample(def_sampler, uv);
  float3 c = src.rgb * hdr_scale / max(src.a, 0.0001);
  ...
  return float4(result * alpha, alpha);
  ```

- Blend state main pass: `ONE / INVSRCALPHA` để giữ đúng alpha.
- `OBS_SOURCE_SRGB` bật để OBS quản lý linear/sRGB nhất quán với các filter core.
- `MaskPass` và `MaskAnalysis` tắt framebuffer sRGB; main pass bật lại.
- **Anti-banding**: với định dạng 8-bit, shader thêm nhiễu tam giác 1 LSB trong display space sau khi xử lý:
  ```hlsl
  d  = linear_to_srgb(saturate(result));
  d += (n1 + n2 - 1.0) * (1.0 / 255.0);
  result = srgb_to_linear(saturate(d));
  ```
  Bước này bỏ qua cho mask/zone preview và nửa gốc của split view. Target HDR/16F không bị dither.
- **HDR**:
  - `GS_CS_709_EXTENDED` và `GS_CS_SRGB_16F`: `hdr_scale = 1.0`.
  - `GS_CS_709_SCRGB`: `hdr_scale = 80 / obs_get_video_sdr_white_level()` (fallback 300 nếu giá trị không hợp lệ).
  - `sample_linear()` nhân `hdr_scale` đúng **một lần**; mọi phép tính mask/tone dùng linear tương đối SDR. **Không `saturate`** khi `is_hdr`, rồi chia lại `hdr_scale` một lần trước khi ghi.
  - Nhờ vậy highlight > 1.0 vẫn được giữ và vẫn đi qua filter, thay vì bị bypass như phiên bản 1.0.
- Capture dùng **output space** (`gs_get_color_space()`), không dùng `source_space`: OBS sẽ tự chuyển đổi/tonemap nguồn vào đúng space của target, tránh double-scale đặc biệt với scRGB. `src_format` quyết định `gs_effect_set_texture_srgb()` hay `gs_effect_set_texture()`.
- Trước main pass, `p_image` được **rebind lại** vì một số backend (OpenGL) reset texture unit khi đổi technique. Đây là bug đã gặp và đã sửa; không được bỏ bước này.

## 8. Preview

- **Mask preview**: trả `float3(mask)` (premultiplied), cho thấy vùng da trắng và vùng khác đen.
- **Split preview**: `uv.x < split_position` trả màu gốc; phần còn lại là kết quả. `split_position` mặc định 0.5 nên hành vi cũ giữ nguyên.
- **Zone preview**: tô face prior xanh lá, eye zones xanh dương, quầng mắt tím và mouth zone vàng, dùng để kiểm tra face box.
- Preview được đặt sau opacity để vẫn nhìn thấy mask dù opacity = 0 (trừ split).

## 9. An toàn luồng và tài nguyên

- `create`, `destroy`, `update` chạy trên main/UI thread; các thao tác graphics được bọc `obs_enter_graphics()` / `obs_leave_graphics()`.
- `render` chạy trên graphics thread, chỉ đọc struct đã cập nhật; không cấp phát bộ nhớ mỗi frame.
- Effect được giữ suốt vòng đời filter.
- `src_texrender`, mask/analysis texrender và stage surface được tạo lại khi width/height/color space đổi; ping-pong mask index reset cùng lúc.
- Nếu effect không load được, `create` trả `NULL` và ghi warning; OBS sẽ không thêm filter hỏng.
- Nếu allocation thất bại, filter `skip_video_filter()` thay vì crash.
- Timer GPU tùy chọn cũng chạy trên graphics thread. Mỗi 60 khung hình, `beauty_gpu_timing_begin()` mở một `gs_timer_range`, và các pass mask, base và final lần lượt mở timer riêng trong khung đó vì OpenGL chỉ cho phép một elapsed query hoạt động tại một thời điểm; tổng báo cáo là tổng các mẫu phase này. `beauty_gpu_timing_tick()` chỉ đọc sau thêm 30 khung, nên driver không bao giờ bị hỏi về khung vừa gửi. Đổi bất kỳ thiết lập nào hoặc kích thước render sẽ gọi `beauty_gpu_timing_reset()`: lịch sử bị xoá và mẫu đang bay bị bỏ, nên trung bình không trộn hai cấu hình. Backend không có timer sẽ log một lần và filter vẫn render bình thường.

## 10. Các thay thế đã cân nhắc

| Phương án | Ưu | Nhược |
|---|---|---|
| Gaussian blur + blend | Rẻ, dễ | Làm mờ cạnh, da bệt |
| Bilateral một pass (1.0) | Rẻ, giữ cạnh | Không có temporal/face zone |
| Multi-pass hiện tại | Mask ổn định, face zone, HDR | Thêm mask pass + readback nhỏ |
| Separable bilateral 2 pass | Chất lượng/chi phí tốt hơn | Cần thêm texrender, quản lý color space |
| Guided filter | Rất mượt, giữ cạnh tốt | Cần box filter nhiều pass, phức tạp |
| ML segmentation | Mask chính xác, multi-face | Model nặng, thêm dependency, khó ship |

Hướng phát triển: preset, compute shader cho radius lớn và tuỳ chọn ML landmark.

## 11. Khóa settings

| Khóa | Kiểu | Ghi chú |
|---|---|---|
| `preset` | string | `custom`, id preset có sẵn hoặc `custom:<tên>`; chỉ là lựa chọn trên UI |
| `preset_name` | string | tên preset tùy chỉnh gần nhất người dùng nhập; không lưu vào file preset |
| `amount` | double | 0..1 |
| `radius` | double | px @1080p |
| `detail` | double | 0..1 |
| `skin_detect` | bool | |
| `skin_sensitivity` | double | 0..1 |
| `mask_feather` | double | 0..1, mặc định 0; làm mềm viền mask |
| `mask_contrast` | double | 0..1, mặc định 0; siết viền mask |
| `mask_preview` | bool | |
| `brightness` | double | -50..50 |
| `warmth` | double | -50..50 |
| `saturation` | double | -50..50 |
| `vibrance` | double | -50..50, mặc định 12; nâng màu nhạt |
| `tint` | double | -50..50, mặc định 0; xanh lá ↔ hồng tím |
| `contrast` | double | -50..50, mặc định 6; đường cong S |
| `rosy` | double | 0..1 |
| `even_tone` | double | 0..1, mặc định 0; chỉ làm mịn chroma |
| `clarity` | double | 0..1 |
| `glow` | double | 0..1 |
| `light_balance` | double | 0..1, mặc định 0.35; 0 = tắt |
| `face_aware` | bool | bật face prior + zones |
| `temporal_strength` | double | 0..1 |
| `teeth_whiten` | double | 0..1 |
| `eye_brighten` | double | 0..1 |
| `under_eye` | double | 0..1, mặc định 0; cần `face_aware` |
| `zone_preview` | bool | |
| `face_manual` | bool | |
| `face_cx` | double | 0..1 |
| `face_cy` | double | 0..1 |
| `face_w` | double | 0.02..1, full width |
| `face_h` | double | 0.02..1, full height |
| `quality` | string | `fast`/`balanced`/`high` |
| `split_view` | bool | |
| `split_position` | double | 0.05..0.95, vị trí vạch chia tính từ mép trái |
| `opacity` | double | 0..1 |
| `strength` | double | 0..1, multiplier toàn cục; không nằm trong preset |
| `anti_banding` | bool | dithering cho ngõ ra 8-bit |
| `gpu_timing` | bool | mặc định tắt; timer GPU chẩn đoán, không nằm trong preset |

`src/beauty-presets.c` quản lý bảng preset có sẵn. Khi áp preset, plugin ghi các khóa tinh chỉnh ở trên nhưng không ghi `preset`; callback của property lưu lựa chọn và chuyển sang `custom` sau lần chỉnh tay đầu tiên.

## 12. Lưu preset tùy chỉnh

`src/beauty-custom-presets.c` lưu preset người dùng trong một file JSON duy nhất
ở thư mục cấu hình module của OBS (`custom-presets.json`). File nhỏ và có thể
sửa bằng tay:

```json
{
  "version": 2,
  "presets": [
    {
      "name": "My Look",
      "amount": 0.35,
      "radius": 6.0,
      "detail": 0.35,
      "skin_detect": true,
      "vibrance": 12.0,
      "tint": 0.0,
      "contrast": 6.0,
      "...": "các khóa sáng tạo giống preset có sẵn"
    }
  ]
}
```

- Danh sách trong bộ nhớ được load lazy và cache; `reload()` xóa cache.
- Ghi file bằng `obs_data_save_json_safe()` (`.tmp` + `.bak`), nên crash giữa
  lúc lưu không làm hỏng file trước đó.
- Tên được trim, giới hạn 64 ký tự và so sánh không phân biệt hoa thường.
  Không được trùng `custom` hoặc id preset có sẵn.
- Schema 2 lưu thêm `light_balance`, `even_tone`, `under_eye`, `mask_feather`,
  `mask_contrast`, `vibrance`, `tint` và `contrast`; file version 1 và file lưu
  trước 1.15.0 vẫn dùng được. Khóa nào thiếu sẽ lấy từ preset Default, riêng ba
  khóa Color lấy `0`, nên preset lưu trước 1.15.0 giữ đúng màu trung tính ban
  đầu thay vì nhận grade mặc định mới.
- Đổi tên chỉ thay khóa `name` và giữ nguyên thông số; nhân bản sao chép toàn bộ
  item qua JSON; sắp xếp dùng so sánh tên không phân biệt hoa thường rồi ghi lại
  file. Cả ba trả lỗi riêng cho tên trùng, tên không hợp lệ và lỗi ghi.
- Nhập preset có thể gộp hoặc thay thế toàn bộ; chế độ thay thế chỉ đổi store
  khi tệp có ít nhất một mục hợp lệ.
- Test override đường dẫn bằng `OBS_BEAUTY_CUSTOM_PRESET_PATH`; bản production
  lấy đường dẫn qua `obs_module_config_path()`.
- UI giữ thông báo trạng thái tạm thời trong `struct beauty_filter`
  (`preset_status`), không ghi vào `obs_data`, nên không bị lưu cùng scene
  collection.

Callback property nhận filter qua `obs_properties_create_param(filter, NULL)` và
`obs_properties_get_param()`. Nhờ vậy trang thuộc tính có thể cập nhật settings
của source và tự refresh từ callback của nút.

## 13. Bố cục mã nguồn

`src/beauty-filter.c` chỉ còn vòng đời filter, quản lý tài nguyên và
preset/hotkey. Phần render, phân tích và giao diện nằm ở các đơn vị riêng:

| Tệp | Nội dung |
| --- | --- |
| `src/beauty-filter-internal.h` | macro, hằng số, `enum beauty_quality`, `struct beauty_filter` và prototype dùng chéo tệp. Chỉ dùng trong module, không phải API plugin. |
| `src/beauty-filter.c` | `beauty_filter_info`, create/destroy/update, quản lý tài nguyên (`beauty_ensure_resources`/`beauty_release_resources`), preset/hotkey và `beauty_defaults`. |
| `src/beauty-render.c` | `beauty_render` và các pass capture, mask, readback, base, main, final; timing helper và các helper riêng của render. |
| `src/beauty-analysis.c` | đo sáng, phân tích mask, chuyển đổi landmark và readback Face Assist. |
| `src/beauty-properties-internal.h` | helper `static inline` dùng chung giữa trang thuộc tính và callback preset. |
| `src/beauty-properties.c` | trang thuộc tính, tooltip, callback chọn preset và dòng trạng thái. |
| `src/beauty-properties-presets.c` | callback lưu/xoá/đổi tên/nhân bản/sắp xếp preset và xuất/nhập/kiểm tra file preset. |
| `src/beauty-timing.c` | truy vấn timestamp GPU hoãn lại, vòng lịch sử và trung bình cho trang chẩn đoán. |

`beauty_render()` trong `src/beauty-render.c` chỉ còn điều phối thứ tự:
capture, mask, readback, base và main pass nằm trong các helper `static` cùng
tệp. Các hàm phân tích chỉ nhận con trỏ `struct beauty_filter`; cờ
`*_stage_pending` do `beauty-analysis.c` đặt và `beauty-filter.c` xoá khi cập
nhật hoặc giải phóng tài nguyên.
