# Kiểm chứng hành trình DxLib ngày 01/12/2026

## Hành vi bản này

Một EXE và một hành trình. Bậc 1–19 có bướm, bậc 20 là mốc chuyển dần sang đại dương, miền nước kéo dài đến hết bậc 40. Đứng ở bậc 19 và nhìn về phía bậc 20 không thấy đại dương. Trong cú nhảy 19 → 20, cả cảnh nước và cá hiện dần, bướm mờ đi. Đứng ở mép bậc 20 cũng hoàn tất chuyển miền.

Cá mập dài 360 đơn vị bơi phía trên người chơi, chọn tọa độ ngẫu nhiên theo seed của lượt chơi. Nội suy liên tục cả vị trí và hướng giữa các điểm. Vùng bơi đi theo người chơi; các đàn cá thường/cá đuối giữ tọa độ world. Cá mập không có collider hoặc AI tấn công. Menu không có lựa chọn đại dương/debug riêng; F1 chỉ mở bảng thử nghiệm sau khi bắt đầu.

## Kết quả

- Một dự án Visual Studio chỉ build game. Debug x64 và Release x64 thành công, 0 cảnh báo, 0 lỗi. Không đưa ứng dụng Studio, Godot hoặc engine riêng lên repo.
- [Bộ kiểm tra native](journey-tests/ocean-verification.json): **56 nhóm đã qua**.
- Đã dùng controller/vật lý thật để nhảy từ bậc 19 sang 20, ghi từng khung mức chuyển và xác nhận có trạng thái trung gian rồi hoàn tất khi đáp. Camera nhìn sang miền nước khi đang đứng ở 19 vẫn không làm lộ nền/cá/bọt.
- Kiểm tra bậc 1 có bướm, bậc 20/40 có nước, bậc 41 ra khỏi miền, reset về bướm; nhảy đôi, đáp mây, rơi biển, checkpoint và hồi sinh đã qua.
- Kiểm tra 299 mối nối quỹ đạo ngẫu nhiên của cá mập: không nhảy vị trí hoặc quay gấp tại điểm nối, duy trì độ cao trên đầu player. Khi player đổi vị trí, vùng bơi đi theo; cá thường không bị kéo theo.
- Kiểm tra cả menu/ảnh tên game, bảng F1 sau Start, ngày–đêm, sương, shader/hậu kỳ, âm thanh và giải phóng tài nguyên. EXE Debug/Release mới build đều nạp xong và đóng sạch bằng giao thức chạy thử.
- Đã xem các ảnh renderer thật: bậc 19 chưa có nước, trạng thái chuyển giữa cú nhảy, bậc 20 đã vào nước và góc ngước nhìn cá mập trên đầu.

Kiểm tra gói ZIP ngoài dự án được ghi riêng ở `journey-tests/final-package-smoke.json`. Manifest trong ZIP và `SHA256SUMS.txt` đối chiếu từng tệp/gói. Chưa chơi tay trọn 50 bậc hoặc kiểm tra trên máy Windows khác; chưa đánh giá âm lượng bằng tai trên tai nghe người nhận.
