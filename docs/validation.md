# Kiểm chứng âm ElevenLabs trong game

Debug và Release x64 build thành công, không có cảnh báo trong kết quả MSBuild. **63 nhóm native checks đạt**: [báo cáo](elevenlabs-butterfly-tests/ocean-verification.json). Kiểm tra gồm âm lượng/công suất chuyển bướm→biển, WAV 10 giây, cursor/pause/resume/reset/reload/dọn handle, hành trình 19→20, biển tới hết 40, F1, nhảy đôi/đáp/rơi/checkpoint và tiến trình Debug/Release nạp xong rồi dừng sạch.

Đã xử lý mối nối PCM để hai mẫu đầu/cuối trùng nhau. Bản phối kiểm tra từ đúng các file và mức âm runtime không có mẫu vượt biên. Không tạo thêm lượt ElevenLabs khi tích hợp; dùng lại nguồn 100 credit đã có. Nguồn Player/Cloud/Camera/Input không đổi.

[Kiểm tra ZIP và EXE sau giải nén](elevenlabs-butterfly-tests/package-verification.json). Gói chơi không có API key, mã nguồn/PDB hoặc ứng dụng engine/Studio/Godot. Xem [ghi công ElevenLabs](../assets/sounds/butterfly/ATTRIBUTION.txt) và [ghi chú tích hợp](elevenlabs-butterfly-integration.md).

Kiểm tra tự động không thay thế việc chơi tay toàn bộ 50 bậc.
