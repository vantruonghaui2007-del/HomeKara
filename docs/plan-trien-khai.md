# HomeKara — Ứng dụng Karaoke YouTube cho VNPT SmartBox 2 — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Một APK Android chạy trên VNPT SmartBox 2 (Amlogic S805, Android 4.4.2) cho phép tìm và hát karaoke từ YouTube, điều khiển bằng remote hồng ngoại, có tăng/giảm tone, hàng chờ bài hát và điều khiển từ điện thoại.

**Architecture:** App native Kotlin, một tiến trình. Tìm kiếm và lấy link stream YouTube bằng NewPipeExtractor ngay trên box (không cần API key); phát bằng Media3 ExoPlayer 1.4.1 (bản cuối còn hỗ trợ API 19) với video H.264 + audio AAC ghép lại, đổi tone bằng `PlaybackParameters.pitch` (bộ Sonic có sẵn, không đổi tốc độ). Lớp `StreamResolver` là giao diện để có thể thay bằng máy chủ phân giải riêng (yt-dlp) nếu trích xuất trên box không chạy được hoặc bị YouTube làm hỏng.

**Tech Stack:** Kotlin 1.9.24, AGP 8.5.x, compileSdk 34 / minSdk 19 / targetSdk 28, Java 11 + core library desugaring (`desugar_jdk_libs_nio` 2.1.2), legacy multidex, Media3 ExoPlayer 1.4.1, NewPipeExtractor (bản release mới nhất tại thời điểm làm Task 0), OkHttp 3.12.13, Conscrypt-android 2.5.2, NanoHTTPD 2.3.1, ZXing core 3.5.3, Glide 4.16.0, SQLiteOpenHelper (không dùng Room), JUnit 4.13.2, androidx.test runner 1.5.2.

**Spec:** Yêu cầu của chủ dự án trong hội thoại ngày 2026-10-23 (tóm tắt tại mục "Yêu cầu" dưới đây). Không có tài liệu spec riêng.

## Yêu cầu (spec tóm tắt)

1. Lấy nguồn video karaoke trực tiếp từ YouTube.
2. Có các tính năng cơ bản của app chọn bài karaoke: tìm bài, danh sách chờ, ưu tiên bài, bỏ qua, yêu thích, lịch sử.
3. Tăng/giảm tone nhạc.
4. Tương thích VNPT SmartBox 2 (`vnpt_smb_v2_aml`, Android 4.4.2, kernel 3.10.33, S805 Cortex-A5 ×4, RAM 1 hoặc 2 GB, Wi‑Fi 2.4 GHz / LAN 100 Mbps, HDMI, 2×USB 2.0, microSD, remote IR) và có hướng dẫn nạp ứng dụng.
5. Tính năng thông minh bổ sung (do người lập kế hoạch chọn): nhớ tone theo từng bài, nhận diện "Tone Nam / Tone Nữ / Song ca / Beat" từ tiêu đề, gợi ý từ khoá khi gõ, chọn bài từ điện thoại qua mạng LAN (quét QR), tắt lời ca sĩ (vocal cut) cho video không phải beat, tự sang bài kế, tự cập nhật app.

## Global Constraints

- `minSdk = 19`. Mọi dependency phải có minSdk ≤ 19; manifest merger sẽ báo lỗi nếu vi phạm — **không** dùng `tools:overrideLibrary` để lách.
- Ghim phiên bản: Media3 `1.4.1` (1.5.x bỏ API 19), OkHttp `3.12.13` (4.x cần API 21), Conscrypt `2.5.2`, androidx.test runner `1.5.2`.
- `coreLibraryDesugaringEnabled = true` với `com.android.tools:desugar_jdk_libs_nio:2.1.2` (NewPipeExtractor yêu cầu khi minSdk < 33).
- `multiDexEnabled = true` + `androidx.multidex:multidex:2.0.1`; `Application` kế thừa `MultiDexApplication`.
- APK phải ký **v1 (JAR signing)** — Android 4.4 không hiểu chữ ký v2/v3. `enableV1Signing = true`.
- Chỉ chọn video codec `avc1` (H.264). S805 không giải mã phần cứng VP9/AV1.
- Độ phân giải mặc định tối đa `720p`; cài đặt cho phép `480p / 720p / 1080p`.
- Tone: số nguyên bán cung trong `[-6, +6]`; hệ số pitch = `2^(semitones/12)`; tốc độ luôn `1.0f`.
- Bộ đệm ExoPlayer: min `15_000` ms, max `30_000` ms, bắt đầu phát sau `2_500` ms, phát lại sau rebuffer `5_000` ms (giới hạn RAM 1 GB).
- `android:largeHeap="true"`; ảnh thumbnail tải ở kích thước ≤ 320×180.
- Mọi kết nối HTTPS đi qua `HttpClients.okHttp` (Conscrypt + chứng chỉ gốc đóng gói sẵn). Không dùng `HttpURLConnection` trực tiếp.
- Toàn bộ UI dùng được chỉ bằng remote: D‑pad, OK, Back, Menu. Mọi view tương tác phải `focusable` và có trạng thái focus nhìn rõ trên TV (viền ≥ 3dp, phóng 1.05).
- Chữ giao diện tiếng Việt, cỡ tối thiểu `18sp` trên màn hình 1080p.
- Package: `vn.homekara.box`. Tên hiển thị: `HomeKara`.
- Cổng điều khiển từ điện thoại: `8686`.

## Review Focus

1. **Video không phát được** (bị chặn vùng, giới hạn tuổi, đã xoá, livestream, không có luồng H.264): app phải hiện thông báo ngắn và tự sang bài kế trong hàng chờ, không treo màn đen. → test ở Task 3 (`selectReturnsNullWhenNoAvcAndNoProgressive`) và Task 10 (`unplayableSongIsSkippedAndNextStarts`).
2. **Link stream hết hạn / lỗi 403 giữa bài** (link googlevideo hết hạn sau vài giờ; bài trong hàng chờ để lâu): phân giải link ngay trước khi phát, không lúc thêm vào hàng chờ; gặp HTTP 403 thì phân giải lại đúng 1 lần rồi phát tiếp từ vị trí cũ. → test ở Task 5 (`http403TriggersSingleReResolveAtSamePosition`).
3. **Mất điện / rút nguồn đột ngột** (box gia đình thường bị rút điện): hàng chờ, yêu thích, tone đã lưu phải còn nguyên khi bật lại. → test ở Task 7 (`queueSurvivesReopen`).
4. **Tone khi chuyển bài, tua, tạm dừng**: tone giữ nguyên khi tua/tạm dừng; khi sang bài mới thì áp tone đã lưu của bài đó (hoặc 0 nếu chưa có). → test ở Task 5 (`toneKeptAcrossSeekAndPause`) và Task 10 (`savedToneAppliedOnSongStart`).
5. **Nhiều điện thoại cùng thêm bài / thêm trùng**: thêm đồng thời không làm mất bài; bài đã có trong hàng chờ thì không thêm lần hai mà báo "Bài đã có trong danh sách". → test ở Task 8 (`addDuplicateIsRejected`) và Task 11 (`concurrentAddsAllLand`).

## Rủi ro chính & cách xử lý

- **Trích xuất YouTube trên Android 4.4 có thể không chạy** (NewPipeExtractor cần Java 11 API, Rhino JS để giải mã chữ ký, TLS hiện đại). Task 0 là cổng quyết định: nếu không đạt trên box thật, dùng nhánh B — máy chủ phân giải nhỏ chạy yt-dlp trên PC/NAS trong nhà hoặc VPS (Task 12b). Video vẫn tải thẳng từ máy chủ YouTube; chỉ bước lấy link là qua máy chủ.
- **Chứng chỉ gốc cũ trên Android 4.4**: hệ thống thiếu các CA mới (ví dụ ISRG Root X1, GTS Root R1–R4). Đóng gói sẵn chứng chỉ gốc trong `res/raw` và gộp với kho hệ thống (Task 1).
- **YouTube thay đổi định dạng thường xuyên** làm hỏng trích xuất: cần cập nhật NewPipeExtractor và phát APK mới. Task 12a làm cơ chế tự cập nhật.
- **Điều khoản YouTube**: phát video ngoài trình phát chính thức của YouTube trái với Điều khoản dịch vụ của YouTube. Ứng dụng này chỉ phù hợp dùng cá nhân trong gia đình, không phát hành công khai hay kinh doanh. Trình phát nhúng chính thức (IFrame) không dùng được vì WebView của Android 4.4 quá cũ và không cho truy cập luồng âm thanh để đổi tone.
- **Mã phím remote VNPT chưa biết**: Task 10 có màn hình "Học phím" ghi lại keycode để gán lại.

