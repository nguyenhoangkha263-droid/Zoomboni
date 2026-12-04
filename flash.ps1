# ==============================================================================
# Flash Script for STM8S003F3P6 using stm8flash and ST-Link (SWIM)
# ==============================================================================
[CmdletBinding()]
param(
    [switch]$Unlock,
    [string]$Part = "stm8s003f3",
    [string]$Programmer = "stlinkv2"
)

$ErrorActionPreference = "Stop"

Write-Host "==========================================" -ForegroundColor Cyan
Write-Host "STM8 Flash Utility via ST-Link (SWIM)" -ForegroundColor Cyan
Write-Host "==========================================" -ForegroundColor Cyan

$ProjectDir = $PSScriptRoot
$ToolsDir   = Join-Path $ProjectDir "tools"
$FlashTool  = Join-Path $ToolsDir "stm8flash.exe"
$Firmware   = Join-Path $ProjectDir "build\main.ihx"

# 1. Kiem tra cong cu stm8flash
if (-not (Test-Path $FlashTool)) {
    Write-Error "Khong tim thay stm8flash.exe tai: $FlashTool"
    exit 1
}

# 2. Kiem tra file firmware, neu chua co thi tu dong build
if (-not (Test-Path $Firmware)) {
    Write-Host "Chua tim thay firmware main.ihx. Dang tien hanh build..." -ForegroundColor Yellow
    & "$ProjectDir\build.ps1"
    if (-not (Test-Path $Firmware)) {
        Write-Error "Build that bai, khong tim thay $Firmware de nap."
        exit 1
    }
}

# 3. Neu yeu cau Unlock MCU (xoa Option Bytes write protection)
if ($Unlock) {
    Write-Host "`nDang mo khoa Flash (Unlock Option Bytes) cho MCU $Part..." -ForegroundColor Yellow
    & $FlashTool -c $Programmer -p $Part -u
    if ($LASTEXITCODE -ne 0) {
        Write-Error "Mo khoa that bai voi ma loi $LASTEXITCODE"
        exit $LASTEXITCODE
    }
    Write-Host "Mo khoa thanh cong!" -ForegroundColor Green
}

# 4. Tien hanh nap firmware vao Flash
Write-Host "`nDang nap firmware vao MCU ($Part) qua $Programmer..." -ForegroundColor Yellow
Write-Host "Lenh: stm8flash.exe -c $Programmer -p $Part -w `"$Firmware`"" -ForegroundColor DarkGray

& $FlashTool -c $Programmer -p $Part -w "$Firmware"

if ($LASTEXITCODE -eq 0) {
    Write-Host "`n==========================================" -ForegroundColor Cyan
    Write-Host "NAP FIRMWARE THANH CONG!" -ForegroundColor Green
    Write-Host "==========================================" -ForegroundColor Cyan
} else {
    Write-Host "`n==========================================" -ForegroundColor Red
    Write-Host "NAP FIRMWARE THAT BAI (Exit Code: $LASTEXITCODE)" -ForegroundColor Red
    Write-Host "==========================================" -ForegroundColor Red
    Write-Host "`nHuong dan khac phuc:" -ForegroundColor Yellow
    Write-Host "1. Neu loi 'The following device has no driver' hoac 'Could not open USB device':" -ForegroundColor White
    Write-Host "   -> Can gan driver WinUSB cho ST-Link bang cong cu Zadig tai:" -ForegroundColor Cyan
    Write-Host "      $ToolsDir\zadig.exe" -ForegroundColor Green
    Write-Host "   -> Cach lam:" -ForegroundColor White
    Write-Host "      + Mo tools\zadig.exe" -ForegroundColor White
    Write-Host "      + Vao Options -> Chon 'List All Devices'" -ForegroundColor White
    Write-Host "      + Chon thiet bi 'STM32 STLink' (hoac ST-LINK V2)" -ForegroundColor White
    Write-Host "      + O muc Target Driver ben phai chon 'WinUSB' roi click 'Install Driver' (hoac 'Replace Driver')" -ForegroundColor White
    Write-Host "2. Neu chip bao loi write-protected:" -ForegroundColor White
    Write-Host "   -> Chay lenh: .\flash.ps1 -Unlock" -ForegroundColor Cyan
    Write-Host "3. Kiem tra 4 day noi SWIM giua ST-Link va STM8:" -ForegroundColor White
    Write-Host "   -> ST-Link 3.3V  -> STM8 3.3V / VDD" -ForegroundColor White
    Write-Host "   -> ST-Link SWIM  -> STM8 SWIM (Pin PD1)" -ForegroundColor White
    Write-Host "   -> ST-Link GND   -> STM8 GND" -ForegroundColor White
    Write-Host "   -> ST-Link RESET -> STM8 NRST (Pin 4)" -ForegroundColor White
    exit $LASTEXITCODE
}
