# Tiếng nhảy và đáp mây

Game có ba tiếng ngắn: bật nhảy, nhảy đôi cao hơn và đáp mây mềm. Âm nghe ở giữa ảnh stereo, cân dưới nền, giảm nhẹ khi vào đại dương. Cả ba file được tổng hợp offline bằng Python chuẩn; không dùng dịch vụ, bản thu bên ngoài hoặc thêm credit ElevenLabs.

`GameplayAudio` quan sát trạng thái thật trước/sau `Player::jump` và từng bước mô phỏng. Nhảy đầu phát khi chân rời bệ, không phát sớm lúc lấy đà. Nhảy đôi chỉ phát khi được nhận; lần bấm vượt giới hạn chỉ tạo buffer như trước. Cú nhảy được bấm đệm sau khi đáp vẫn có đúng tiếng chạm và tiếng bật. Mỗi lần nảy nghe một tiếng chạm; đứng trên mây hoặc animation kéo dài không phát lại mỗi khung.

Menu/intro, focus, F1/F4, tạm dừng, chết, Reset và dịch chuyển thử đều chặn hoặc dừng tiếng. Tiếng đáp cuối màn được phát hết trong trạng thái thắng. Khi quay lại từ tạm dừng, tiếng cũ không tự phát lại.

## Nguồn và kiểm tra

- `src/GameplayAudio.h/.cpp`: nạp một lần, phát không chặn, kiểm tra lỗi DxLib và dọn handle.
- `src/Game.h/.cpp`: nối sự kiện và điều kiện cho phép âm; không đọc phím trực tiếp ngoài Input.
- `src/Config.h`: đường dẫn, mức âm và giảm âm trong nước.
- `tools/generate-gameplay-audio.py`: tạo ba WAV PCM stereo 16-bit 44.1 kHz cùng manifest SHA-256, và bản nghe thử theo đúng mức âm runtime.
- Player/Cloud/Camera/Input giữ nguyên byte so với bản trước; DxLib giữ 3.24f.

Kiểm chứng native dùng trạng thái game thật để thử windup, bật nhảy, nhảy đôi, bấm dư, đáp mềm, nảy mạnh, nhảy đệm và mở F1. Cũng kiểm tra độ dài, phát một lần rồi tự dừng, reset/reload/dọn handle và thiếu file không làm game chết. Báo cáo ở `docs/gameplay-sfx-tests/ocean-verification.json`; kiểm tra gói ZIP/EXE ở `docs/gameplay-sfx-tests/package-verification.json`.

Chạy `python tools/generate-gameplay-audio.py` để tạo lại. Bản nghe thử ở `docs/audio-preview/gameplay-cues.wav`, thứ tự: nhảy → nhảy đôi → đáp mây. Người chơi không cần Python hay key để nghe âm trong game.