## Cấu trúc file

```
settings.gradle.kts, build.gradle.kts, gradle/libs.versions.toml
app/build.gradle.kts
app/proguard-rules.pro
app/src/main/AndroidManifest.xml
app/src/main/res/raw/  ca_isrg_root_x1.pem, ca_isrg_root_x2.pem, ca_gts_root_r1..r4.pem, ca_globalsign_root_r4.pem
app/src/main/assets/remote/index.html          — trang điều khiển trên điện thoại
app/src/main/java/vn/homekara/box/
  App.kt                                      — Application: cài Conscrypt, khởi tạo NewPipe, DB
  net/HttpClients.kt                          — OkHttp + TrustManager gộp CA
  net/OkHttpNewPipeDownloader.kt              — cầu nối NewPipe ↔ OkHttp
  domain/Song.kt, domain/ToneTag.kt
  search/QueryBuilder.kt, search/ToneTagParser.kt, search/SuggestionClient.kt
  youtube/YoutubeSearchService.kt
  youtube/StreamResolver.kt                   — interface + ResolvedStreams
  youtube/NewPipeStreamResolver.kt
  youtube/RemoteStreamResolver.kt             — nhánh B (Task 12b)
  player/StreamSelector.kt
  player/Tone.kt                              — clamp + hệ số pitch
  player/VocalCutAudioProcessor.kt
  player/KaraokePlayer.kt                     — bọc ExoPlayer
  data/KaraokeDb.kt, data/SongStore.kt        — yêu thích, lịch sử, tone đã lưu, hàng chờ
  queue/SongQueue.kt
  ui/HomeActivity.kt, ui/TvKeyboardView.kt, ui/SongAdapter.kt, ui/QueuePanel.kt
  ui/PlayerActivity.kt, ui/PlayerHud.kt, ui/KeyBindings.kt, ui/KeyLearnActivity.kt
  ui/SettingsActivity.kt
  remote/PhoneRemoteServer.kt, remote/QrCode.kt, remote/NetworkInfo.kt
  update/UpdateChecker.kt
app/src/test/java/vn/homekara/box/...          — test JVM thuần
app/src/androidTest/java/vn/homekara/box/...   — test trên emulator API 19 / box thật
resolver-server/ (chỉ nhánh B)  app.py, requirements.txt, Dockerfile
docs/INSTALL.md
spike/ (Task 0, bỏ sau khi xong)
```

Môi trường test thiết bị: emulator `system-images;android-19;default;x86` cho `androidTest`, và box thật qua `adb connect <IP-box>:5555`.

---

### Task 0: Spike khả thi trên box thật (cổng quyết định)

Mục tiêu: trả lời 4 câu hỏi trên chính chiếc SmartBox 2 trước khi viết app thật. Code trong `spike/` là code bỏ đi, không cần test.

**Files:**
- Create: `spike/` (một project Android tối thiểu cùng cấu hình Global Constraints)
- Create: `docs/spike-results.md`

- [ ] **Step 1: Bật ADB trên box và kết nối**

Settings → About → bấm "Build number" 7 lần → Developer options → bật USB debugging / ADB over network. Trên PC: `adb connect <IP-box>:5555` rồi `adb shell getprop ro.product.model`.
Expected: in ra `vnpt_smb_v2_aml` (hoặc model tương ứng). Ghi lại `adb shell cat /proc/meminfo | head -1` để biết RAM 1 hay 2 GB.

- [ ] **Step 2: Kiểm tra TLS** — spike gọi `GET https://www.youtube.com/` và `GET https://rr1---sn-...googlevideo.com` (link lấy ở Step 3) qua OkHttp 3.12.13 + Conscrypt 2.5.2 + CA đóng gói.
Expected: HTTP 200, log ghi `TLSv1.3` hoặc `TLSv1.2`.

- [ ] **Step 3: Kiểm tra NewPipeExtractor** — spike gọi `ServiceList.YouTube.getSearchExtractor("noi nay co anh karaoke")` và `StreamInfo.getInfo(...)` cho kết quả đầu tiên.
Expected: ≥ 10 kết quả; có ít nhất một video-only stream `avc1` ≤ 720p và một audio stream `m4a`. Ghi thời gian lấy StreamInfo (mục tiêu ≤ 6 s trên S805).

- [ ] **Step 4: Kiểm tra phát + đổi tone** — spike phát `MergingMediaSource` (video avc1 720p + audio m4a) bằng Media3 1.4.1, đặt `PlaybackParameters(1f, 2^(3/12))`.
Expected: phát mượt ≥ 2 phút, không rớt hình (`adb shell top` CPU tiến trình < 70%), giọng nghe cao hơn rõ rệt, tốc độ không đổi.

- [ ] **Step 5: Ghi kết quả và chọn nhánh** vào `docs/spike-results.md`: RAM, thời gian trích xuất, CPU khi phát, keycode các nút remote (dùng `adb shell getevent -l` khi bấm).
Quyết định: Step 2–4 đều đạt → **Nhánh A** (bỏ Task 12b). Step 3 không đạt → **Nhánh B** (làm Task 12b trước Task 4, `NewPipeStreamResolver` chỉ dùng cho tìm kiếm nếu tìm kiếm vẫn chạy; nếu không thì tìm kiếm cũng qua máy chủ). Step 2 hoặc 4 không đạt → dừng, báo lại chủ dự án.

- [ ] **Step 6: Commit**

```bash
git add spike docs/spike-results.md
git commit -m "chore: feasibility spike on SmartBox 2"
```

---

### Task 1: Khung dự án + lớp mạng TLS cho Android 4.4

**Files:**
- Create: `settings.gradle.kts`, `build.gradle.kts`, `gradle/libs.versions.toml`, `app/build.gradle.kts`, `app/proguard-rules.pro`, `app/src/main/AndroidManifest.xml`
- Create: `app/src/main/java/vn/homekara/box/App.kt`, `net/HttpClients.kt`
- Create: `app/src/main/res/raw/ca_*.pem`
- Test: `app/src/androidTest/java/vn/homekara/box/net/HttpClientsTest.kt`

**Interfaces:**
- Produces: `object HttpClients { fun init(context: Context); val okHttp: OkHttpClient }`; `class App : MultiDexApplication` gọi `Security.insertProviderAt(Conscrypt.newProvider(), 1)` rồi `HttpClients.init(this)` trong `onCreate`.

- [ ] **Step 1: Viết test thất bại**

```kotlin
@RunWith(AndroidJUnit4::class)
class HttpClientsTest {
    @Test fun youtubeHomeReturns200() {
        val r = HttpClients.okHttp.newCall(Request.Builder().url("https://www.youtube.com/").build()).execute()
        assertEquals(200, r.code())
    }
    @Test fun letsEncryptSiteTrusted() { // CA ISRG không có sẵn trên 4.4
        val r = HttpClients.okHttp.newCall(Request.Builder().url("https://valid-isrgrootx1.letsencrypt.org/").build()).execute()
        assertEquals(200, r.code())
    }
    @Test fun negotiatesTls12OrHigher() {
        val r = HttpClients.okHttp.newCall(Request.Builder().url("https://www.google.com/").build()).execute()
        assertTrue(r.handshake()!!.tlsVersion() in setOf(TlsVersion.TLS_1_2, TlsVersion.TLS_1_3))
    }
}
```

- [ ] **Step 2: Chạy test trên emulator API 19** — `./gradlew connectedDebugAndroidTest --tests '*HttpClientsTest'`
Expected: FAIL (HttpClients chưa tồn tại / lỗi chứng chỉ).

- [ ] **Step 3: Cài đặt build + `HttpClients`**

`app/build.gradle.kts` theo đúng Global Constraints (minSdk 19, multidex, desugaring nio, v1 signing, Java 11). `HttpClients.init`: tạo `KeyStore` chứa CA hệ thống (`AndroidCAStore`) + mọi file `R.raw.ca_*`, dựng `X509TrustManager` từ đó, `SSLContext.getInstance("TLS", "Conscrypt")`, `ConnectionSpec.MODERN_TLS` với TLS 1.3/1.2, timeout connect 10 s / read 20 s, User‑Agent của trình duyệt desktop. Manifest: quyền `INTERNET`, `ACCESS_NETWORK_STATE`, `ACCESS_WIFI_STATE`, `WRITE_EXTERNAL_STORAGE` (cho cập nhật APK), `android:largeHeap="true"`, activity `HomeActivity` với `MAIN` + `LAUNCHER` (Android 4.4 không có LEANBACK_LAUNCHER) và `android:screenOrientation="landscape"`.

