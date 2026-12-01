# Tiếng Nhật chính thức và âm miền bướm — 2026-12-01

Theo yêu cầu của Shin, game DxLib dùng tiếng Nhật chính thức. Đã dịch menu, loading, HUD, 50 tên/gợi ý bậc, hướng dẫn theo tình huống, trạng thái thắng/thua/tạm dừng/thoát, F1 và các nhãn F4. Tên tùy chỉnh của người dùng giữ nguyên. Trao đổi và comment vẫn tiếng Việt; Studio giữ lựa chọn ngôn ngữ riêng.

Font **Zen Maru Gothic Regular**, 3.832.756 byte, đi kèm giấy phép SIL OFL 1.1. Người chơi không cần cài font. Nạp riêng bằng `AddFontResourceExW(FR_PRIVATE)`, dùng cho cả tên game và HUD; dự phòng Yu Gothic UI/Meiryo. Đã kiểm tra bằng bảng `name` của sfnt rằng GDI thực sự chọn font đóng gói, cùng 483 ký tự cần dùng. BIZ UDPGothic đã được thử nhưng trùng tên font hệ thống trên máy; không dùng nó trong bản cuối.

Âm miền bướm gồm gió stereo 18 giây và tiếng ngân ngũ cung/cánh bướm nhẹ 24 giây. Tạo bằng Python chuẩn, không dùng dịch vụ, bản thu, API key hoặc credit. Script tái tạo và SHA-256 trong `assets/sounds/butterfly/manifest.json`. `ButterflyAudio` nạp hai WAV một lần qua DxLib, phát lặp và đổi âm lượng theo `dt`. Dùng cùng tiến độ chuyển world khi nhảy 19→20; không phát trở lại sau 40. Khi mất focus, mở F1/F4, thua hoặc xác nhận thoát, cả âm bướm và nước dừng. Đóng bảng/tiếp tục thì giữ con trỏ âm; Reset đưa về đầu.

Không thay đổi Player, Cloud, Camera, Input hoặc phiên bản DxLib **3.24f**. Không đưa ứng dụng Crow/Studio/Godot vào gói phát hành.

## Kiểm chứng

- Build game-only Debug và Release x64 thành công, không có cảnh báo trong kết quả MSBuild.
- **62 nhóm native checks đạt**, gồm hành trình 19→20, biển tới hết 40, F1 sau Start, cá mập trên đầu, nhảy đôi, đáp mây, rơi biển, checkpoint/reset, fullscreen và tiến trình Debug/Release khởi tạo rồi dừng sạch.
- Kiểm tra âm thật bằng DxLib: độ dài WAV, con trỏ phát, pause/resume, fade qua 20, không bật lại sau 40, reset/reload/giải phóng và trường hợp thiếu file.
- Font đúng tệp đóng gói, đủ glyph; xem ảnh menu, HUD miền bướm, F1, game over và tạm dừng trong `docs/japanese-butterfly-tests/`.
- Báo cáo máy đọc: `docs/japanese-butterfly-tests/ocean-verification.json`. Ảnh kiểm tra không phải phép đo FPS gameplay.
