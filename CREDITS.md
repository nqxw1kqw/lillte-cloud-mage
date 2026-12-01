# Ghi công và giấy phép

- Game: **魔法使いの秘密 / Bí mật của phù thủy**, 4Crown Studio.
- DxLib **3.24f**, tác giả Takumi Yamada: https://dxlib.xsrv.jp/ . Thông báo đầy đủ của DxLib và thành phần đi kèm ở `licenses/DxLib-3.24f.txt`.
- Font Nhật chính thức **Zen Maru Gothic Regular**, SIL Open Font License 1.1: `assets/fonts/ZenMaruGothic-OFL.txt`.
- Font **Be Vietnam Pro**, SIL Open Font License 1.1: `assets/fonts/OFL.txt`.
- Butterfly by Polyfork — https://polyfork.dev/asset/butterfly-base — chọn **CC BY 4.0**, giấy phép ở `assets/models/butterfly/LICENSE.txt`.
- Clownfish by Polyfork — https://polyfork.dev/asset/clownfish-base — **CC BY 4.0**.
- Cardinalfish by Polyfork — https://polyfork.dev/asset/cardinalfish-base — **CC BY 4.0**.
- Stingray by Polyfork — https://polyfork.dev/asset/stingray-base — **CC BY 4.0**.
- Reef shark by Polyfork — https://polyfork.dev/asset/reef-shark-base — **CC BY 4.0**.

Bốn giấy phép loài cá đi kèm trong `assets/models/ocean/*-LICENSE.txt`. Các bản dùng trong game đã chuyển GLB sang MV1, đổi hệ trục, chuẩn hóa màu và bake animation; kích thước cá mập được phóng đại khi vẽ. Giấy phép CC BY 4.0: https://creativecommons.org/licenses/by/4.0/ .

Âm cảnh chính của miền bướm được tạo bằng **ElevenLabs** (https://elevenlabs.io), model `eleven_text_to_sound_v2`, rồi cân âm/chuyển WAV/xử lý vòng lặp bằng `tools/prepare-butterfly-audio.py`. Ghi công đầy đủ và điều kiện sử dụng ở `assets/sounds/butterfly/ATTRIBUTION.txt`. Âm ElevenLabs từ gói Free dành cho bản thử phi thương mại; không gán giấy phép mã nguồn của game cho tài nguyên này.

Lớp gió nhẹ và bản âm bướm tổng hợp dự phòng dùng `tools/generate-butterfly-audio.py`; nền nước/bọt khí dùng `tools/generate-ocean-audio.py`; tiếng nhảy/nhảy đôi/đáp mây dùng `tools/generate-gameplay-audio.py`. Ba âm thao tác được tổng hợp hoàn toàn offline, không lấy bản thu bên ngoài hoặc dùng thêm credit. Game chỉ phát file có sẵn, không cần API key hoặc credit khi chơi. Ảnh logo và tên game do Shin cung cấp, giữ ảnh gốc và tạo bản sáng để dùng trên nền đen.