- [ ] **Step 4: Chạy lại test** — cùng lệnh. Expected: PASS 3/3. Chạy `./gradlew assembleDebug` không có lỗi manifest merger về minSdk.

- [ ] **Step 5: Commit**

```bash
git add .
git commit -m "feat: project skeleton for API 19 with Conscrypt TLS and bundled CA roots"
```

---

### Task 2: Mô hình bài hát, tạo truy vấn và nhận diện tone từ tiêu đề

**Files:**
- Create: `domain/Song.kt`, `domain/ToneTag.kt`, `search/QueryBuilder.kt`, `search/ToneTagParser.kt`
- Test: `app/src/test/java/vn/homekara/box/search/QueryBuilderTest.kt`, `ToneTagParserTest.kt`

**Interfaces:**
- Produces:
  - `data class Song(val videoId: String, val title: String, val channel: String, val durationSec: Int, val thumbnailUrl: String)`
  - `enum class ToneTag { MALE, FEMALE, DUET, BEAT }`
  - `enum class SearchFilter(val keyword: String?) { ALL(null), BEAT("beat"), MALE("tone nam"), FEMALE("tone nữ"), DUET("song ca") }`
  - `object QueryBuilder { fun build(userText: String, filter: SearchFilter): String }`
  - `object ToneTagParser { fun parse(title: String): Set<ToneTag> }`

- [ ] **Step 1: Viết test thất bại**

```kotlin
class QueryBuilderTest {
    @Test fun appendsKaraoke() = assertEquals("noi nay co anh karaoke", QueryBuilder.build("  Noi nay co anh ", SearchFilter.ALL))
    @Test fun doesNotDuplicateKaraoke() = assertEquals("noi nay co anh karaoke", QueryBuilder.build("noi nay co anh Karaoke", SearchFilter.ALL))
    @Test fun appendsFilterKeyword() = assertEquals("dem lanh karaoke tone nữ", QueryBuilder.build("dem lanh", SearchFilter.FEMALE))
    @Test fun blankStaysBlank() = assertEquals("", QueryBuilder.build("   ", SearchFilter.BEAT))
}
class ToneTagParserTest {
    @Test fun male() = assertEquals(setOf(ToneTag.MALE), ToneTagParser.parse("Đêm Lạnh Karaoke Tone Nam | Nhạc Sống"))
    @Test fun femaleWithoutDiacritics() = assertEquals(setOf(ToneTag.FEMALE), ToneTagParser.parse("Dem Lanh Karaoke TONE NU"))
    @Test fun duetAndBeat() = assertEquals(setOf(ToneTag.DUET, ToneTag.BEAT), ToneTagParser.parse("Song Ca - Beat Chuẩn"))
    @Test fun noTag() = assertEquals(emptySet<ToneTag>(), ToneTagParser.parse("Nơi Này Có Anh Official MV"))
    @Test fun nuInsideWordIsNotFemale() = assertEquals(emptySet<ToneTag>(), ToneTagParser.parse("Karaoke Nụ Cười"))
}
```

- [ ] **Step 2: Chạy** `./gradlew testDebugUnitTest --tests '*QueryBuilderTest' --tests '*ToneTagParserTest'` — Expected: FAIL (chưa có lớp).

- [ ] **Step 3: Cài đặt.** `ToneTagParser` bỏ dấu tiếng Việt bằng `java.text.Normalizer` (NFD, xoá `\p{Mn}`, `đ→d`), chữ thường, rồi khớp từ nguyên vẹn bằng `\b`: `tone nam`/`giong nam`→MALE, `tone nu`/`giong nu`→FEMALE, `song ca`/`duet`→DUET, `beat`→BEAT. `QueryBuilder` gộp khoảng trắng, chữ thường, thêm `karaoke` nếu chưa có (so khớp không phân biệt hoa thường), rồi thêm `filter.keyword`.

- [ ] **Step 4: Chạy lại** — Expected: PASS 9/9.

- [ ] **Step 5: Commit** — `git commit -am "feat: song model, karaoke query builder, tone tag parser"`

---

### Task 3: Chọn luồng phát phù hợp với S805

**Files:**
- Create: `youtube/StreamResolver.kt` (chỉ kiểu dữ liệu + interface), `player/StreamSelector.kt`
- Test: `app/src/test/java/vn/homekara/box/player/StreamSelectorTest.kt`

**Interfaces:**
- Produces:
  - `data class StreamCandidate(val url: String, val kind: Kind, val codec: String, val height: Int, val bitrate: Int) { enum class Kind { VIDEO_ONLY, AUDIO_ONLY, PROGRESSIVE } }`
  - `sealed class PlayableStreams { data class Split(val videoUrl: String, val audioUrl: String) : PlayableStreams(); data class Progressive(val url: String) : PlayableStreams() }`
  - `object StreamSelector { fun select(candidates: List<StreamCandidate>, maxHeight: Int): PlayableStreams? }`
  - `interface StreamResolver { fun resolve(videoId: String): List<StreamCandidate> }` (chạy trên luồng nền, ném `UnplayableException(reason: String)` khi video không xem được)

- [ ] **Step 1: Viết test thất bại**

```kotlin
class StreamSelectorTest {
    private fun v(h: Int, codec: String = "avc1.4d401f", br: Int = h * 1000) = StreamCandidate("v$h$codec", VIDEO_ONLY, codec, h, br)
    private fun a(codec: String, br: Int) = StreamCandidate("a$codec$br", AUDIO_ONLY, codec, 0, br)
    @Test fun picksHighestAvcAtOrBelowMax() =
        assertEquals(Split("v720avc1.4d401f", "amp4a.40.2128000"),
            StreamSelector.select(listOf(v(1080), v(720), v(480), v(1440, "vp9"), a("mp4a.40.2", 128000), a("opus", 160000)), 720))
    @Test fun ignoresVp9AndAv1EvenIfHigher() =
        assertEquals("v480avc1.4d401f", (StreamSelector.select(listOf(v(720, "vp9"), v(720, "av01.0.05M.08"), v(480), a("mp4a.40.2", 128000)), 720) as Split).videoUrl)
    @Test fun prefersAacOverOpus() =
        assertTrue((StreamSelector.select(listOf(v(720), a("opus", 160000), a("mp4a.40.2", 48000)), 720) as Split).audioUrl.startsWith("amp4a"))
    @Test fun fallsBackToProgressiveWhenNoSplit() =
        assertEquals(Progressive("p"), StreamSelector.select(listOf(StreamCandidate("p", PROGRESSIVE, "avc1.42001E", 360, 500000), v(720, "vp9")), 720))
    @Test fun selectReturnsNullWhenNoAvcAndNoProgressive() =
        assertNull(StreamSelector.select(listOf(v(720, "vp9"), a("opus", 160000)), 720))
}
```

- [ ] **Step 2: Chạy** `./gradlew testDebugUnitTest --tests '*StreamSelectorTest'` — Expected: FAIL.
- [ ] **Step 3: Cài đặt `StreamSelector.select`.** Video: lọc `codec.startsWith("avc1")` và `height ≤ maxHeight`, chọn height lớn nhất rồi bitrate lớn nhất. Audio: chỉ `mp4a`, bitrate lớn nhất. Có cả hai → `Split`; không thì `PROGRESSIVE` có `avc1` và height lớn nhất ≤ maxHeight → `Progressive`; không thì `null`.
- [ ] **Step 4: Chạy lại** — Expected: PASS 5/5.
- [ ] **Step 5: Commit** — `git commit -am "feat: H.264-only stream selection for S805"`

---

### Task 4: Nguồn YouTube — tìm kiếm, gợi ý, phân giải luồng (Nhánh A)

**Files:**
- Create: `net/OkHttpNewPipeDownloader.kt`, `youtube/YoutubeSearchService.kt`, `youtube/NewPipeStreamResolver.kt`, `search/SuggestionClient.kt`
- Modify: `App.kt` (gọi `NewPipe.init(OkHttpNewPipeDownloader(HttpClients.okHttp), Localization("vi", "VN"), ContentCountry("VN"))`)
- Modify: `app/proguard-rules.pro` (keep rules của NewPipeExtractor cho `org.mozilla.javascript.**`, `org.mozilla.classfile.ClassFileWriter`)
- Test: `app/src/androidTest/java/vn/homekara/box/youtube/YoutubeLiveTest.kt` (cần mạng; gắn `@LargeTest`)

