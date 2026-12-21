# 一键注入 CastSpellBy114.dll 到正在运行的游戏进程（一次性）。
# 用法：进到游戏里（站在世界里），右键本文件“用 PowerShell 运行”，或在终端执行：
#   powershell -ExecutionPolicy Bypass -File inject.ps1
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

# 只认游戏本体（_classic_era_\WowClassic.exe），排除启动器 relay 的同名进程。
$proc = Get-Process -Name WowClassic -ErrorAction SilentlyContinue |
        Where-Object { $_.Path -like '*_classic_era_*' } | Select-Object -First 1
if (-not $proc) {
    Write-Host "没找到游戏进程。请先启动游戏并进入到角色所在的世界里，再运行本脚本。" -ForegroundColor Red
    exit 1
}

Write-Host ("注入目标 pid={0}" -f $proc.Id)
& $inj $dll $proc.Id

Start-Sleep -Milliseconds 600
$log = "$dll.log"
if (Test-Path $log) {
    Write-Host "--- 最近日志 ---"
    Get-Content $log -Tail 6
}
Write-Host ""
Write-Host "完成。游戏里试：/run CastSpellByName(`"霜甲术`")" -ForegroundColor Green
