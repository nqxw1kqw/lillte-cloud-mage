@echo off
cd /d "%~dp0"
start "" "%~dp0bin\Release\MahoutsukaiNoHimitsu.exe" --gpu=auto --project "%~dp0OceanPreview.dxproject"