**Interfaces:**
- Consumes: `HttpClients.okHttp`, `Song`, `StreamCandidate`, `StreamResolver`, `QueryBuilder`
- Produces:
  - `class YoutubeSearchService { fun search(userText: String, filter: SearchFilter, page: Page? = null): SearchPage }` với `data class SearchPage(val songs: List<Song>, val next: Page?)` (`Page` là `org.schabi.newpipe.extractor.Page`); chỉ trả video (bỏ kênh, playlist, livestream, video < 60 s).
  - `class NewPipeStreamResolver : StreamResolver`
  - `class SuggestionClient { fun suggest(prefix: String): List<String> }` — gọi `https://suggestqueries.google.com/complete/search?client=firefox&ds=yt&hl=vi&q=<prefix>`, tối đa 8 gợi ý; lỗi mạng trả `emptyList()`.

- [ ] **Step 1: Viết test thất bại**

```kotlin
@LargeTest @RunWith(AndroidJUnit4::class)
class YoutubeLiveTest {
    @Test fun searchReturnsKaraokeVideos() {
        val page = YoutubeSearchService().search("dem lanh", SearchFilter.ALL)
        assertTrue(page.songs.size >= 10)
        assertTrue(page.songs.all { it.videoId.length == 11 && it.durationSec >= 60 })
    }
    @Test fun resolvedStreamsAreSelectable() {
        val id = YoutubeSearchService().search("dem lanh", SearchFilter.ALL).songs.first().videoId
        assertNotNull(StreamSelector.select(NewPipeStreamResolver().resolve(id), 720))
    }
    @Test fun deletedVideoThrowsUnplayable() {
        assertThrows(UnplayableException::class.java) { NewPipeStreamResolver().resolve("aaaaaaaaaaa") }
    }
    @Test fun suggestionsInVietnamese() = assertTrue(SuggestionClient().suggest("noi nay").isNotEmpty())
}
```

- [ ] **Step 2: Chạy** `./gradlew connectedDebugAndroidTest --tests '*YoutubeLiveTest'` — Expected: FAIL.
- [ ] **Step 3: Cài đặt.** `OkHttpNewPipeDownloader` hiện thực `org.schabi.newpipe.extractor.downloader.Downloader.execute(Request): Response` bằng OkHttp (giữ nguyên header, xử lý HTTP 429 bằng `ReCaptchaException`). `NewPipeStreamResolver.resolve` gọi `StreamInfo.getInfo(ServiceList.YouTube, "https://www.youtube.com/watch?v=$id")`, map `videoOnlyStreams`/`audioStreams`/`videoStreams` sang `StreamCandidate` (codec lấy từ `stream.codec`), bọc `ContentNotAvailableException`, `AgeRestrictedContentException`, `GeographicRestrictionException` thành `UnplayableException` với lý do tiếng Việt: "Video không còn tồn tại", "Video giới hạn độ tuổi", "Video bị chặn tại Việt Nam".
- [ ] **Step 4: Chạy lại** trên emulator rồi trên box (`adb -s <IP>:5555 ...`). Expected: PASS 4/4 trên cả hai.
- [ ] **Step 5: Commit** — `git commit -am "feat: YouTube search, suggestions and stream resolution via NewPipeExtractor"`

---

### Task 5: Trình phát karaoke + tăng/giảm tone

**Files:**
- Create: `player/Tone.kt`, `player/KaraokePlayer.kt`
- Test: `app/src/test/java/vn/homekara/box/player/ToneTest.kt`, `app/src/androidTest/java/vn/homekara/box/player/KaraokePlayerTest.kt`

**Interfaces:**
- Consumes: `StreamResolver`, `StreamSelector`, `PlayableStreams`, `HttpClients.okHttp`
- Produces:
  - `object Tone { const val MIN = -6; const val MAX = 6; fun clamp(s: Int): Int; fun pitchFactor(s: Int): Float }`
  - `class KaraokePlayer(context: Context, resolver: StreamResolver, maxHeight: () -> Int, vocalCut: VocalCutAudioProcessor)` với:
    - `val exo: ExoPlayer` (để gắn `PlayerView`)
    - `fun play(song: Song, semitones: Int)` — phân giải trên luồng nền, phát
    - `var semitones: Int` (set → clamp + áp `PlaybackParameters(1f, pitchFactor)`)
    - `fun toneUp(): Int`, `fun toneDown(): Int`, `fun resetTone(): Int`
    - `var listener: Listener?` với `interface Listener { fun onStarted(song: Song); fun onEnded(song: Song); fun onUnplayable(song: Song, reason: String) }`
    - `fun release()`

- [ ] **Step 1: Viết test thất bại**

```kotlin
class ToneTest {
    @Test fun zeroIsUnity() = assertEquals(1f, Tone.pitchFactor(0), 1e-6f)
    @Test fun octaveDoubles() = assertEquals(2f, Tone.pitchFactor(12), 1e-5f)
    @Test fun plusThree() = assertEquals(1.189207f, Tone.pitchFactor(3), 1e-5f)
    @Test fun minusTwo() = assertEquals(0.890899f, Tone.pitchFactor(-2), 1e-5f)
    @Test fun clampRange() { assertEquals(6, Tone.clamp(9)); assertEquals(-6, Tone.clamp(-7)) }
}
// androidTest, dùng FakeResolver trả 2 file mẫu trong androidTest/assets (video avc1 + audio m4a, 20 s) phục vụ qua MockWebServer của OkHttp 3.12
class KaraokePlayerTest {
    @Test fun toneAppliesPitchWithoutChangingSpeed() // toneUp() ×2 → exo.playbackParameters == (speed 1f, pitch pitchFactor(2))
    @Test fun toneKeptAcrossSeekAndPause()          // semitones=3, seekTo(10_000), pause, play → pitch vẫn = pitchFactor(3)
    @Test fun toneUpStopsAtMax()                    // gọi toneUp() 10 lần → semitones == 6
    @Test fun http403TriggersSingleReResolveAtSamePosition() // MockWebServer trả 403 cho đoạn thứ 2 → resolver.calls == 2, phát tiếp từ vị trí ±1 s; 403 lần nữa → onUnplayable
    @Test fun endedCallbackFires()                  // phát hết file 20 s → onEnded đúng 1 lần
}
```

(Viết đầy đủ thân test với `CountDownLatch` cho callback; các khẳng định đúng như comment.)

- [ ] **Step 2: Chạy** `./gradlew testDebugUnitTest --tests '*ToneTest'` và `connectedDebugAndroidTest --tests '*KaraokePlayerTest'` — Expected: FAIL.
- [ ] **Step 3: Cài đặt.** `pitchFactor = 2.0.pow(s / 12.0).toFloat()`. `KaraokePlayer`: `ExoPlayer.Builder` với `DefaultLoadControl` theo đúng con số trong Global Constraints, `OkHttpDataSource.Factory(HttpClients.okHttp)` (artifact `media3-datasource-okhttp:1.4.1`), `DefaultRenderersFactory` có override `buildAudioSink` để chèn `vocalCut` vào `DefaultAudioSink.Builder().setAudioProcessors(arrayOf(vocalCut))`. `Split` → `MergingMediaSource(ProgressiveMediaSource(video), ProgressiveMediaSource(audio))`; `Progressive` → một `ProgressiveMediaSource`. Mỗi lần `prepare` gọi lại `setPlaybackParameters` với tone hiện tại. Lỗi `HttpDataSource.InvalidResponseCodeException` code 403: nhớ `currentPosition`, resolve lại một lần, `seekTo` rồi phát; lần 403 thứ hai trong cùng bài → `onUnplayable(song, "Không tải được video")`. Phân giải chạy trên `Executors.newSingleThreadExecutor()`, kết quả đẩy về main thread bằng `Handler(Looper.getMainLooper())`; nếu `play()` mới được gọi trong lúc đang resolve thì bỏ kết quả cũ (dùng số thứ tự yêu cầu).
- [ ] **Step 4: Chạy lại** — Expected: PASS 5/5 + 5/5. Thử thủ công trên box: bài 720p, tone +3 và −3, CPU < 70% (`adb shell top -m 5`).
- [ ] **Step 5: Commit** — `git commit -am "feat: karaoke player with pitch shift and 403 recovery"`

---

### Task 6: Tắt lời ca sĩ (vocal cut)

Dành cho video karaoke vẫn còn giọng hát gốc. Cách làm khử kênh giữa: giọng hát thường nằm giữa hai kênh trái/phải, lấy hiệu L−R sẽ giảm giọng (kèm mất một phần bass và trống — chấp nhận được, có thể bật/tắt).

**Files:**
- Create: `player/VocalCutAudioProcessor.kt`
- Test: `app/src/test/java/vn/homekara/box/player/VocalCutAudioProcessorTest.kt`

