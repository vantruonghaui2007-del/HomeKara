# HomeKara — Hướng dẫn build và cài lên VNPT SmartBox 2

Tài liệu gồm 5 phần:

1. Tạo file cài đặt `HomeKara.apk` từ mã nguồn (chỉ làm một lần, khoảng 15 phút)
2. Nạp APK vào đầu box (3 cách, chọn một)
3. Lần đầu mở app
4. Cập nhật khi YouTube thay đổi
5. Xử lý sự cố

> **Lưu ý:** HomeKara phát video YouTube bằng trình phát riêng. Điều này trái với Điều khoản dịch vụ của YouTube, nên chỉ dùng trong gia đình, không phát hành công khai hay kinh doanh.

---

## Phần 1 — Tạo file `HomeKara.apk`

### Cách A (khuyên dùng): để GitHub build hộ, không cần cài gì nặng

GitHub có máy build miễn phí. Mã nguồn đã có sẵn file cấu hình `.github/workflows/build.yml`, nên bạn chỉ cần đưa mã lên GitHub.

1. **Tạo tài khoản** tại https://github.com (miễn phí), nếu chưa có.
2. **Tạo kho mã (repository):**
   - Bấm dấu **+** ở góc trên phải → **New repository**.
   - Đặt tên `HomeKara`, chọn **Public**, rồi bấm **Create repository**.
   - Chọn Public thì box mới tự tải được bản cập nhật. Kho Private vẫn build được, nhưng box sẽ không tự cập nhật.
3. **Đưa mã lên** bằng **GitHub Desktop** (dễ nhất trên Windows):
   - Cài GitHub Desktop từ https://desktop.github.com rồi đăng nhập.
   - Vào **File › Clone repository**, chọn kho `HomeKara` vừa tạo, chọn thư mục lưu (ví dụ `Documents\GitHub\HomeKara`).
   - Giải nén file `HomeKara-source.zip` rồi chép **toàn bộ nội dung bên trong** vào thư mục đó. Chép cả thư mục ẩn `.github` và file `.gitignore`. Nếu không thấy file ẩn, trong File Explorer chọn **View › Show › Hidden items**.
   - Quay lại GitHub Desktop: ô Summary ghi `Mã nguồn HomeKara`, bấm **Commit to main**, rồi bấm **Push origin**.
4. **Chờ build:**
   - Trên trang kho ở github.com, mở tab **Actions**. Bạn sẽ thấy "Build HomeKara APK" đang chạy (vòng tròn vàng).
   - Lần đầu mất khoảng 8–15 phút. Xong thì hiện dấu ✔ xanh.
5. **Tải APK:**
   - Bấm vào lần chạy vừa xong, kéo xuống mục **Artifacts**, bấm **HomeKara-apk**.
   - Bạn nhận được một file zip; giải nén ra là có `HomeKara.apk`.

Nếu build báo ✘ đỏ: bấm vào bước bị lỗi, chép khoảng 30 dòng cuối gửi cho Claude để sửa.

### Cách B: build bằng Android Studio trên máy tính

