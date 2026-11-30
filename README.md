# 魔法使いの秘密 — Bí mật của phù thủy

Game C++17 + **DxLib 3.24f** cho Windows x64: chạy, lấy đà và nhảy đôi qua 50 bậc mây.

## Tải bản chơi

Tải ZIP Windows x64 trong [GitHub Releases](https://github.com/nqxw1kqw/lillte-cloud-mage/releases/latest), giải nén toàn bộ rồi mở **MahoutsukaiNoHimitsu.exe**. Giữ thư mục `assets/` cạnh EXE. Người chơi không cần Visual Studio, Python hoặc cài DxLib.

Chọn **Bắt đầu hành trình** để xem logo 4Crown Studio, ảnh tên game **魔法使いの秘密**, rồi chơi từ bậc 1. Đây là **một hành trình liên tục trong cùng EXE**: miền bướm từ bậc 1 tới mốc 20, đại dương từ mốc 20 đến hết bậc 40.

Đứng ở bậc 19 chưa nhìn thấy đại dương. Trong cú nhảy từ 19 sang 20, cảnh nước, cá và âm thanh hiện dần, bướm mờ đi; khi vào bậc 20 thì hoàn tất chuyển miền. Không có menu hoặc bản chơi đại dương riêng.

Sau khi bắt đầu chơi, nhấn **F1** để mở/đóng bảng thử nghiệm. F1 không mở debug trong menu hay đoạn giới thiệu. Muốn kiểm tra nhanh các bậc, dùng F1 → Kiểm thử → Bậc đích → Đứng lên bậc đích.

## Bản DxLib này có gì?

- Đường chơi 50 bậc, checkpoint mỗi 5 bậc, mây trượt/ẩn hiện/tan và đảo nghỉ.
- Miền bướm từ bậc 1–19; bậc **20 là mốc chuyển dần** sang đại dương. **Đại dương lơ lửng kéo dài tới hết bậc 40**, với cá hề, cá cardinal, cá đuối và cá mập dài **360 đơn vị**, gần 19 bề rộng mây. Cá mập chọn các điểm ngẫu nhiên phía trên người chơi và bơi mượt giữa các điểm đó; ngước camera lên để nhìn rõ.
- Bọt khí, sương nước, tia trăng, ngày–đêm, ngân hà, shader mây, bóng nhân vật và hậu kỳ.
- Nền nước và bọt khí được tổng hợp trên máy, không cần API hay credit. Âm tự dừng khi tạm dừng hoặc mất focus.
- Viền checkpoint nằm trong cảnh 3D, nhận độ sâu và mờ theo sương.
- Tên game chính thức, ảnh tên game và logo studio đã có trong luồng mở đầu.

## Điều khiển

| Phím | Tác dụng |
|---|---|
| WASD / mũi tên | Di chuyển theo camera |
| Shift | Chạy nhanh để lấy đà |
| Space / chuột trái | Nhảy; thả rồi bấm thêm một lần để nhảy đôi |
| Chuột | Xoay camera |
| Q / E | Xoay nhân vật |
| R | Chơi lại từ đầu |
| Esc | Tạm dừng / xác nhận thoát |
| F11 | Cửa sổ / toàn màn hình |
| F1 | Bảng thử nghiệm và hiển thị |

Rơi xuống biển sẽ thua; sau thời gian chờ, bấm nhảy để về checkpoint. Checkpoint chưa lưu qua lần đóng game.

## Biên dịch mã nguồn

Cần Windows, Visual Studio 2022 với C++ v143, Windows SDK và **DxLib 3.24f** tại `C:\DxLib` hoặc biến `DXLIB_DIR`. Chạy `Build-DxLib.ps1`, hoặc mở `MahoutsukaiNoHimitsu.sln` rồi chọn Debug/Release x64. Solution chỉ có dự án game. Xem [hướng dẫn build](docs/build.md).

Repo phát hành này không chứa ứng dụng Crow Engine, Godot, Studio hoặc mã nguồn engine riêng. Các lớp đọc cảnh, vật liệu và va chạm mà game đang sử dụng được giữ để mã nguồn biên dịch độc lập; công cụ chỉnh cảnh F4 sẵn có trong game vẫn thuộc runtime hiện tại.

Xem [ghi công và giấy phép](CREDITS.md), [kiểm chứng](docs/validation.md). ZIP chơi chỉ có game và tài nguyên runtime.
