# Âm thanh

Miền đại dương dùng hai vòng WAV stereo PCM 16-bit, 44.1 kHz:

- `ocean/underwater-bed.wav`: nền nước trầm, 16 giây.
- `ocean/bubble-stream.wav`: bọt khí nổi và tiếng vọng nhẹ, 13 giây.

Tổng dung lượng khoảng 4,88 MiB. Tạo hoàn toàn trên máy bằng `python tools/generate-ocean-audio.py`, chỉ dùng thư viện chuẩn Python; không dùng bản thu bên ngoài, API, tài khoản hoặc credit. Thông số và SHA-256 nằm trong `ocean/manifest.json`.

`OceanAudio` nạp một lần bằng DxLib và phát lặp không chặn. Âm lượng theo vị trí người chơi, chuyển dần khi vào/ra nước; bọt nhỏ đi khi rơi sâu. Tạm dừng khi mất focus, mở bảng thử nghiệm/trình sửa cảnh, thua hoặc thoát. Nếu không nạp/phát được âm thanh, phần âm đại dương tắt và game tiếp tục im lặng. Điều chỉnh mức âm trong `Config::OceanSound`.