**Interfaces:**
- Produces: `class VocalCutAudioProcessor : androidx.media3.common.audio.BaseAudioProcessor()` với `@Volatile var enabled: Boolean = false`. Chỉ xử lý PCM 16‑bit 2 kênh; định dạng khác thì `isActive` = false (cho qua).

- [ ] **Step 1: Viết test thất bại**

```kotlin
class VocalCutAudioProcessorTest {
    private fun run(p: VocalCutAudioProcessor, vararg s: Short): ShortArray { /* configure(44100, 2ch, PCM_16BIT), flush, queueInput, đọc output thành ShortArray */ }
    @Test fun centeredSignalIsCancelled() { val p = VocalCutAudioProcessor().apply { enabled = true }
        assertArrayEquals(shortArrayOf(0, 0, 0, 0), run(p, 1000, 1000, -500, -500)) }
    @Test fun sideSignalIsKeptOnBothChannels() { val p = VocalCutAudioProcessor().apply { enabled = true }
        assertArrayEquals(shortArrayOf(500, 500), run(p, 1000, 0)) }      // (L−R)/2 cho cả hai kênh
    @Test fun noClippingAtExtremes() { val p = VocalCutAudioProcessor().apply { enabled = true }
        assertArrayEquals(shortArrayOf(32767, 32767), run(p, Short.MAX_VALUE, Short.MIN_VALUE)) }
    @Test fun disabledIsPassThrough() { val p = VocalCutAudioProcessor()
        assertArrayEquals(shortArrayOf(1000, 200), run(p, 1000, 200)) }
    @Test fun monoInputIsInactive() { val p = VocalCutAudioProcessor().apply { enabled = true }
        p.configure(AudioProcessor.AudioFormat(44100, 1, C.ENCODING_PCM_16BIT)); assertFalse(p.isActive) }
}
```

- [ ] **Step 2: Chạy** `./gradlew testDebugUnitTest --tests '*VocalCutAudioProcessorTest'` — Expected: FAIL.
- [ ] **Step 3: Cài đặt.** Mẫu ra mỗi kênh = `((L − R) / 2)` tính bằng `Int` rồi kẹp về `[-32768, 32767]`. Khi `enabled = false` sao chép nguyên văn (processor vẫn active để bật/tắt tức thì không cần flush pipeline).
- [ ] **Step 4: Chạy lại** — Expected: PASS 5/5.
- [ ] **Step 5: Commit** — `git commit -am "feat: center-channel vocal cut audio processor"`

---

### Task 7: Lưu trữ — yêu thích, lịch sử, tone theo bài, hàng chờ

**Files:**
- Create: `data/KaraokeDb.kt`, `data/SongStore.kt`
- Test: `app/src/androidTest/java/vn/homekara/box/data/SongStoreTest.kt`

**Interfaces:**
- Consumes: `Song`
- Produces:
  - `class KaraokeDb(context: Context, name: String = "homekara.db") : SQLiteOpenHelper` — version 1; bảng `songs(video_id PK, title, channel, duration_sec, thumb)`, `favorites(video_id PK, added_at)`, `history(id PK AUTOINCREMENT, video_id, played_at)`, `tone_prefs(video_id PK, semitones)`, `queue(position INTEGER, video_id, added_by TEXT)`. Bật `PRAGMA journal_mode=WAL` (hỗ trợ trên 4.4 qua `enableWriteAheadLogging()`).
  - `class SongStore(db: KaraokeDb)`:
    - `fun setFavorite(song: Song, fav: Boolean)`, `fun isFavorite(videoId: String): Boolean`, `fun favorites(): List<Song>` (mới nhất trước)
    - `fun recordPlayed(song: Song)`, `fun history(limit: Int = 50): List<Song>` (mới nhất trước, không trùng), `fun mostPlayed(limit: Int = 20): List<Song>`
    - `fun savedTone(videoId: String): Int?`, `fun saveTone(videoId: String, semitones: Int)` (lưu 0 thì xoá dòng)
    - `fun saveQueue(items: List<QueueItem>)` (thay toàn bộ trong một transaction), `fun loadQueue(): List<QueueItem>`

- [ ] **Step 1: Viết test thất bại** (mỗi test dùng DB tên ngẫu nhiên, xoá ở `@After`)

```kotlin
@Test fun favoriteRoundTrip()        // setFavorite(s, true) → isFavorite == true, favorites() == [s]; setFavorite(s,false) → favorites() rỗng
@Test fun historyNewestFirstNoDuplicates() // played A, B, A → history() == [A, B]
@Test fun mostPlayedOrdersByCount()  // A×3, B×1 → mostPlayed() == [A, B]
@Test fun toneSavedAndCleared()      // saveTone(id, -2) → savedTone(id) == -2; saveTone(id, 0) → null
@Test fun queueSurvivesReopen()      // saveQueue([q1,q2,q3]); đóng DB; mở KaraokeDb cùng tên mới → loadQueue() == [q1,q2,q3] đúng thứ tự và addedBy
```

- [ ] **Step 2: Chạy** `./gradlew connectedDebugAndroidTest --tests '*SongStoreTest'` — Expected: FAIL.
- [ ] **Step 3: Cài đặt** `KaraokeDb` + `SongStore` (`QueueItem` định nghĩa ở Task 8 — làm Task 8 Step 3 phần data class trước, hoặc khai báo `data class QueueItem(val song: Song, val addedBy: String)` trong `queue/SongQueue.kt` ngay ở bước này).
- [ ] **Step 4: Chạy lại** — Expected: PASS 5/5.
- [ ] **Step 5: Commit** — `git commit -am "feat: SQLite store for favorites, history, tone prefs and queue"`

---

### Task 8: Hàng chờ bài hát

**Files:**
- Create: `queue/SongQueue.kt`
- Test: `app/src/test/java/vn/homekara/box/queue/SongQueueTest.kt`

**Interfaces:**
- Consumes: `Song`
- Produces:
  - `data class QueueItem(val song: Song, val addedBy: String)` (`addedBy` = `"TV"` hoặc tên điện thoại)
  - `sealed class AddResult { object Added : AddResult(); object Duplicate : AddResult() }`
  - `class SongQueue(initial: List<QueueItem> = emptyList(), private val onChanged: (List<QueueItem>) -> Unit = {})` — thread‑safe (`@Synchronized`):
    - `fun add(item: QueueItem): AddResult`, `fun addNext(item: QueueItem): AddResult` (ưu tiên: chèn lên đầu; nếu đã có trong hàng thì chuyển lên đầu và trả `Added`)
    - `fun remove(videoId: String)`, `fun moveUp(videoId: String)`, `fun moveDown(videoId: String)`
    - `fun popNext(): QueueItem?`, `fun snapshot(): List<QueueItem>`, `fun clear()`
    - `fun shuffle(random: Random = Random.Default)`
  - `onChanged` được gọi sau mỗi thay đổi (để `SongStore.saveQueue`).

- [ ] **Step 1: Viết test thất bại**

```kotlin
@Test fun fifoOrder()                  // add A, B → popNext()==A, popNext()==B, popNext()==null
@Test fun addDuplicateIsRejected()     // add A, add A → Duplicate, snapshot().size == 1
@Test fun addNextJumpsToFront()        // add A, B; addNext C → [C, A, B]
@Test fun addNextMovesExistingToFront()// add A, B, C; addNext C → [C, A, B], kết quả Added
@Test fun moveAtEdgesIsNoOp()          // [A,B]: moveUp(A) → [A,B]; moveDown(B) → [A,B]
@Test fun onChangedCalledOnEveryMutation() // add, addNext, remove, popNext → 4 lần
@Test fun concurrentAddsAllLand()      // 8 luồng × 50 bài khác nhau → snapshot().size == 400
```

- [ ] **Step 2: Chạy** `./gradlew testDebugUnitTest --tests '*SongQueueTest'` — Expected: FAIL.
- [ ] **Step 3: Cài đặt** với `ArrayList<QueueItem>` bên trong, so trùng theo `song.videoId`.
- [ ] **Step 4: Chạy lại** — Expected: PASS 7/7.
- [ ] **Step 5: Commit** — `git commit -am "feat: thread-safe karaoke song queue with priority insert"`

---

### Task 9: Màn hình chính — tìm bài bằng remote

Bố cục 1920×1080 (scale theo `dp`): trái 70% là ô tìm kiếm + bàn phím ảo + lưới kết quả; phải 30% là bảng hàng chờ. Hàng tab trên cùng: **Tìm kiếm · Yêu thích · Hát gần đây · Hát nhiều nhất · Cài đặt**. Hàng chip lọc dưới ô tìm: **Tất cả · Beat · Tone Nam · Tone Nữ · Song ca**. Góc trên phải: mã QR "Chọn bài bằng điện thoại" (Task 11).

