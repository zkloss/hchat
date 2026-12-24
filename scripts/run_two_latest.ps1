param(
    [string]$ExePath = ""
)

# Update these paths if Qt/MinGW are installed elsewhere, or configure QT_BIN / MINGW_BIN in your environment.
$qtBin = if ($env:QT_BIN) { $env:QT_BIN } else { "C:\Qt\5.15.2\mingw81_64\bin" }
$mingwBin = if ($env:MINGW_BIN) { $env:MINGW_BIN } else { "C:\Qt\Tools\mingw810_64\bin" }
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$projectDir = Split-Path -Parent $scriptDir

if ([string]::IsNullOrWhiteSpace($ExePath)) {
    $ExePath = Join-Path $projectDir "build\Desktop_Qt_5_15_2_MinGW_64_bit-Debug\debug\hchat.exe"
}

if (-not (Test-Path -LiteralPath $ExePath)) {
    Write-Host "Client executable not found: $ExePath" -ForegroundColor Red
    exit 1
}

if (-not (Test-Path -LiteralPath $qtBin)) {
    Write-Host "Qt runtime path not found: $qtBin" -ForegroundColor Red
    exit 1
}

if (-not (Test-Path -LiteralPath $mingwBin)) {
    Write-Host "MinGW runtime path not found: $mingwBin" -ForegroundColor Red
    exit 1
}

$env:PATH = "$qtBin;$mingwBin;" + $env:PATH

Start-Process -FilePath $ExePath -WorkingDirectory (Split-Path -Parent $ExePath)
Start-Sleep -Milliseconds 700
Start-Process -FilePath $ExePath -WorkingDirectory (Split-Path -Parent $ExePath)

Write-Host "Started two client windows." -ForegroundColor Green