1. Cài **Android Studio** (https://developer.android.com/studio).
2. Chọn **Open**, rồi chọn thư mục `HomeKara` đã giải nén.
3. Chờ dòng "Gradle sync" ở dưới cùng chạy xong. Lần đầu mất 5–20 phút vì phải tải thư viện.
4. Vào menu **Build › Build App Bundle(s) / APK(s) › Build APK(s)**.
5. Khi hiện thông báo, bấm **locate**. File nằm ở `app\build\outputs\apk\debug\app-debug.apk`; đổi tên thành `HomeKara.apk` cho dễ nhớ.

Cách khác: mở **Terminal** trong Android Studio rồi gõ `gradlew.bat assembleRelease`. File ra ở `app\build\outputs\apk\release\app-release.apk`.

---

## Phần 2 — Nạp APK vào SmartBox 2

### Chuẩn bị chung (một lần)

Trên box, bật cài app ngoài cửa hàng: vào **Cài đặt** (Settings) → **Bảo mật** (Security) → bật **Nguồn không xác định** (Unknown sources) → **OK**.

> Nếu giao diện VNPT không hiện mục này: tìm biểu tượng **Cài đặt** hoặc **Settings** (bánh răng) trong danh sách Ứng dụng để vào cài đặt Android gốc. Nếu vẫn không có, dùng Cách 2 bên dưới (ADB).

### Cách 1 — Bằng USB hoặc thẻ nhớ (dễ nhất)

1. Chép `HomeKara.apk` vào USB (định dạng FAT32) hoặc thẻ microSD.
2. Cắm vào cổng USB của box.
3. Trên box, mở ứng dụng quản lý tệp, thường tên **File Browser**, **Trình quản lý tệp**, **Explorer** hoặc **Media Center**.
4. Vào thư mục USB, chọn `HomeKara.apk`, bấm **Cài đặt**, rồi bấm **Mở**.

Nếu box không có ứng dụng quản lý tệp: dùng Cách 2 để cài HomeKara trực tiếp.

### Cách 2 — Bằng ADB qua mạng LAN (tiện cho những lần cài lại)

**Trên box:**

1. Vào **Cài đặt › Giới thiệu** (About), bấm vào dòng **Số bản dựng** (Build number) **7 lần** liên tiếp cho tới khi hiện "Bạn đã là nhà phát triển".
2. Quay lại Cài đặt, vào **Tuỳ chọn nhà phát triển** (Developer options), bật **Gỡ lỗi USB** (USB debugging) và **ADB qua mạng** (nếu có mục này).
3. Xem địa chỉ IP của box trong **Cài đặt › Mạng**, ví dụ `192.168.1.25`. Màn hình chính của HomeKara cũng hiện IP này.

**Trên máy tính Windows:**

1. Tải **SDK Platform-Tools for Windows**: https://developer.android.com/tools/releases/platform-tools. Giải nén ra, ví dụ vào `C:\platform-tools`.
2. Chép `HomeKara.apk` vào cùng thư mục `C:\platform-tools`.
3. Mở thư mục đó, gõ `cmd` vào thanh địa chỉ rồi Enter để mở cửa sổ lệnh.
4. Gõ lần lượt (thay IP bằng IP của box):

   ```
   adb connect 192.168.1.25:5555
   adb install -r HomeKara.apk
   adb shell am start -n vn.homekara.box/.ui.HomeActivity
   ```

5. Nếu TV hiện hộp thoại "Cho phép gỡ lỗi USB?", chọn **Luôn cho phép**, bấm OK, rồi chạy lại lệnh `adb install`.
6. Thấy dòng `Success` là xong.

> `adb connect` báo *failed* hoặc *refused*: kiểm tra máy tính và box cùng một mạng, và đã bật ADB trên box. Một số firmware VNPT chỉ mở ADB sau khi khởi động lại box.

### Cách 3 — Tải qua trình duyệt của box

1. Trên máy tính có Python, mở cửa sổ lệnh trong thư mục chứa APK, gõ `python -m http.server 8000`.
2. Trên box, mở trình duyệt và vào `http://<IP-máy-tính>:8000/HomeKara.apk`.
3. Mở file vừa tải và chọn **Cài đặt**.

### Kiểm tra cài đặt

Biểu tượng micro màu vàng **HomeKara** sẽ có trong mục **Ứng dụng** của box. Có thể ghim nó ra màn hình chính của VNPT để mở nhanh.

---

## Phần 3 — Lần đầu mở app

1. **Kiểm tra hệ thống:** vào **Cài đặt › Kiểm tra hệ thống**, bấm OK. Sau khoảng 10–30 giây bạn sẽ thấy:
   - ✔ Kết nối HTTPS tới YouTube
   - ✔ Tìm kiếm: … bài
   - ✔ Lấy link video
   - ✔ Có luồng H.264 phù hợp

   Đủ 4 dấu ✔ là box chạy được trọn vẹn. Có dấu ✘ thì xem Phần 5.
2. **Tìm bài:** dùng bàn phím ảo, gõ tên bài không cần dấu (ví dụ `dem lanh`), rồi bấm **Tìm**. Bấm OK trên một bài để chọn **Thêm vào hàng chờ**, **Hát ngay**, **Ưu tiên** hoặc **Yêu thích**. Có thể cắm bàn phím USB để gõ nhanh hơn.
3. **Bài hát phát ở đâu:** khi bạn thêm bài hoặc chọn **Hát ngay**, video phát trong **khung nhỏ ở góc phải** màn hình chính, nên bạn vẫn chọn thêm bài được. Muốn xem **toàn màn hình**, di chuyển tới khung video đó rồi bấm OK (hoặc nhấp chuột / chạm vào khung). Ở màn hình chính, CH+ / CH− vẫn đổi tone được.

   **Phím remote ở màn hình hát toàn màn hình:**

   | Phím | Chức năng |
   |---|---|
   | OK, ◄, ► (hoặc chạm vào màn hình) | Hiện thanh nút điều khiển: tone −/+, tạm dừng, bài kế, tắt lời, chọn thêm bài |
   | ▲ / ▼ (hoặc CH+ / CH−) khi thanh nút đang ẩn | Tăng / giảm tone ngay |
   | 0 | Về tone gốc |
   | 5 | Tắt / bật lời ca sĩ |
   | Menu | Xem hàng chờ |
   | Play/Pause, Next trên remote (nếu có) | Tạm dừng / bài kế |
   | Back | Ẩn thanh nút; bấm lần nữa để về trang chính (nhạc vẫn chạy trong khung nhỏ) |

   Thanh nút tự ẩn sau 8 giây khi đang hát.
   Nếu remote VNPT không có phím nào trong số này: vào **Cài đặt › Gán phím remote** để gán lại.
4. **Chọn bài bằng điện thoại:** điện thoại bắt cùng Wi‑Fi với box, mở camera quét mã QR ở góc phải màn hình chính, hoặc gõ địa chỉ hiện dưới mã (ví dụ `192.168.1.25:8686`). Không cần cài app trên điện thoại.
5. **Âm thanh và micro:** box không có cổng micro. Hãy nối loa/amply qua HDMI (TV) hoặc cổng AV, rồi cắm micro vào amply karaoke.
6. **Mạng:** nên dùng **dây mạng LAN**. Wi‑Fi 2.4 GHz của box dễ làm video 720p bị giật.

---

## Phần 4 — Cập nhật khi YouTube thay đổi

YouTube thỉnh thoảng đổi cách hoạt động. Khi đó app có thể không tìm được bài hoặc không phát được, và cần build bản mới với thư viện NewPipeExtractor mới hơn.

1. Xem số phiên bản mới nhất tại https://github.com/TeamNewPipe/NewPipeExtractor/releases, ví dụ `v0.26.6`.
2. Trên GitHub, mở file `app/build.gradle.kts`, bấm biểu tượng bút chì để sửa:
   - Dòng `NewPipeExtractor:v0.26.5` đổi thành số mới.
   - `versionCode = 1` tăng lên `2`, và `versionName = "1.0.0"` đổi thành `"1.0.1"`.
   - Bấm **Commit changes**.
3. Tạo bản phát hành:
   - Vào **Releases › Draft a new release**.
   - Ô **Choose a tag** gõ `v1.0.1`, chọn **Create new tag**.
   - Bấm **Publish release**.
4. Chờ tab Actions build xong (khoảng 10 phút). Bản phát hành sẽ có `HomeKara.apk` và `update.json`.
5. Lần tới mở HomeKara, box tự hỏi **"Có bản mới 1.0.1"**. Bấm **Cập nhật** rồi **Cài đặt**. Cũng có thể vào **Cài đặt › Kiểm tra cập nhật ngay**.

> Mọi bản build đều ký cùng một khoá (`keystore/homekara.jks`), nên bản mới cài đè lên bản cũ mà không mất bài yêu thích, lịch sử hay tone đã lưu.

---

## Phần 5 — Xử lý sự cố

| Hiện tượng | Cách xử lý |
|---|---|
| Cài APK báo "Ứng dụng chưa được cài đặt" | Gỡ bản HomeKara cũ (nếu có, ký bằng khoá khác) rồi cài lại. Kiểm tra đã bật Nguồn không xác định. |
| Kiểm tra hệ thống: ✘ Kết nối HTTPS | Kiểm tra mạng của box (mở thử trình duyệt). Kiểm tra ngày giờ của box: sai ngày làm HTTPS hỏng. |
| ✘ Tìm kiếm hoặc ✘ Lấy link video | YouTube đã thay đổi: cập nhật theo Phần 4. Hoặc dùng máy chủ phân giải dự phòng (bên dưới). |
| Video giật | Cài đặt › Chất lượng video → 480p. Dùng dây mạng LAN. |
| Có tiếng mà không có hình | Báo lại cho Claude, kèm log lấy bằng lệnh `adb logcat -d > log.txt`. |
| Phím remote không tác dụng | Cài đặt › Gán phím remote. |
| Điện thoại không mở được trang chọn bài | Điện thoại và box phải cùng mạng. Tắt "Wi‑Fi khách / cách ly thiết bị" trên modem. |

### Máy chủ phân giải dự phòng

Dùng khi box không tự lấy được dữ liệu YouTube. Cần một máy tính hoặc NAS bật trong nhà.

1. Cài Python 3 trên máy đó.
2. Mở cửa sổ lệnh trong thư mục `resolver-server` rồi gõ:

   ```
   pip install -r requirements.txt
   python app.py
   ```

   Nếu dùng Docker: `docker build -t homekara-resolver resolver-server`, rồi `docker run -d --restart=always -p 8000:8000 homekara-resolver`.
3. Trên box, vào **Cài đặt › Máy chủ phân giải**, điền `http://<IP-máy-đó>:8000`.

Video vẫn tải thẳng từ YouTube về box; máy đó chỉ làm việc lấy link. Nếu sau này YouTube làm hỏng máy chủ, gõ `pip install -U yt-dlp` để cập nhật.
