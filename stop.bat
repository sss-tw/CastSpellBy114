@echo off
chcp 65001 >nul
rem 双击即可：停止守护进程，并从游戏进程卸载 CastSpellBy114.dll（恢复原保护）。
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0stop.ps1"
echo.
pause
