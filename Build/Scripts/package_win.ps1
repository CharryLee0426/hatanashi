# Packages Hatanashi for Windows x64, then starts the packaged game with -HataSmoke and requires its PASS line.
#   powershell -ExecutionPolicy Bypass -File Build\Scripts\package_win.ps1 [-Config Development|Shipping] [-Engine DIR] [-SmokeTimeout SECONDS] [-Jobs N]
#     [-Autoplay slice,boss:real,death,save] [-TestOnly]
param(
    [ValidateSet('Development', 'Shipping')][string]$Config = 'Development',
    [string]$Engine = '',
    [int]$SmokeTimeout = 300,
    [int]$Jobs = 0,
    [switch]$RebuildBootMap,
    [string[]]$Autoplay = @(),
    [switch]$TestOnly
)
$ErrorActionPreference = 'Stop'

# The Microsoft Store alias answers to "python" without being Python, so each candidate must prove itself.
# The engine ships its own copy, which also works when Python is not installed.
$candidates = @('python', 'python3')
foreach ($root in @($Engine, $env:UE_ROOT, 'C:\Program Files\Epic Games\UE_5.8')) {
    if ($root) { $candidates += Join-Path $root 'Engine\Binaries\ThirdParty\Python3\Win64\python.exe' }
}
$python = $null
foreach ($candidate in $candidates) {
    if (-not (Get-Command $candidate -ErrorAction SilentlyContinue)) { continue }
    $answer = & $candidate -c 'import sys; print(sys.version_info >= (3, 9))'
    if ($LASTEXITCODE -eq 0 -and $answer -eq 'True') { $python = $candidate; break }
}
if (-not $python) { Write-Error 'Python 3.9 or later is needed; install it, or pass -Engine.' }

$arguments = @((Join-Path $PSScriptRoot 'package.py'), '--config', $Config, '--smoke-timeout', $SmokeTimeout, '--jobs', $Jobs)
if ($Engine) { $arguments += @('--engine', $Engine) }
if ($RebuildBootMap) { $arguments += '--rebuild-boot-map' }
if ($Autoplay.Count) { $arguments += @('--autoplay') + $Autoplay }
if ($TestOnly) { $arguments += '--test-only' }
& $python @arguments
exit $LASTEXITCODE
