$ErrorActionPreference = 'Stop'
$compiler = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\*\x64\fxc.exe" |
    Sort-Object FullName -Descending | Select-Object -First 1
if (-not $compiler) { throw 'Can cai Windows SDK (fxc.exe) de bien dich shader.' }

function Compile-Shader([string]$Profile, [string]$Entry, [string]$InFile, [string]$OutFile, [string]$Label) {
    & $compiler.FullName /nologo /T $Profile /E $Entry /O3 /WX /Fo (Join-Path $PSScriptRoot $OutFile) (Join-Path $PSScriptRoot $InFile)
    if ($LASTEXITCODE -ne 0) { throw "Bien dich $Label that bai." }
}

Compile-Shader 'ps_4_0' 'main'        'sky.hlsl'            'sky.pso'            'bau troi'
Compile-Shader 'vs_4_0' 'vertex_main' 'cloud.hlsl'          'cloud.vso'          'vertex shader may'
Compile-Shader 'ps_4_0' 'pixel_main'  'cloud.hlsl'          'cloud.pso'          'pixel shader may'
Compile-Shader 'vs_4_0' 'vertex_main' 'sea.hlsl'            'sea.vso'            'vertex shader bien'
Compile-Shader 'ps_4_0' 'pixel_main'  'sea.hlsl'            'sea.pso'            'pixel shader bien'
Compile-Shader 'ps_4_0' 'main'        'title_backdrop.hlsl' 'title_backdrop.pso' 'nen title'
Compile-Shader 'ps_4_0' 'main'        'logo_reveal.hlsl'    'logo_reveal.pso'    'logo reveal'
Compile-Shader 'ps_4_0' 'extract_main' 'post.hlsl' 'post_extract.pso' 'tach vung sang'
Compile-Shader 'ps_4_0' 'blur_main' 'post.hlsl' 'post_blur.pso' 'lam mo quang sang'
Compile-Shader 'ps_4_0' 'composite_main' 'post.hlsl' 'post_composite.pso' 'ghep canh va lam sac'
Compile-Shader 'ps_4_0' 'base_main' 'sky.hlsl' 'sky_base.pso' 'nen troi nua co'
Compile-Shader 'ps_4_0' 'detail_main' 'sky.hlsl' 'sky_detail.pso' 'chi tiet troi net goc'
Compile-Shader 'vs_4_0' 'vertex_main' 'galaxy.hlsl' 'galaxy.vso' 'chuyen dong sao tren GPU'
Compile-Shader 'ps_4_0' 'pixel_main' 'galaxy.hlsl' 'galaxy.pso' 'hat sao GPU'

Compile-Shader 'ps_4_0' 'background_main' 'ocean.hlsl' 'ocean.pso' 'mien nuoc'
Compile-Shader 'ps_4_0' 'veil_main' 'ocean.hlsl' 'ocean_veil.pso' 'anh sang nuoc'
