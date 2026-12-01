# Kiểm chứng miền bướm đêm dreamcore

Debug và Release x64 build thành công, không có cảnh báo trong kết quả MSBuild. **74 nhóm native checks đạt**: [báo cáo](dream-butterfly-tests/ocean-verification.json). Các kiểm tra mới gồm màu/quầng/hạt/sương ban đêm, độ rõ của mây gần, vùng và giờ, tắt bướm/sương/hậu kỳ, đóng băng và tái sử dụng texture, chuyển sang biển ở bậc 20, không trở lại sau bậc 40 và không lưu màu trong cảnh độc lập.

[Ảnh đêm](dream-butterfly-tests/dream-night.png), [ảnh trước](dream-butterfly-tests/before-night.png), [ban ngày](dream-butterfly-tests/dream-day-unchanged.png), [chuyển sang biển](dream-butterfly-tests/dream-to-ocean.png), [không hậu kỳ](dream-butterfly-tests/dream-no-post.png). [Sai số ảnh khi đóng băng](dream-butterfly-tests/dream-freeze.json) cho phép tối đa 8 pixel, 3/255 mỗi kênh để bỏ sai số lượng tử GPU; không cập nhật pose hoặc cấp phát texture mới.

Player/Cloud/Camera/Input/Game và các lớp âm thanh giữ nguyên byte so với bản tiếng nhảy trước. Giữ DxLib 3.24f, tiếng Nhật chính thức và toàn bộ kiểm tra hành trình/âm thao tác. Không dùng credit hoặc thêm thư viện.

[Kiểm tra ZIP/EXE sau giải nén](dream-butterfly-tests/package-verification.json). Gói chỉ chứa game và tài nguyên, không có key hay ứng dụng engine/Studio/Godot. Xem [thiết kế và triển khai](dream-butterfly.md). Kiểm tra tự động và ảnh không thay thế chơi tay toàn bộ 50 bậc hoặc đo FPS trên máy khác.
