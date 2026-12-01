# Font đóng gói

- `BeVietnamPro-Regular.ttf`: font Be Vietnam Pro, giấy phép SIL OFL 1.1 (`OFL.txt`), lấy từ [google/fonts](https://github.com/google/fonts/tree/main/ofl/bevietnampro).
- `ZenMaruGothic-Regular.ttf`: font Nhật chính thức, **Zen Maru Gothic**, 3.832.756 byte (khoảng 3,66 MiB), nguồn [Google Fonts](https://github.com/google/fonts/tree/main/ofl/zenmarugothic), SIL OFL 1.1 (`ZenMaruGothic-OFL.txt`). Người chơi không cần cài font.
- Game nạp `.ttf`/`.otf` bằng `AddFontResourceExW(FR_PRIVATE)`, chọn `Config::FONT_FACE` là `Zen Maru Gothic`. Tên game và HUD đều dùng font đóng gói. Be Vietnam Pro dành cho công cụ tiếng Việt.
- Font Nhật dự phòng: Yu Gothic UI rồi Meiryo. Công cụ tiếng Việt dự phòng Segoe UI rồi Arial.
- Không chép font của Windows vào đây vì giấy phép không cho phép phân phối lại.
