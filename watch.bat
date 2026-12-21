@echo off
chcp 65001 >nul
rem 双击即可：守护模式常驻，检测到游戏进程就自动注入 CastSpellBy114.dll。
rem 挂着这个窗口即可，不用每次手动注入；关闭窗口即停止守护。
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0watch.ps1"
echo.
pause
