"""Xuất riêng game DxLib; không thay đổi cây nguồn đang phát triển engine."""

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import xml.etree.ElementTree as ET
import zipfile

NS = "http://schemas.microsoft.com/developer/msbuild/2003"
ET.register_namespace("", NS)
EXCLUDED_SOURCE = {"EditorApplication.cpp", "EditorApplication.h", "RenderStudio.cpp", "PlaySession.cpp", "PlaySession.h"}
TAG = "dxlib-journey-20261201"
PACKAGE_NAME = "MahoutsukaiNoHimitsu-DxLib-Journey-Windows-x64-2026-12-01"

README = """# 魔法使いの秘密 — Bí mật của phù thủy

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

Cần Windows, Visual Studio 2022 với C++ v143, Windows SDK và **DxLib 3.24f** tại `C:\\DxLib` hoặc biến `DXLIB_DIR`. Chạy `Build-DxLib.ps1`, hoặc mở `MahoutsukaiNoHimitsu.sln` rồi chọn Debug/Release x64. Solution chỉ có dự án game. Xem [hướng dẫn build](docs/build.md).

Repo phát hành này không chứa ứng dụng Crow Engine, Godot, Studio hoặc mã nguồn engine riêng. Các lớp đọc cảnh, vật liệu và va chạm mà game đang sử dụng được giữ để mã nguồn biên dịch độc lập; công cụ chỉnh cảnh F4 sẵn có trong game vẫn thuộc runtime hiện tại.

Xem [ghi công và giấy phép](CREDITS.md), [kiểm chứng](docs/validation.md). ZIP chơi chỉ có game và tài nguyên runtime.
"""

CREDITS = """# Ghi công và giấy phép

- Game: **魔法使いの秘密 / Bí mật của phù thủy**, 4Crown Studio.
- DxLib **3.24f**, tác giả Takumi Yamada: https://dxlib.xsrv.jp/ . Thông báo đầy đủ của DxLib và thành phần đi kèm ở `licenses/DxLib-3.24f.txt`.
- Font **Be Vietnam Pro**, SIL Open Font License 1.1: `assets/fonts/OFL.txt`.
- Butterfly by Polyfork — https://polyfork.dev/asset/butterfly-base — chọn **CC BY 4.0**, giấy phép ở `assets/models/butterfly/LICENSE.txt`.
- Clownfish by Polyfork — https://polyfork.dev/asset/clownfish-base — **CC BY 4.0**.
- Cardinalfish by Polyfork — https://polyfork.dev/asset/cardinalfish-base — **CC BY 4.0**.
- Stingray by Polyfork — https://polyfork.dev/asset/stingray-base — **CC BY 4.0**.
- Reef shark by Polyfork — https://polyfork.dev/asset/reef-shark-base — **CC BY 4.0**.

Bốn giấy phép loài cá đi kèm trong `assets/models/ocean/*-LICENSE.txt`. Các bản dùng trong game đã chuyển GLB sang MV1, đổi hệ trục, chuẩn hóa màu và bake animation; kích thước cá mập được phóng đại khi vẽ. Giấy phép CC BY 4.0: https://creativecommons.org/licenses/by/4.0/ .

Nền nước và bọt khí được tổng hợp bằng `tools/generate-ocean-audio.py`, không dùng bản thu bên ngoài. Ảnh logo và tên game do Shin cung cấp, giữ ảnh gốc và tạo bản sáng để dùng trên nền đen.
"""

BUILD = """# Biên dịch bản game DxLib

1. Cài Visual Studio 2022, workload phát triển C++ cho Windows và Windows SDK.
2. Đặt đúng DxLib 3.24f tại `C:\\DxLib`, hoặc đặt biến môi trường `DXLIB_DIR` trỏ đến thư mục có `DxLib.h` và các `.lib`.
3. Chạy `./Build-DxLib.ps1 -Configuration Release`; bản Debug dùng `-Configuration Debug`.

EXE ở `bin/Release/MahoutsukaiNoHimitsu.exe` hoặc `bin/Debug/`. Thư viện C runtime liên kết tĩnh; runtime không cần cài Visual Studio hoặc DxLib. EXE tự tìm `assets/` cạnh nó hoặc trong thư mục cha.

`MahoutsukaiNoHimitsu.sln` chỉ chứa một dự án game, không tham chiếu AikaDxCore hoặc Studio. Shader được biên dịch bằng `fxc.exe` từ Windows SDK khi nguồn HLSL thay đổi. Không đổi phiên bản DxLib.

Sau khi build, đóng gói bản chơi bằng:

```powershell
python tools/package-dxlib.py package --source . --output dist/windows-x64
```

Lệnh tạo thư mục portable và ZIP; không đưa mã nguồn, PDB, model nguồn GLB/X của cá hoặc editor riêng vào ZIP. Python chỉ phục vụ đóng gói, không cần khi chơi.
"""