**Files:**
- Create: `ui/HomeActivity.kt`, `ui/TvKeyboardView.kt`, `ui/SongAdapter.kt`, `ui/QueuePanel.kt`, `res/layout/activity_home.xml`, `res/layout/item_song.xml`, `res/drawable/focus_frame.xml`, `res/values/strings.xml`
- Test: `app/src/test/java/vn/homekara/box/ui/TvKeyboardLogicTest.kt`, `app/src/androidTest/java/vn/homekara/box/ui/HomeActivityTest.kt` (Espresso 3.5.1)

**Interfaces:**
- Consumes: `YoutubeSearchService`, `SuggestionClient`, `SongStore`, `SongQueue`, `ToneTagParser`, `SearchFilter`
- Produces:
  - `class TvKeyboardLogic { val text: String; fun press(key: String); fun backspace(); fun clear(); fun space() }` — phím: `a–z`, `0–9`, `Cách`, `Xoá`, `Xoá hết`, `Tìm`. Không cần gõ dấu (YouTube tìm được tiếng Việt không dấu).
  - `class TvKeyboardView : GridLayout` dùng `TvKeyboardLogic`, phát `onTextChanged(String)` và `onSubmit(String)`.
  - Mỗi thẻ bài (`item_song.xml`): thumbnail, tiêu đề 2 dòng, kênh, thời lượng `mm:ss`, nhãn tone (Nam/Nữ/Song ca/Beat) từ `ToneTagParser`, biểu tượng ★ nếu yêu thích.
  - Bấm OK trên thẻ → hộp chọn: **Thêm vào hàng chờ · Hát ngay · Ưu tiên (lên đầu) · Yêu thích/Bỏ yêu thích**. Nút Menu trên thẻ → mở thẳng hộp chọn này.
  - Hàng chờ đang trống mà chọn "Thêm vào hàng chờ" → phát luôn.
  - `startActivity(PlayerActivity.intent(context))` khi cần phát.

- [ ] **Step 1: Viết test thất bại**

```kotlin
class TvKeyboardLogicTest {
    @Test fun typingAndBackspace() { val k = TvKeyboardLogic(); "dem".forEach { k.press(it.toString()) }; k.space(); k.press("l"); k.backspace(); assertEquals("dem ", k.text) }
    @Test fun noDoubleSpaceOrLeadingSpace() { val k = TvKeyboardLogic(); k.space(); k.press("a"); k.space(); k.space(); assertEquals("a ", k.text) }
    @Test fun maxLength60() { val k = TvKeyboardLogic(); repeat(80) { k.press("a") }; assertEquals(60, k.text.length) }
}
// HomeActivityTest (FakeSearchService trả 12 bài cố định, đăng ký qua ServiceLocator ở App)
@Test fun dpadReachesFirstResultFromKeyboard()   // gõ, bấm "Tìm", DPAD_DOWN tới lưới → thẻ 1 có focus
@Test fun filterChipChangesQuery()               // chọn "Tone Nữ" → FakeSearchService nhận filter FEMALE
@Test fun addToEmptyQueueStartsPlayback()        // OK trên thẻ → "Thêm vào hàng chờ" → PlayerActivity được mở
@Test fun priorityPutsSongFirstInQueuePanel()    // hàng chờ [A,B] → "Ưu tiên" trên C → QueuePanel hiển thị C đầu tiên
```

- [ ] **Step 2: Chạy** unit test + `connectedDebugAndroidTest --tests '*HomeActivityTest'` — Expected: FAIL.
- [ ] **Step 3: Cài đặt.** Dùng `ServiceLocator` đơn giản trong `App` (`lateinit var search: YoutubeSearchService` …) để test thay được bằng fake. Gợi ý từ khoá hiện thành hàng chip dưới ô tìm, gọi `SuggestionClient` sau 400 ms ngừng gõ. Lưới kết quả dùng `RecyclerView` + `GridLayoutManager(4)`; cuộn tới 2 hàng cuối thì tải trang kế (`SearchPage.next`). Thumbnail tải bằng Glide `override(320, 180)`. Focus: `focus_frame.xml` viền vàng 3dp, phóng 1.05 bằng `animate()`. Back trên tab đầu → hỏi "Thoát HomeKara?".
- [ ] **Step 4: Chạy lại** — Expected: PASS 3/3 + 4/4. Thử bằng remote thật trên box: điều hướng hết các tab không bị "kẹt focus".
- [ ] **Step 5: Commit** — `git commit -am "feat: TV home screen with remote keyboard, filters, results and queue panel"`

---

### Task 10: Màn hình hát + phím remote + tự sang bài

**Files:**
- Create: `ui/PlayerActivity.kt`, `ui/PlayerHud.kt`, `ui/KeyBindings.kt`, `ui/KeyLearnActivity.kt`, `res/layout/activity_player.xml`
- Test: `app/src/test/java/vn/homekara/box/ui/KeyBindingsTest.kt`, `app/src/androidTest/java/vn/homekara/box/ui/PlayerActivityTest.kt`

**Interfaces:**
- Consumes: `KaraokePlayer`, `SongQueue`, `SongStore`, `Tone`, `VocalCutAudioProcessor`
- Produces:
  - `enum class PlayerAction { TOGGLE_PAUSE, TONE_UP, TONE_DOWN, TONE_RESET, NEXT_SONG, SHOW_QUEUE, TOGGLE_VOCAL_CUT, SEEK_FWD, SEEK_BACK, SHOW_HUD }`
  - `class KeyBindings(prefs: SharedPreferences) { fun actionFor(keyCode: Int, hudVisible: Boolean): PlayerAction?; fun bind(keyCode: Int, action: PlayerAction) }`
  - Mặc định (khi HUD ẩn): `DPAD_UP`/`CHANNEL_UP` → TONE_UP; `DPAD_DOWN`/`CHANNEL_DOWN` → TONE_DOWN; `DPAD_CENTER`/`ENTER`/`MEDIA_PLAY_PAUSE` → TOGGLE_PAUSE; `DPAD_RIGHT`/`MEDIA_NEXT` → NEXT_SONG; `DPAD_LEFT` → SHOW_HUD; `MENU` → SHOW_QUEUE; `0` → TONE_RESET; `5` → TOGGLE_VOCAL_CUT; `MEDIA_FAST_FORWARD` → SEEK_FWD (10 s); `MEDIA_REWIND` → SEEK_BACK (10 s). Khi HUD hiện: D‑pad trả `null` để dùng điều hướng nút trên HUD.
  - `PlayerHud`: hiện ở mép dưới trong 4 s rồi tự ẩn — tên bài, thanh thời gian, chỉ số tone dạng `Tone: +2` (màu: 0 trắng, dương cam, âm xanh), "Tắt lời: Bật/Tắt", "Bài kế: <tên>" và số bài trong hàng chờ. Đổi tone thì hiện chip tone lớn ở góc phải trên 2 s.
  - NEXT_SONG khi đang hát: hỏi "Bỏ qua bài này?" (OK lần nữa để xác nhận) để tránh bấm nhầm.
  - Khi `onStarted`: áp `SongStore.savedTone(videoId) ?: 0`, ghi `recordPlayed`. Mỗi lần đổi tone: `saveTone`.
  - Khi `onEnded` hoặc `onUnplayable`: `popNext()` → phát; hàng chờ hết → màn hình chờ "Hàng chờ trống — chọn bài bằng remote hoặc quét QR" kèm QR, Back về Home. `onUnplayable` hiện thông báo lý do 3 s.
  - 15 s trước khi hết bài: hiện thẻ "Tiếp theo: <tên bài>" ở góc.
  - `KeyLearnActivity` (Cài đặt → "Gán phím remote"): chọn hành động, bấm nút trên remote, lưu keycode.
  - Màn hình luôn sáng khi đang phát (`FLAG_KEEP_SCREEN_ON`).

- [ ] **Step 1: Viết test thất bại**

