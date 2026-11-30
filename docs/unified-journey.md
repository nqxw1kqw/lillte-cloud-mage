# Một hành trình: bướm → đại dương

Theo yêu cầu ngày 01/12/2026, game chỉ có một luồng chơi chính. Menu giữ Bắt đầu hành trình, Thoát game và Giảm chuyển động. Không có nút chọn màn đại dương hoặc chế độ thử nghiệm riêng.

- Bậc 1–19: miền bướm.
- Bậc 20: mốc chuyển. Đứng ở bậc 19 chưa thấy nền nước, cá hoặc bọt khí. Khi bay từ 19 về phía 20, world đại dương hiện dần; bướm mờ dần theo cùng mức chuyển.
- Từ bậc 20 đến hết 40: miền đại dương. Cảnh hoàn tất chuyển ngay cả khi nhân vật đáp ở mép mây 20, không cần đi tới tâm mây.
- Bậc 41–50 giữ phần cuối của đường mây hiện có. Khi rời bậc 40, miền nước mờ đi.

Độ chuyển nằm trong `EnvironmentRegion` của từng `Game`, cập nhật theo bước mô phỏng và hướng bay giữa các bậc. Camera quay trên bậc 19 không làm lộ miền nước. Render chỉ đọc độ chuyển, không tự chạy đồng hồ; mở F1, mất focus hoặc tạm dừng không làm quá trình này tự tiến. Âm thanh dùng cùng độ chuyển với hình ảnh. Reset về miền bướm; hồi sinh hoặc dịch chuyển thử nghiệm chọn đúng miền của bậc hiện tại.

F1 chỉ mở bảng thử nghiệm sau khi bắt đầu game, không hoạt động ở menu hoặc intro. Muốn thử nhanh bậc 19/20/40: bắt đầu chơi → F1 → Kiểm thử → Bậc đích → Đứng lên bậc đích. Đóng F1 để tiếp tục nhảy. Bản phát hành không kèm các lối tắt đại dương riêng.

Cá mập giữ chiều dài 360 đơn vị, không có collider/AI tấn công. Nó bơi phía trên người chơi, chọn tọa độ ngẫu nhiên theo seed của lượt chơi; nội suy vị trí và hướng giữa các điểm để không dịch chuyển tức thời. Khi người chơi di chuyển, vùng bơi của cá mập đi theo trên đầu; cá thường và cá đuối vẫn bơi trong world. Ngước camera để nhìn rõ cá mập. Các thông số chạy, nhảy, nhảy đôi, va chạm mây và biển không đổi trong lần sửa này.

Nguồn chính: `src/Config.h`, `src/EnvironmentRegion.h/.cpp`, `src/Game.h/.cpp`, `src/Render.h/.cpp`. `tools/package-dxlib.py` xuất nguồn chỉ dành cho game và gói một EXE cùng tài nguyên. Giữ engine/Studio/Godot riêng trên máy.
