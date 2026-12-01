# Miền bướm đêm: dreamcore dịu

Ban đêm, miền bướm dùng màu tím ngọc trai, xanh ngọc và hồng phấn; cánh có ánh sáng nhẹ, quầng sáng mềm và nhịp thở chậm. Bướm bớt nghiêng và nhấp nhô, vẫn bay trên quỹ đạo cũ quanh các bệ. Những hạt sáng nhỏ và dải sương thấp trôi giữa các cụm mây. Mây gần và nhân vật giữ đủ sáng để đọc đường nhảy; cảnh xa hòa vào tím xanh.

Hiệu ứng đọc cùng giờ của bầu trời và cùng mức chuyển sang đại dương. Ban ngày giữ hình ảnh cũ. Khi nhảy 19→20, toàn bộ lớp mơ mờ đi cùng bướm; trong biển hoặc sau bậc 40 không hiện lại. F1 vẫn điều khiển giờ, vùng, bướm, sương và hậu kỳ. Cảnh độc lập của công cụ không giữ màu hoặc hạt từ miền mơ.

## Cách dựng

- `Config::Dream`: màu, độ sáng cánh, sương, quỹ đạo, bán kính/độ rõ quầng, lượng hạt và tốc độ.
- `Render::butterflyPose`: tái dùng bộ đệm pose sẵn có; màu vật liệu cập nhật khi mức chuyển đổi thay đổi, không nhân màu tích lũy.
- `DreamScene`: sprite Gaussian 64×64 tạo một lần bằng DxLib, mảng cố định cho quầng/hạt/sương, một lần gửi polygon cho lớp sáng. Không tạo vector/texture hoặc cấp phát mới mỗi khung.
- Hạt và quầng ở tọa độ thế giới, có kiểm tra độ sâu, không ghi đè Z. Quầng quá sát camera được làm mờ. Các hạt khi vòng lại có đầu/cuối mờ để tránh bật sáng đột ngột.
- Hậu kỳ bật hay tắt đều thấy quầng sáng. Sương tắt thì bỏ dải sương; HUD vẫn vẽ riêng sau cảnh 3D.

Không đổi Player/Cloud/Camera/Input, gameplay, thời điểm chuyển world, âm thanh, DxLib 3.24f hoặc thư viện. Không tạo ảnh/âm qua dịch vụ hoặc dùng credit.

## Kiểm chứng

Native checks kiểm tra đêm có hiệu ứng, ngày không bị đổi, tắt bướm/sương/hậu kỳ, mờ theo water amount, không hiện sau 40 và cảnh độc lập. Khung đóng băng giữ nguyên texture count và không cập nhật pose; phép so ảnh cho phép sai số lượng tử GPU rất nhỏ (tối đa 8 pixel, 3/255 mỗi kênh), không chấp nhận chuyển động thực.

Báo cáo và ảnh ở `docs/dream-butterfly-tests/`. Build Debug/Release x64 và kiểm tra EXE sau giải nén. Kiểm tra tự động không thay thế đánh giá cảm giác bằng tay hoặc đo FPS trên máy khác.