```kotlin
class KeyBindingsTest {
    @Test fun defaultsWhenHudHidden() { val k = KeyBindings(fakePrefs())
        assertEquals(TONE_UP, k.actionFor(KEYCODE_DPAD_UP, false)); assertEquals(NEXT_SONG, k.actionFor(KEYCODE_MEDIA_NEXT, false)) }
    @Test fun dpadFreeWhenHudVisible() = assertNull(KeyBindings(fakePrefs()).actionFor(KEYCODE_DPAD_UP, true))
    @Test fun customBindingOverridesDefault() { val k = KeyBindings(fakePrefs()); k.bind(KEYCODE_PROG_RED, TONE_UP)
        assertEquals(TONE_UP, k.actionFor(KEYCODE_PROG_RED, false)) }
}
// PlayerActivityTest (FakeResolver + file mẫu 20 s từ Task 5)
@Test fun savedToneAppliedOnSongStart()          // saveTone(A,-3); phát A → player.semitones == -3; HUD hiện "Tone: -3"
@Test fun toneChangeIsPersisted()                 // DPAD_UP ×2 → SongStore.savedTone(A) == 2
@Test fun autoAdvanceOnEnd()                      // hàng chờ [A,B]; A hết → B đang phát
@Test fun unplayableSongIsSkippedAndNextStarts()  // A ném UnplayableException → thông báo hiện, B đang phát
@Test fun nextSongNeedsConfirmation()             // DPAD_RIGHT một lần → A vẫn phát; lần hai → B phát
@Test fun emptyQueueShowsIdleScreen()             // chỉ A; A hết → idle view hiển thị
```

- [ ] **Step 2: Chạy** — Expected: FAIL.
- [ ] **Step 3: Cài đặt** theo Interfaces. `PlayerView` của `media3-ui:1.4.1`, `useController = false` (dùng HUD riêng).
- [ ] **Step 4: Chạy lại** — Expected: PASS 3/3 + 6/6. Trên box thật: dùng `KeyLearnActivity` xác nhận các nút trên remote VNPT có keycode và ghi vào `docs/spike-results.md`; nếu remote không có nút Menu/Media, chỉnh mặc định cho hợp.
- [ ] **Step 5: Commit** — `git commit -am "feat: player screen with HUD, remote bindings, tone memory and auto-advance"`

---

### Task 11: Chọn bài bằng điện thoại (LAN + QR)

Khách dùng điện thoại cùng Wi‑Fi quét QR trên TV → mở trang web do box phục vụ → tìm bài bằng bàn phím điện thoại (có dấu), thêm/ưu tiên bài, đổi tone, bỏ qua bài. Không cần cài app trên điện thoại.

**Files:**
- Create: `remote/PhoneRemoteServer.kt`, `remote/QrCode.kt`, `remote/NetworkInfo.kt`, `app/src/main/assets/remote/index.html`
- Test: `app/src/test/java/vn/homekara/box/remote/PhoneRemoteServerTest.kt` (JVM: NanoHTTPD chạy được trên JVM)

**Interfaces:**
- Consumes: `YoutubeSearchService` (qua interface `SongSearch { fun search(text: String, filter: SearchFilter): List<Song> }` để test fake), `SongQueue`, và `interface PlayerControl { fun perform(action: PlayerAction); fun state(): NowPlaying? }` với `data class NowPlaying(val song: Song, val semitones: Int, val positionSec: Int, val paused: Boolean)` — `PlayerActivity` hiện thực khi đang mở.
- Produces: `class PhoneRemoteServer(port: Int = 8686, search: SongSearch, queue: SongQueue, control: () -> PlayerControl?, assets: (String) -> InputStream?) : NanoHTTPD`
  - `GET /` → `assets/remote/index.html`
  - `GET /api/search?q=&filter=ALL|BEAT|MALE|FEMALE|DUET` → `[{videoId,title,channel,durationSec,thumbnailUrl,tags:[...]}]`
  - `POST /api/queue` body `{"videoId","title","channel","durationSec","thumbnailUrl","by","priority":bool}` → `200 {"result":"added"}` hoặc `409 {"result":"duplicate"}`
  - `GET /api/queue` → danh sách; `DELETE /api/queue/{videoId}`
  - `POST /api/control` body `{"action":"TONE_UP|TONE_DOWN|TONE_RESET|TOGGLE_PAUSE|NEXT_SONG|TOGGLE_VOCAL_CUT"}` → `200`, hoặc `409 {"error":"not_playing"}` khi không có bài đang phát
  - `GET /api/state` → `NowPlaying` hoặc `{"playing":false}`
  - JSON bằng `org.json` có sẵn của Android (test JVM dùng `testImplementation("org.json:json:20231013")`).
  - `object QrCode { fun bitmap(text: String, sizePx: Int): Bitmap }` (ZXing `QRCodeWriter`); `object NetworkInfo { fun lanIpv4(context: Context): String? }` (ưu tiên `eth0`, rồi `wlan0`).
  - Server chạy trong `App` suốt vòng đời ứng dụng; TV hiển thị QR `http://<lanIpv4>:8686/` và dòng chữ địa chỉ đó.

- [ ] **Step 1: Viết test thất bại**

```kotlin
@Test fun searchEndpointReturnsJson()       // GET /api/search?q=dem%20lanh → 200, mảng 3 phần tử từ FakeSearch, filter ALL được truyền
@Test fun addThenDuplicateReturns409()      // POST hai lần cùng videoId → 200 rồi 409
@Test fun priorityAddGoesFirst()            // queue [A]; POST B priority=true → GET /api/queue thứ tự [B, A]
@Test fun controlWhenIdleReturns409()       // control() trả null → POST /api/control → 409 not_playing
@Test fun controlForwardsAction()           // FakeControl ghi nhận TONE_UP
@Test fun concurrentAddsAllLand()           // 10 luồng mỗi luồng POST 20 bài khác nhau → queue.snapshot().size == 200
@Test fun vietnameseQueryDecodedUtf8()      // GET /api/search?q=%C4%91%C3%AAm%20l%E1%BA%A1nh → FakeSearch nhận "đêm lạnh"
```

- [ ] **Step 2: Chạy** `./gradlew testDebugUnitTest --tests '*PhoneRemoteServerTest'` — Expected: FAIL.
- [ ] **Step 3: Cài đặt** server (dùng `AsyncRunner` mặc định của NanoHTTPD). `index.html`: một file, không framework, chữ to, ô tìm + 5 nút lọc + danh sách kết quả với nút "Thêm" / "Ưu tiên", thanh điều khiển cố định ở đáy (Tone −, Tone +, Tạm dừng, Bỏ qua, Tắt lời), hàng chờ thu gọn; hỏi tên người hát một lần, lưu `localStorage` (bọc try/catch), gửi trong trường `by`; làm mới `/api/state` mỗi 3 s.
- [ ] **Step 4: Chạy lại** — Expected: PASS 7/7. Trên box thật: quét QR bằng điện thoại, thêm 3 bài, đổi tone khi đang hát.
- [ ] **Step 5: Commit** — `git commit -am "feat: phone remote control over LAN with QR pairing"`

---

### Task 12a: Cài đặt + tự cập nhật ứng dụng

YouTube đổi định dạng là trích xuất có thể hỏng; cần cách đưa bản mới lên box không phải cắm USB.

**Files:**
- Create: `ui/SettingsActivity.kt`, `update/UpdateChecker.kt`
- Modify: `AndroidManifest.xml` (thêm `SettingsActivity`)
- Test: `app/src/test/java/vn/homekara/box/update/UpdateCheckerTest.kt`

