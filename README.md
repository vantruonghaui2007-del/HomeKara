# HomeKara

Ứng dụng karaoke YouTube cho **VNPT SmartBox 2** (`vnpt_smb_v2_aml`, Amlogic S805, Android 4.4.2), điều khiển bằng remote.

**Hướng dẫn build và cài đặt:** [docs/INSTALL.md](docs/INSTALL.md)

## Tính năng

- **Tìm bài karaoke trên YouTube ngay trên box:** dùng NewPipeExtractor, không cần khoá API. Có gợi ý từ khoá và bộ lọc Beat / Tone Nam / Tone Nữ / Song ca; app tự gắn nhãn từ tiêu đề video.
- **Hàng chờ:** thêm, ưu tiên lên đầu, đưa lên/xuống, xoá, trộn bài, tự sang bài kế. Hàng chờ còn nguyên khi rút điện.
- **Tăng/giảm tone:** −6 đến +6 bán cung, tốc độ giữ nguyên. App nhớ tone theo từng bài.
- **Tắt lời ca sĩ:** khử kênh giữa, dùng cho video còn giọng hát gốc.
- **Danh sách riêng:** Yêu thích, Hát gần đây, Hát nhiều nhất.
- **Chọn bài bằng điện thoại:** quét QR mở trang web do box phục vụ ở cổng 8686. Trên điện thoại có thể tìm bài, thêm/ưu tiên bài, đổi tone, tạm dừng, bỏ qua bài.
- **Gán lại phím remote, kiểm tra hệ thống, tự cập nhật** qua GitHub Releases.
- **Máy chủ phân giải yt-dlp dự phòng:** thư mục `resolver-server/`.

## Kỹ thuật

| Hạng mục | Lựa chọn |
|---|---|
| Ngôn ngữ / nền tảng | Kotlin, `minSdk 19`, `targetSdk 28`, multidex, desugaring `desugar_jdk_libs_nio` |
| Trình phát | Media3 ExoPlayer **1.4.1**, bản cuối còn hỗ trợ API 19; đổi tone bằng `PlaybackParameters.pitch` (Sonic) |
| Định dạng video | Chỉ H.264 (avc1), tối đa 720p mặc định, tiếng AAC |
| Tải video | Theo cách của NewPipe: POST `x\0`, `&range=`, `&rn=` (`player/YoutubeRequests.kt`) |
| TLS trên Android 4.4 | Conscrypt 2.5.2 cộng chứng chỉ gốc đóng gói trong `res/raw/ca_*.pem` |
| Chữ ký APK | v1 + v2 (Android 4.4 chỉ đọc v1); khoá cố định `keystore/homekara.jks` |

## Cấu trúc

```
app/src/main/java/vn/homekara/box/
  App.kt                   khởi tạo TLS, NewPipe, CSDL, hàng chờ, máy chủ cho điện thoại
  net/                     TLS, HTTP, cầu nối NewPipe
  youtube/                 tìm kiếm + lấy luồng (NewPipe trên box / máy chủ dự phòng)
  player/                  chọn luồng, tone, tắt lời, trình phát, phiên hát
  queue/  data/            hàng chờ, SQLite (yêu thích, lịch sử, tone), cài đặt
  remote/                  máy chủ web cho điện thoại, QR, thông tin mạng
  ui/                      màn hình chính, màn hình hát, cài đặt, gán phím
  update/                  tự cập nhật
app/src/main/assets/remote/index.html   trang chọn bài trên điện thoại
app/src/test/                           test logic (JUnit)
resolver-server/                        máy chủ yt-dlp dự phòng
.github/workflows/build.yml             build APK tự động trên GitHub
```

## Lưu ý

Phát video YouTube bằng trình phát riêng trái với Điều khoản dịch vụ của YouTube. Chỉ dùng cá nhân trong gia đình.
