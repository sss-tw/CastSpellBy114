# 停止：①结束守护进程（injector --watch）②从游戏进程卸载 CastSpellBy114.dll
# （卸载会停掉抑制线程、恢复客户端原 taint 保护）。
# 用法：右键本文件“用 PowerShell 运行”，或：
#   powershell -ExecutionPolicy Bypass -File stop.ps1
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

function Find-File($name) {
    foreach ($p in @((Join-Path $root $name), (Join-Path $root "build\$name"))) {
        if (Test-Path $p) { return $p }
    }
    return $null
}
$inj = Find-File "injector.exe"
if (-not $inj) { Write-Host "找不到 injector.exe（脚本同目录或 build\ 下）" -ForegroundColor Red; exit 1 }

# ① 先停守护进程，免得它马上又把 DLL 注回去。
$daemon = Get-Process -Name injector -ErrorAction SilentlyContinue
if ($daemon) {
    Write-Host ("停止守护进程：" + (($daemon.Id) -join ", "))
    $daemon | Stop-Process -Force
    Start-Sleep -Milliseconds 300
} else {
    Write-Host "没有在跑的守护进程。"
}

# ② 从游戏进程卸载 DLL（若游戏没开或未注入，injector 会提示）。
& $inj --unload "CastSpellBy114.dll"

Write-Host ""
Write-Host "已停止。" -ForegroundColor Green