**Interfaces:**
- Produces:
  - `data class UpdateInfo(val versionCode: Int, val versionName: String, val apkUrl: String, val notes: String)`
  - `class UpdateChecker(client: OkHttpClient, manifestUrl: String, currentVersionCode: Int) { fun check(): UpdateInfo?; fun download(info: UpdateInfo, dest: File): File }` — `manifestUrl` trỏ tới file JSON `{"versionCode":..,"versionName":..,"apkUrl":..,"notes":..}` (ví dụ đặt trên GitHub Releases của chủ dự án); `check()` trả `null` khi không có bản mới hơn hoặc lỗi mạng.
  - Cài đặt: Chất lượng tối đa (480/720/1080, mặc định 720), Tắt lời mặc định (Tắt), Tone mặc định cho bài mới (0), Gán phím remote, Địa chỉ máy chủ phân giải (chỉ nhánh B), Kiểm tra cập nhật, Phiên bản.
  - Cài APK: lưu vào `getExternalFilesDir(null)/update.apk`, mở `Intent(ACTION_VIEW).setDataAndType(Uri.fromFile(f), "application/vnd.android.package-archive")` (file:// hợp lệ trên API 19).
  - Kiểm tra cập nhật tự động khi mở app, tối đa 1 lần/ngày; có bản mới thì hiện hộp "Có bản mới x.y — Cập nhật / Để sau".

- [ ] **Step 1: Viết test thất bại** (MockWebServer)

```kotlin
@Test fun newerVersionReturned()     // server trả versionCode 5, current 4 → UpdateInfo(5, ...)
@Test fun sameVersionReturnsNull()   // versionCode 4, current 4 → null
@Test fun malformedJsonReturnsNull() // body "<html>" → null, không ném lỗi
@Test fun downloadWritesFullFile()   // body 1 MB → file dài đúng 1_048_576 byte
```

- [ ] **Step 2: Chạy** — Expected: FAIL.
- [ ] **Step 3: Cài đặt** theo Interfaces.
- [ ] **Step 4: Chạy lại** — Expected: PASS 4/4. Trên box: phát một bản `versionCode` lớn hơn, xác nhận box tải và mở trình cài.
- [ ] **Step 5: Commit** — `git commit -am "feat: settings screen and self-update"`

---

### Task 12b (chỉ khi Task 0 chọn Nhánh B): Máy chủ phân giải yt-dlp

**Files:**
- Create: `resolver-server/app.py`, `resolver-server/requirements.txt` (`fastapi`, `uvicorn`, `yt-dlp`), `resolver-server/Dockerfile`, `resolver-server/test_app.py`
- Create: `youtube/RemoteStreamResolver.kt`
- Test: `app/src/test/java/vn/homekara/box/youtube/RemoteStreamResolverTest.kt`

**Interfaces:**
- Produces:
  - `GET /resolve?v=<videoId>` → `{"candidates":[{"url","kind":"VIDEO_ONLY|AUDIO_ONLY|PROGRESSIVE","codec","height","bitrate"}]}`; video không xem được → `422 {"reason": "<tiếng Việt>"}`.
  - `GET /search?q=&page=` → `{"songs":[Song...], "next": <page|null>}` (dùng `ytsearch` của yt-dlp, `extract_flat`), cho trường hợp tìm kiếm trên box cũng không chạy.
  - `class RemoteStreamResolver(client: OkHttpClient, baseUrl: String) : StreamResolver` — 422 → `UnplayableException(reason)`.
  - Box chọn resolver theo Cài đặt "Địa chỉ máy chủ phân giải": rỗng → `NewPipeStreamResolver`, có giá trị → `RemoteStreamResolver`.

- [ ] **Step 1: Viết test thất bại** — `test_app.py`: `/resolve` với `yt_dlp.YoutubeDL.extract_info` được mock trả 3 định dạng → JSON đúng `kind`/`codec`; lỗi `DownloadError` → 422. `RemoteStreamResolverTest`: MockWebServer trả JSON mẫu → 3 `StreamCandidate` đúng; 422 → `UnplayableException` với đúng `reason`.
- [ ] **Step 2: Chạy** `pytest resolver-server -q` và `./gradlew testDebugUnitTest --tests '*RemoteStreamResolverTest'` — Expected: FAIL.
- [ ] **Step 3: Cài đặt.** Dockerfile `python:3.12-slim`, `pip install -U yt-dlp` mỗi lần khởi động container để luôn có bản mới.
- [ ] **Step 4: Chạy lại** — Expected: PASS. Trên box: đặt địa chỉ `http://<IP-PC>:8000`, hát thử 3 bài.
- [ ] **Step 5: Commit** — `git commit -am "feat: optional yt-dlp resolver server"`

---

### Task 13: Bản phát hành, hướng dẫn cài đặt, kiểm thử trên box

**Files:**
- Modify: `app/build.gradle.kts` (`signingConfigs.release` đọc từ `keystore.properties`, `isMinifyEnabled = true`, `enableV1Signing = true`, `enableV2Signing = true`)
- Create: `docs/INSTALL.md`, `docs/TEST-CHECKLIST.md`

- [ ] **Step 1: Tạo keystore và build release**

```bash
keytool -genkeypair -v -keystore homekara.jks -alias homekara -keyalg RSA -keysize 2048 -validity 10000
./gradlew assembleRelease
$ANDROID_HOME/build-tools/34.0.0/apksigner verify --verbose --min-sdk-version 19 app/build/outputs/apk/release/app-release.apk
```
Expected: dòng `Verified using v1 scheme (JAR signing): true`. Kích thước APK < 25 MB.

- [ ] **Step 2: Viết `docs/INSTALL.md`** với ba cách cài (nội dung ở mục "Hướng dẫn nạp ứng dụng vào box" bên dưới), kèm ảnh chụp màn hình từ box thật.

- [ ] **Step 3: Chạy checklist trên box thật** (`docs/TEST-CHECKLIST.md`), ghi kết quả đạt/không đạt từng dòng:
  1. Cài mới qua USB; biểu tượng HomeKara xuất hiện trong mục Ứng dụng.
  2. Tìm "dem lanh" ra kết quả ≤ 5 s qua Wi‑Fi.
  3. Hát 3 bài liên tiếp 720p không rớt hình; RAM còn trống (`adb shell dumpsys meminfo vn.homekara.box`) < 250 MB PSS.
  4. Tone +6 và −6 nghe đúng, tốc độ không đổi; tua và tạm dừng giữ tone.
  5. Bài đã hát với tone −2, hát lại tự về −2.
  6. Rút điện giữa bài, bật lại: hàng chờ còn nguyên.
  7. Hai điện thoại cùng thêm bài: đủ bài, không trùng.
  8. Rút cáp mạng 10 s giữa bài rồi cắm lại: phát tiếp hoặc báo lỗi và sang bài kế, không treo.
  9. Bật Tắt lời trên một MV có giọng ca sĩ: giọng giảm rõ.
  10. Cập nhật từ bản 1 lên bản 2 qua Cài đặt → Kiểm tra cập nhật.

- [ ] **Step 4: Commit**

```bash
git add app/build.gradle.kts docs/INSTALL.md docs/TEST-CHECKLIST.md
git commit -m "chore: release build, install guide and on-device test checklist"
```

---

## Hướng dẫn nạp ứng dụng vào box (nội dung cho `docs/INSTALL.md`)

**Chuẩn bị chung (một lần):** Trên box vào **Cài đặt → Bảo mật (Security) → bật "Nguồn không xác định" (Unknown sources)**. Nếu menu Cài đặt của giao diện VNPT bị ẩn mục này, mở "Cài đặt Android" từ mục Ứng dụng hoặc qua ADB (cách 2).

**Cách 1 — USB/thẻ nhớ (dễ nhất):**
1. Chép `HomeKara.apk` vào USB (FAT32) hoặc thẻ microSD.
2. Cắm vào box, mở ứng dụng quản lý tệp có sẵn (thường tên "File Browser"/"Trình quản lý tệp"). Nếu box không có, cài tạm một trình quản lý tệp hỗ trợ Android 4.4 qua cách 2.
3. Chọn `HomeKara.apk` → Cài đặt → Mở.

**Cách 2 — ADB qua mạng LAN (tiện khi cập nhật nhiều lần):**
1. Trên box: Cài đặt → Giới thiệu (About) → bấm "Số bản dựng" 7 lần → mục Tuỳ chọn nhà phát triển → bật Gỡ lỗi USB / ADB qua mạng. Xem IP box trong Cài đặt → Mạng.
2. Trên PC cài Android Platform Tools, chạy:
   ```
   adb connect 192.168.1.xx:5555
   adb install -r HomeKara.apk
   adb shell am start -n vn.homekara.box/.ui.HomeActivity
   ```
3. Lần đầu kết nối, box có thể hiện hỏi "Cho phép gỡ lỗi USB?" — chọn Luôn cho phép.

**Cách 3 — Tải từ PC qua trình duyệt của box:** trên PC chạy `python -m http.server 8000` trong thư mục chứa APK, trên box mở trình duyệt vào `http://<IP-PC>:8000/HomeKara.apk`, mở tệp đã tải để cài. (Sau khi đã cài, các bản sau tự cập nhật qua Cài đặt → Kiểm tra cập nhật.)

**Lưu ý:** dùng Ethernet nếu được (Wi‑Fi 2.4 GHz của box dễ nghẽn khi hát 720p); nếu có micro karaoke, nối qua amply/mixer vì box không có mic vào và không tự trộn giọng; nhập lại "Nguồn không xác định" có thể bị tắt sau khi box nhận cập nhật OTA từ VNPT.

## Ngoài phạm vi (YAGNI cho bản 1)

- Chấm điểm giọng hát (box không có đường micro vào; cần thiết bị USB audio riêng).
- Tải bài về máy để hát offline.
- Lời bài hát chạy chữ riêng (video karaoke đã có sẵn).
- Đăng nhập tài khoản YouTube / playlist cá nhân trên YouTube.
- Phát hành trên cửa hàng ứng dụng.
