# Âm ElevenLabs trong miền bướm

Game dùng bản âm ElevenLabs 10 giây đã được chọn, cùng lớp gió rất nhẹ. Hai vùng dùng mức âm đã cân và đường chuyển giữ công suất: khi nhảy 19→20, tiếng bướm mờ dần trong lúc âm nước hiện lên, tránh cảm giác hụt tiếng ở giữa. Không thay đổi thời điểm world xuất hiện hoặc cơ chế chơi.

## Tài nguyên và runtime

- `assets/sounds/butterfly/fairy-garden-elevenlabs.wav`: PCM 16-bit, 44.1 kHz, stereo, 10 giây. Chuyển từ MP3 đã tạo, bỏ DC, cân gain và làm trơn mối nối. Hai mẫu đầu/cuối có cùng giá trị PCM.
- `meadow-wind.wav`: lớp gió 18 giây ở mức nhỏ. Hai vòng có độ dài khác nhau để phối cảnh đỡ lặp lại liên tục.
- `Config::ButterflySound::VOLUMES` là 44/160; `OceanSound::VOLUMES` là 130/95. Âm lượng phát theo căn bậc hai của gain chung; giữ nguyên điều kiện dừng và thời gian chuyển 0,85 giây.
- DxLib nạp WAV một lần. Mất focus, F1/F4, thua hoặc thoát đều dừng âm. Tiếp tục giữ vị trí phát; Reset đưa về đầu. Âm bướm không quay lại sau bậc 40.
- Không gọi API hoặc cần key khi chơi. Tích hợp không tạo lượt âm mới, dùng lại file gốc đã tạo tốn 100 credit.

`tools/prepare-butterfly-audio.py` xử lý file đã có bằng NumPy/soundfile trong môi trường ElevenLabs MCP. Không thêm thư viện C++ hoặc thư viện runtime. Script ghi SHA-256, mức PCM và nguồn âm vào manifest. Bộ sinh offline cũ vẫn giữ cho nguồn dự phòng, ghi manifest riêng.

## Kiểm chứng

Debug và Release x64 build thành công. Báo cáo [native](elevenlabs-butterfly-tests/ocean-verification.json) kiểm tra phát/pause/resume, fade/reset/reload/dọn sound handle, công suất chuyển vùng, hành trình 19→20, đại dương tới hết 40, F1, nhảy/đáp/rơi/hồi sinh và tiến trình Debug/Release. Báo cáo [gói runtime](elevenlabs-butterfly-tests/package-verification.json) xác minh ZIP cùng SHA-256 các tệp và chạy EXE sau giải nén từ thư mục làm việc khác.

Bản phối nghe thử được dựng offline từ đúng WAV và mức âm runtime trong `docs/audio-preview/butterfly-to-ocean-elevenlabs.wav`; đây không phải bản ghi từ loa. Phần bản gốc, dự phòng và file nghe thử không đưa vào ZIP chơi. Nguồn Player/Cloud/Camera/Input được giữ nguyên.

## Ghi công

Âm chính miền bướm được tạo bằng **ElevenLabs — https://elevenlabs.io**, model `eleven_text_to_sound_v2`. Ghi công và điều kiện tài nguyên Free trong `assets/sounds/butterfly/ATTRIBUTION.txt` và `CREDITS.md`; bản âm này dành cho mẫu game phi thương mại.
