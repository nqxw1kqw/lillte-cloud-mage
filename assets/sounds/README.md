# Âm thanh

Âm thao tác gồm `gameplay/jump.wav` (0,22 giây), `gameplay/double-jump.wav` (0,28 giây) và `gameplay/cloud-land.wav` (0,20 giây), tổng khoảng 121 KiB. Tổng hợp hoàn toàn trên máy bằng `python tools/generate-gameplay-audio.py`, chỉ dùng Python chuẩn, không cần API hoặc credit. Mỗi file là PCM stereo 16-bit 44.1 kHz, đầu/cuối về 0 để tránh tiếng tách.

`GameplayAudio` phát từng tiếng một lần khi nhân vật thực sự bật lên, thực hiện nhảy đôi, hoặc chạm/nảy trên mây. Giữ phím, bấm nhảy lần ba, đứng yên hoặc reset/dịch chuyển thử không tự phát âm. Khi tạm dừng, mất focus, F1/F4 hoặc thua, âm thao tác ngừng và không phát bù khi quay lại; đuôi tiếng đáp ở bậc cuối vẫn được phát hết. Mức âm nằm trong `Config::GameplaySound`; âm nhẹ hơn trong miền nước. Không sửa Player/Cloud/Input/Camera hoặc luật vật lý.

Miền bướm dùng `butterfly/meadow-wind.wav` (gió rất nhẹ, 18 giây) và `butterfly/fairy-garden-elevenlabs.wav` (bản ElevenLabs 10 giây Shin đã chọn), tổng khoảng 4,71 MiB. Bản ElevenLabs được chuyển MP3→PCM stereo 16-bit 44.1 kHz, bỏ DC, xử lý mối nối và cân mức âm bằng `tools/prepare-butterfly-audio.py`; lần xử lý này không gọi API hoặc dùng credit. Giữ nguyên file nguồn đã tạo tốn 100 credit, không tạo lại.

Ghi công và điều kiện dùng tài nguyên ElevenLabs ở `butterfly/ATTRIBUTION.txt`; đây là âm tạo từ gói Free cho bản thử phi thương mại. Không đặt key vào game, tài nguyên, mã nguồn hoặc gói ZIP.

`fairy-chimes.wav` là bản tổng hợp dự phòng cũ, được giữ trong nguồn nhưng không nạp/phát hoặc đóng gói vào runtime mới. Script `generate-butterfly-audio.py` tạo lại tài nguyên offline và ghi `procedural-manifest.json` để không ghi đè manifest đang dùng. Processor ElevenLabs dùng NumPy/soundfile đã cài trong môi trường MCP, không thêm thư viện runtime.

`ButterflyAudio` phát từ bậc 1–19 và mờ dần theo tiến độ cú nhảy vào 20. Hai miền dùng căn bậc hai của gain để công suất không hụt ở giữa chuyển cảnh. Âm bướm không quay lại khi rời biển ở bậc 41. Reset/điểm hồi sinh miền bướm cho phép phát lại; focus, F1, F4, thoát và thua dùng cùng điều kiện dừng với đại dương. Điều chỉnh trong `Config::ButterflySound` và `Config::OceanSound`. Mỗi lớp âm nạp một lần bằng DxLib; không gọi API trực tuyến.

Miền đại dương dùng hai vòng WAV stereo PCM 16-bit, 44.1 kHz:

- `ocean/underwater-bed.wav`: nền nước trầm, 16 giây.
- `ocean/bubble-stream.wav`: bọt khí nổi và tiếng vọng nhẹ, 13 giây.

Tổng dung lượng khoảng 4,88 MiB. Tạo hoàn toàn trên máy bằng `python tools/generate-ocean-audio.py`, chỉ dùng thư viện chuẩn Python; không dùng bản thu bên ngoài, API, tài khoản hoặc credit. Thông số và SHA-256 nằm trong `ocean/manifest.json`.

`OceanAudio` nạp một lần bằng DxLib và phát lặp không chặn. Âm lượng theo vị trí người chơi, chuyển dần khi vào/ra nước; bọt nhỏ đi khi rơi sâu. Tạm dừng khi mất focus, mở bảng thử nghiệm/trình sửa cảnh, thua hoặc thoát. Nếu không nạp/phát được âm thanh, phần âm đại dương tắt và game tiếp tục im lặng. Điều chỉnh mức âm trong `Config::OceanSound`.
