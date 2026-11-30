param([ValidateSet('Debug','Release')][string]$Configuration='Release')
$ErrorActionPreference='Stop'
$vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$installation=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if(!$installation){throw 'Can Visual Studio 2022 va C++ v143.'}
& (Join-Path $installation 'MSBuild/Current/Bin/MSBuild.exe') (Join-Path $PSScriptRoot 'MahoutsukaiNoHimitsu.vcxproj') /p:Configuration=$Configuration /p:Platform=x64 /m /nologo /v:minimal
if($LASTEXITCODE -ne 0){throw 'Build game DxLib that bai.'}
