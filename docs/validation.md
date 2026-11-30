# Kiểm chứng bản DxLib phát hành ngày 01/12/2026

- Biên dịch từ bộ nguồn chỉ dành cho game, một project Visual Studio; cả Debug x64 và Release x64 thành công với 0 cảnh báo, 0 lỗi.
- 53 tệp nguồn/header sao chép giữ nguyên byte so với bản đang phát triển. `RenderScene.cpp` giữ phần vẽ cảnh, texture, vật liệu và ánh sáng dùng chung; phần giao diện ứng dụng Studio riêng đã được bỏ khỏi bản xuất. Không đưa EditorApplication, RenderStudio, PlaySession, dự án Studio, Godot hoặc các engine riêng lên repo này.
- Bộ kiểm tra native đại dương đã qua **48 nhóm** với thư mục làm việc là bộ nguồn xuất. Có kiểm tra menu vào hành trình, đại dương, chế độ thử nghiệm, giữ đoạn tên game và bật/tắt F1 trong Release. Trình kiểm tra dùng cùng mã game; nó cũng khởi động và đóng sạch EXE Debug/Release mới build từ bộ nguồn xuất. Xem [báo cáo tự động](release-tests/ocean-verification.json).
- Các nhóm gồm vùng nước bậc 21–30, cá/cá mập/bọt khí, hoạt ảnh, ngày–đêm, sương, viền checkpoint, âm thanh, nhảy/nhảy đôi, đáp mây, rơi biển, hồi sinh, reset và đổi toàn màn hình.
- ZIP đã kiểm tra CRC, số lượng, dung lượng và SHA-256 của đủ **68 tệp** trong manifest. Gói chỉ chứa một EXE cùng tài nguyên và giấy phép; không có mã nguồn, PDB hay ứng dụng engine.
- Gói cuối đã giải nén lại ngoài dự án, khởi động từ một thư mục làm việc trống: EXE ở menu/hành trình, đại dương ban ngày và đại dương ban đêm đều báo nạp xong và đóng sạch. Xem [kiểm tra gói cuối](release-tests/final-package-smoke.json).
- Đã giải nén bản chuẩn bị sang thư mục Temp ngoài dự án và mở chính EXE đó: menu hiện đúng **魔法使いの秘密**, logo 4Crown Studio hiện được và vào màn chơi bậc 1 với chữ tiếng Việt có dấu. Sau đó đã bổ sung lối chọn đại dương và thử nghiệm ngay trong menu, kiểm tra lại bằng renderer native DxLib. Hai ảnh mở đầu và model đại dương có đủ trong manifest.
- EXE dùng C runtime liên kết tĩnh; bảng import chỉ có DLL hệ thống Windows. Không cần cài Visual Studio hoặc DxLib để chơi.

Kiểm tra giao diện bằng Computer Use đã được người dùng dừng bằng Esc sau khi vào game; không tiếp tục thao tác cửa sổ. Chưa chơi tay trọn 50 bậc hoặc xác nhận trên máy Windows khác. Âm lượng chưa được đánh giá bằng tai trên tai nghe của người nhận.

Trong release có `SHA256SUMS.txt`; bên trong ZIP có `manifest.json` với checksum của từng tệp. Giữ `assets/` cạnh EXE khi chép game.