BUILD_PS = """param([ValidateSet('Debug','Release')][string]$Configuration='Release')
$ErrorActionPreference='Stop'
$vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$installation=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if(!$installation){throw 'Can Visual Studio 2022 va C++ v143.'}
& (Join-Path $installation 'MSBuild/Current/Bin/MSBuild.exe') (Join-Path $PSScriptRoot 'MahoutsukaiNoHimitsu.vcxproj') /p:Configuration=$Configuration /p:Platform=x64 /m /nologo /v:minimal
if($LASTEXITCODE -ne 0){throw 'Build game DxLib that bai.'}
"""


def write(path, content, bom=False):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content.replace("\r\n", "\n"), encoding="utf-8-sig" if bom else "utf-8")


def copy(source, destination):
    if not source.is_file():
        raise FileNotFoundError(source)
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source, destination)


def assets(source, output, development):
    paths = []
    for folder in ["assets/fonts", "assets/models/clouds_v2"]:
        paths += [p for p in (source / folder).iterdir() if p.is_file() and p.suffix.lower() in {".ttf", ".txt", ".md", ".x", ".png", ".json"}]
    paths += [source / "assets/models/witch_inplace.x", source / "assets/models/witch_diffuse.png"]
    paths += [p for p in (source / "assets/models/butterfly").iterdir() if p.is_file() and (p.name in {"butterfly.mv1", "LICENSE.txt", "README.md", "README_original.txt"})]
    paths += [p for p in (source / "assets/models/ocean").iterdir() if p.is_file() and (p.suffix == ".mv1" or p.name.endswith("-LICENSE.txt"))]
    paths += [p for p in (source / "assets/images/branding").iterdir() if p.is_file() and (development or p.name.endswith("-light.png"))]
    paths += [p for p in (source / "assets/shaders").iterdir() if p.is_file() and p.suffix.lower() in ({".pso", ".vso", ".hlsl", ".ps1"} if development else {".pso", ".vso"})]
    paths += [p for p in (source / "assets/sounds/ocean").iterdir() if p.is_file() and p.suffix.lower() in {".wav", ".json"}]
    for path in paths:
        copy(path, output / path.relative_to(source))
    for name in ["MahoutsukaiNoHimitsu.scene"]:
        copy(source / "assets/scenes" / name, output / "assets/scenes" / name)
    # EXE mở bình thường dùng cảnh mặc định mà vẫn giữ menu và đoạn tên game.
    copy(source / "assets/scenes/MahoutsukaiNoHimitsu.scene", output / "assets/scenes/dxlib-scene.txt")
    for name in ["MahoutsukaiNoHimitsu.dxproject"]:
        copy(source / name, output / name)


def shortcuts(output, packaged):
    executable = "MahoutsukaiNoHimitsu.exe" if packaged else "bin\\Release\\MahoutsukaiNoHimitsu.exe"
    for name, project in [("Play-MahoutsukaiNoHimitsu.cmd", "")]:
        args = '--gpu=auto' + (f' --project "%~dp0{project}"' if project else '')
        write(output / name, f'@echo off\ncd /d "%~dp0"\nstart "" "%~dp0{executable}" {args}\n')


