@echo off
chcp 65001 >nul
rem 双击即可：自动找到游戏进程并注入一次 CastSpellBy114.dll。
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0inject.ps1"
echo.
pause
