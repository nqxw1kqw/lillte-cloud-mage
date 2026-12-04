# Âm thanh

Âm thao tác gồm `gameplay/jump.wav` (0,22 giây), `gameplay/double-jump.wav` (0,28 giây) và `gameplay/cloud-land.wav` (0,20 giây), tổng khoảng 121 KiB. Tổng hợp hoàn toàn trên máy bằng `python tools/generate-gameplay-audio.py`, chỉ dùng Python chuẩn, không cần API hoặc credit. Mỗi file là PCM stereo 16-bit 44.1 kHz, đầu/cuối về 0 để tránh tiếng tách.

`GameplayAudio` phát từng tiếng một lần khi nhân vật thực sự bật lên, thực hiện nhảy đôi, hoặc chạm/nảy trên mây. Giữ phím, bấm nhảy lần ba, đứng yên hoặc reset/dịch chuyển thử không tự phát âm. Khi tạm dừng, mất focus, F1/F4 hoặc thua, âm thao tác ngừng và không phát bù khi quay lại; đuôi tiếng đáp ở bậc cuối vẫn được phát hết. Mức âm nằm trong `Config::GameplaySound`; âm nhẹ hơn trong miền nước. Không sửa Player/Cloud/Input/Camera hoặc luật vật lý.

Dream Core phát bản nhạc nguyên tác `dreamcore/cloud-memory.wav` từ bậc 11 đến 30. Bản lặp dài 51,2 giây, gồm đàn phím, bè nền và tiếng vọng stereo. Nhạc nhỏ dần theo cú nhảy 30→31. Nhạc bắt đầu trong cú nhảy 10→11 và mờ dần trước Ocean Core ở bậc 31.

Ocean Core có bốn lớp âm thanh.

| Tệp | Thời lượng | Vai trò |
|---|---|---|
| `ocean/underwater-bed.wav` | 16 giây | Nền nước liên tục |
| `ocean/bubble-stream.wav` | 13 giây | Bọt khí nhỏ dần khi xuống sâu |
| `ocean/deep-current.wav` | 18 giây | Dòng nước trầm nổi rõ khi xuống sâu |
| `ocean/shark-growl.wav` | 24 giây | Ba tiếng gầm cách quãng. Vị trí cá mập và hướng camera quyết định âm lượng và hướng trái/phải. |

Tạo lại nhạc Dream Core, dòng biển sâu và tiếng gầm bằng `python tools/generate-dream-ocean-audio.py` với NumPy. Hai vòng nước và bọt khí dùng `python tools/generate-ocean-audio.py`. Các tệp WAV đều được tạo ngoại tuyến. DxLib phát âm trực tiếp từ tài nguyên trong game.

Mở F1 hoặc rời cửa sổ game để tạm dừng âm thanh. Hai miền chuyển âm theo cùng tiến độ chuyển cảnh. Có thể chỉnh mức âm ở `Config::ButterflySound` và `Config::OceanSound`. Các bản âm bướm cũ và ghi công của chúng được lưu ở thư mục nguồn `butterfly/`.
