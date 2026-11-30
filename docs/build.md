# Biên dịch bản game DxLib

1. Cài Visual Studio 2022, workload phát triển C++ cho Windows và Windows SDK.
2. Đặt đúng DxLib 3.24f tại `C:\DxLib`, hoặc đặt biến môi trường `DXLIB_DIR` trỏ đến thư mục có `DxLib.h` và các `.lib`.
3. Chạy `./Build-DxLib.ps1 -Configuration Release`; bản Debug dùng `-Configuration Debug`.

EXE ở `bin/Release/MahoutsukaiNoHimitsu.exe` hoặc `bin/Debug/`. Thư viện C runtime liên kết tĩnh; runtime không cần cài Visual Studio hoặc DxLib. EXE tự tìm `assets/` cạnh nó hoặc trong thư mục cha.

`MahoutsukaiNoHimitsu.sln` chỉ chứa một dự án game, không tham chiếu AikaDxCore hoặc Studio. Shader được biên dịch bằng `fxc.exe` từ Windows SDK khi nguồn HLSL thay đổi. Không đổi phiên bản DxLib.

Sau khi build, đóng gói bản chơi bằng:

```powershell
python tools/package-dxlib.py package --source . --output dist/windows-x64
```

Lệnh tạo thư mục portable và ZIP; không đưa mã nguồn, PDB, model nguồn GLB/X của cá hoặc editor riêng vào ZIP. Python chỉ phục vụ đóng gói, không cần khi chơi.
