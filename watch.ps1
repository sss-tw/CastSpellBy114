# 守护模式：常驻后台，检测到游戏本体进程就自动注入 CastSpellBy114.dll，
# 游戏退出再启动会自动再注入；不重复注入同一进程。启动一次挂着即可。
# 用法：右键本文件“用 PowerShell 运行”，或在终端执行：
#   powershell -ExecutionPolicy Bypass -File watch.ps1
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

# 同时兼容“脚本同目录”（发布包扁平布局）和“build 子目录”（源码树布局）。
function Find-File($name) {
    foreach ($p in @((Join-Path $root $name), (Join-Path $root "build\$name"))) {
        if (Test-Path $p) { return $p }
    }
    return $null
}
$dll = Find-File "CastSpellBy114.dll"
$inj = Find-File "injector.exe"

if (-not $dll) { Write-Host "找不到 CastSpellBy114.dll（脚本同目录或 build\ 下）" -ForegroundColor Red; exit 1 }
if (-not $inj) { Write-Host "找不到 injector.exe（脚本同目录或 build\ 下）" -ForegroundColor Red; exit 1 }

# injector 自带进程识别与守护循环，这里只负责把它拉起来。
& $inj --watch $dll
