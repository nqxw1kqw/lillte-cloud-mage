# Kiểm chứng bản tiếng Nhật — 2026-12-01

- Build game-only **Debug/Release x64** thành công, không có cảnh báo trong kết quả MSBuild; DxLib giữ **3.24f**.
- **62 nhóm kiểm tra native đạt**: [báo cáo](japanese-butterfly-tests/ocean-verification.json). Bao gồm nhảy đôi, đáp mây, rơi biển, checkpoint/reset, chuyển world trong cú nhảy 19→20, đại dương tới hết 40, cá mập, F1 sau Start, fullscreen và khởi tạo/dừng sạch tiến trình Debug/Release.
- **483 ký tự giao diện** có glyph trong **Zen Maru Gothic Regular** đóng gói. So sánh bảng `name` của font được GDI chọn với tệp TTF đi kèm, xác nhận không dùng font hệ thống thay thế.
- Kiểm tra âm thanh thật qua DxLib: tải WAV, con trỏ phát, pause/resume, chuyển dần bướm→nước, không bật lại sau 40, checkpoint/reset, reload/dọn handle và thiếu file.
- ZIP **68 tệp runtime** theo manifest; đã xác minh kích thước/SHA-256 từng tệp, giải nén sang thư mục mới và chạy EXE từ thư mục làm việc khác. Cả mở menu bình thường và vào thẳng game đều báo nạp xong và thoát mã 0: [báo cáo gói](japanese-butterfly-tests/package-verification.json).
- ZIP không chứa ứng dụng engine/Studio/Godot, nguồn model GLB hoặc PDB. Nguồn Player/Cloud/Camera/Input giữ nguyên so với bản hành trình trước.

## Ảnh kiểm tra native

- [Menu tiếng Nhật](japanese-butterfly-tests/release-menu.png)
- [HUD miền bướm](japanese-butterfly-tests/japanese-butterfly-hud.png)
- [Bảng F1](japanese-butterfly-tests/release-f1-debug.png)
- [Thông báo thua](japanese-butterfly-tests/japanese-game-over.png)
- [Tạm dừng](japanese-butterfly-tests/japanese-paused.png)
- [Chuyển sang bậc 20](japanese-butterfly-tests/journey-19-to-20-blend.png)
- [Đại dương](japanese-butterfly-tests/journey-20-ocean.png)

Ảnh từ kiểm thử tự động không phải phép đo FPS gameplay. Các kiểm tra trên không thay thế việc chơi toàn bộ 50 bậc bằng tay.
