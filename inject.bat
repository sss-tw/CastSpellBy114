@echo off
chcp 65001 >nul
rem 双击即可：自动找到游戏进程并注入 castopen20.dll。
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0inject.ps1"
echo.
pause
