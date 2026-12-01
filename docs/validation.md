# Kiểm chứng tiếng nhảy/đáp mây

Debug và Release x64 build thành công, không có cảnh báo trong kết quả MSBuild. **69 nhóm native checks đạt**: [báo cáo](gameplay-sfx-tests/ocean-verification.json). Kiểm tra mới gồm tiếng bật chỉ khi rời mây, nhảy đôi không lặp khi bấm dư, đáp/nảy không lặp mỗi frame, nhảy đệm, âm trong nước, F1, menu và reset không tự phát âm. Kiểm tra tài nguyên gồm WAV đúng độ dài, phát một lần rồi tự dừng, dọn handle và thiếu file không làm game chết.

Các kiểm tra hành trình bướm→biển, cá mập, nhảy đôi/đáp/rơi/checkpoint, fullscreen, font Nhật và tiến trình Debug/Release tiếp tục đạt. Player/Cloud/Camera/Input giữ nguyên byte; DxLib vẫn 3.24f. Tiếng thao tác tổng hợp offline, không dùng credit ElevenLabs.

[Kiểm tra gói ZIP và EXE sau giải nén](gameplay-sfx-tests/package-verification.json). Gói chỉ có game và tài nguyên runtime; không có key hoặc ứng dụng engine/Studio/Godot. [Ghi chú âm thao tác](gameplay-sfx.md). Kiểm tra tự động không thay thế việc chơi tay toàn bộ 50 bậc.
