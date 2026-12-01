# Âm thanh

Miền bướm dùng `butterfly/meadow-wind.wav` (gió nhẹ, 18 giây) và `butterfly/fairy-chimes.wav` (tiếng ngân ngũ cung cùng cánh bướm nhẹ, 24 giây), tổng khoảng 7,07 MiB. Tạo lại bằng `python tools/generate-butterfly-audio.py`; script dùng bộ ghi WAV của `generate-ocean-audio.py`, chỉ cần Python chuẩn.

`ButterflyAudio` phát từ bậc 1–19 và mờ dần theo tiến độ cú nhảy vào 20. Âm không quay lại khi rời biển ở bậc 41. Reset/điểm hồi sinh miền bướm cho phép phát lại; focus, F1, F4, thoát và thua dùng cùng điều kiện dừng với đại dương. Điều chỉnh trong `Config::ButterflySound`. Mỗi lớp âm nạp một lần bằng DxLib; không gọi API trực tuyến.

Miền đại dương dùng hai vòng WAV stereo PCM 16-bit, 44.1 kHz:

- `ocean/underwater-bed.wav`: nền nước trầm, 16 giây.
- `ocean/bubble-stream.wav`: bọt khí nổi và tiếng vọng nhẹ, 13 giây.

Tổng dung lượng khoảng 4,88 MiB. Tạo hoàn toàn trên máy bằng `python tools/generate-ocean-audio.py`, chỉ dùng thư viện chuẩn Python; không dùng bản thu bên ngoài, API, tài khoản hoặc credit. Thông số và SHA-256 nằm trong `ocean/manifest.json`.

`OceanAudio` nạp một lần bằng DxLib và phát lặp không chặn. Âm lượng theo vị trí người chơi, chuyển dần khi vào/ra nước; bọt nhỏ đi khi rơi sâu. Tạm dừng khi mất focus, mở bảng thử nghiệm/trình sửa cảnh, thua hoặc thoát. Nếu không nạp/phát được âm thanh, phần âm đại dương tắt và game tiếp tục im lặng. Điều chỉnh mức âm trong `Config::OceanSound`.