def snapshot(source, output, dxlib):
    files = [p for p in (source / "src").iterdir() if p.suffix.lower() in {".h", ".cpp"} and p.name not in EXCLUDED_SOURCE]
    for path in files:
        copy(path, output / "src" / path.name)
    # Tách phần vẽ cảnh/vật liệu mà game dùng khỏi hàm vẽ ứng dụng Studio riêng.
    shared_renderer = (source / "src/RenderStudio.cpp").read_text(encoding="utf-8-sig")
    marker = "void Render::drawStudio(const EditorApplication& app)"
    if shared_renderer.count(marker) != 1:
        raise ValueError("Khong xac dinh duoc ranh gioi renderer game/Studio")
    shared_renderer = shared_renderer.split(marker)[0].replace('#include "EditorApplication.h"\n', '#include "Camera.h"\n#include "Cloud.h"\n#include "EngineProject.h"\n')
    write(output / "src/RenderScene.cpp", shared_renderer, True)
    files.append(output / "src/RenderScene.cpp")
    project = ET.parse(source / "MahoutsukaiNoHimitsu.vcxproj")
    tree = project.getroot()
    for group in list(tree):
        if group.tag == f"{{{NS}}}ItemGroup":
            for item in list(group):
                if item.tag in {f"{{{NS}}}ClCompile", f"{{{NS}}}ClInclude", f"{{{NS}}}ProjectReference"}:
                    group.remove(item)
    group = ET.SubElement(tree, f"{{{NS}}}ItemGroup")
    for path in sorted(files):
        kind = "ClCompile" if path.suffix == ".cpp" else "ClInclude"
        ET.SubElement(group, f"{{{NS}}}{kind}", Include="src\\" + path.name)
    core = source / "AikaDxCore.vcxproj"
    if core.exists():
        target = ET.parse(core).getroot().find(f"{{{NS}}}Target[@Name='CompileGameShaders']")
        if target is not None:
            outputs = target.attrib["Outputs"]
            if "ocean.pso" not in outputs:
                target.set("Outputs", outputs + ";$(ProjectDir)assets\\shaders\\ocean.pso;$(ProjectDir)assets\\shaders\\ocean_veil.pso")
            tree.append(target)
    project.write(output / "MahoutsukaiNoHimitsu.vcxproj", encoding="utf-8", xml_declaration=True)
    guid = "{6E1F2C7A-3B4D-4E8F-9A1B-2C3D4E5F6A7B}"
    lines = ['Microsoft Visual Studio Solution File, Format Version 12.00', '# Visual Studio Version 17', f'Project("{{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}}") = "MahoutsukaiNoHimitsu", "MahoutsukaiNoHimitsu.vcxproj", "{guid}"', 'EndProject', 'Global', '\tGlobalSection(SolutionConfigurationPlatforms) = preSolution', '\t\tDebug|x64 = Debug|x64', '\t\tRelease|x64 = Release|x64', '\tEndGlobalSection', '\tGlobalSection(ProjectConfigurationPlatforms) = postSolution']
    for config in ['Debug', 'Release']:
        for kind in ['ActiveCfg', 'Build.0']:
            lines.append(f'\t\t{guid}.{config}|x64.{kind} = {config}|x64')
    lines += ['\tEndGlobalSection', 'EndGlobal', '']
    write(output / "MahoutsukaiNoHimitsu.sln", "\n".join(lines))
    assets(source, output, True)
    shortcuts(output, False)
    write(output / "README.md", README)
    write(output / "CREDITS.md", CREDITS)
    write(output / "docs/build.md", BUILD)
    write(output / "Build-DxLib.ps1", BUILD_PS, True)
    write(output / ".gitignore", ".vs/\nbin/\nobj/\ndist/\n*.user\n*.pdb\n*.obj\n*.log\nLog.txt\n.env\n.env.*\n__pycache__/\n")
    for tool in ["package-dxlib.py", "generate-ocean-audio.py"]:
        copy(source / "tools" / tool, output / "tools" / tool)
    for name in ["README.md", "OFL.txt"]:
        copy(source / "assets/fonts" / name, output / "assets/fonts" / name)
    copy(source / "assets/sounds/README.md", output / "assets/sounds/README.md")
    notice = dxlib / "DxLib.txt"
    data = notice.read_bytes()
    try:
        text = data.decode("utf-8-sig")
    except UnicodeDecodeError:
        text = data.decode("cp932")
    write(output / "licenses/DxLib-3.24f.txt", text)
    return {"source_files": len(files), "output": str(output), "excluded": sorted(EXCLUDED_SOURCE)}


def package(source, output):
    portable = output / PACKAGE_NAME
    portable.mkdir()
    copy(source / "bin/Release/MahoutsukaiNoHimitsu.exe", portable / "MahoutsukaiNoHimitsu.exe")
    assets(source, portable, False)
    shortcuts(portable, True)
    for name in ["CREDITS.md", "licenses/DxLib-3.24f.txt"]:
        copy(source / name, portable / name)
    write(portable / "README.md", README.split("## Biên dịch mã nguồn")[0] + "\nGiấy phép và ghi công: xem CREDITS.md.\n")
    manifest = {"tag": TAG, "title": "魔法使いの秘密", "platform": "Windows x64", "dxlib": "3.24f", "shark_length": 360, "shark_motion": "smooth random waypoints overhead following player", "journey": {"butterflies_first": 1, "transition_stair": 20, "ocean_last": 40, "debug": "F1 after Start"}, "files": []}
    for path in sorted(portable.rglob("*")):
        if path.is_file():
            manifest["files"].append({"path": path.relative_to(portable).as_posix(), "bytes": path.stat().st_size, "sha256": hashlib.sha256(path.read_bytes()).hexdigest()})
    write(portable / "manifest.json", json.dumps(manifest, indent=2, ensure_ascii=False) + "\n")
    archive = output / (PACKAGE_NAME + ".zip")
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zipped:
        for path in sorted(portable.rglob("*")):
            if path.is_file():
                zipped.write(path, path.relative_to(output))
    checksum = hashlib.sha256(archive.read_bytes()).hexdigest()
    write(output / "SHA256SUMS.txt", f"{checksum}  {archive.name}\n")
    return {"archive": str(archive), "bytes": archive.stat().st_size, "sha256": checksum, "runtime_files": len(manifest["files"])}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["snapshot", "package"])
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--dxlib", type=Path, default=Path("C:/DxLib"))
    args = parser.parse_args()
    source, output = args.source.resolve(), args.output.resolve()
    if output.exists():
        raise FileExistsError(f"Thu muc dich phai moi: {output}")
    output.mkdir(parents=True)
    result = snapshot(source, output, args.dxlib.resolve()) if args.action == "snapshot" else package(source, output)
    print(json.dumps(result, ensure_ascii=True, indent=2))
