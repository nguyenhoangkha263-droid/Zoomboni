$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

$ocd = "tools\openocd\xpack-openocd-0.12.0-7"
if (-not (Test-Path "$ocd\bin\openocd.exe")) { throw "Missing $ocd\bin\openocd.exe" }

# 1. Chay toan bo bo test tu dong
Write-Host "==========================================" -ForegroundColor Cyan
Write-Host "[1/3] Running automated test suite..." -ForegroundColor Cyan
Write-Host "==========================================" -ForegroundColor Cyan
python -m tests.test_controller
if ($LASTEXITCODE -ne 0) { throw "Tests failed" }

# 2. Chuan bi thu muc script stripped cho OpenOCD STM8 (chi 3 file can thiet thay vi 1.033 file)
Write-Host "`n==========================================" -ForegroundColor Cyan
Write-Host "[2/3] Preparing minimal STM8 OpenOCD scripts (3 files vs 1033 files)..." -ForegroundColor Cyan
Write-Host "==========================================" -ForegroundColor Cyan
$stm8_scripts = "tools\openocd_scripts_stm8"
if (Test-Path $stm8_scripts) { Remove-Item $stm8_scripts -Recurse -Force }
New-Item -ItemType Directory -Path "$stm8_scripts\interface" -Force | Out-Null
New-Item -ItemType Directory -Path "$stm8_scripts\target" -Force | Out-Null

Copy-Item "$ocd\openocd\scripts\interface\stlink.cfg" "$stm8_scripts\interface\" -Force
Copy-Item "$ocd\openocd\scripts\target\stm8s003.cfg" "$stm8_scripts\target\" -Force
Copy-Item "$ocd\openocd\scripts\target\stm8s.cfg" "$stm8_scripts\target\" -Force
Write-Host "Prepared minimal script bundle: stlink.cfg, stm8s003.cfg, stm8s.cfg" -ForegroundColor Green

# Dung cac tien trinh cu neu dang chay de tranh loi file lock
Stop-Process -Name "Zomboni_Calib_Tool" -Force -ErrorAction SilentlyContinue

try {
    # 3. Dong goi Single File EXE kem Loading Splash Screen
    Write-Host "`n==========================================" -ForegroundColor Cyan
    Write-Host "[3/3] Packaging Single-File EXE with Instant Splash Screen (dist\Zomboni_Calib_Tool.exe)..." -ForegroundColor Cyan
    Write-Host "==========================================" -ForegroundColor Cyan
    python -m PyInstaller --noconfirm --clean --onefile --windowed `
        --name Zomboni_Calib_Tool `
        --icon "calib_tool\assets\app_icon.ico" `
        --splash "calib_tool\assets\splash.png" `
        --collect-all customtkinter `
        --add-data "calib_tool\assets;calib_tool\assets" `
        --add-data "$ocd\bin;tools\openocd\xpack-openocd-0.12.0-7\bin" `
        --add-data "$stm8_scripts;tools\openocd\xpack-openocd-0.12.0-7\openocd\scripts" `
        --exclude-module numpy `
        --exclude-module scipy `
        --exclude-module matplotlib `
        --exclude-module pandas `
        --exclude-module PIL.ImageQt `
        --exclude-module PIL.ImageShow `
        --exclude-module unittest `
        --exclude-module test `
        --exclude-module pydoc `
        --exclude-module pdb `
        --exclude-module doctest `
        --exclude-module difflib `
        --exclude-module sqlite3 `
        --exclude-module xmlrpc `
        --exclude-module ftplib `
        calib_app.py
    if ($LASTEXITCODE -ne 0) { throw "PyInstaller Single-File build failed" }

    Write-Host "`n========================================================" -ForegroundColor Green
    Write-Host "BUILD HOAN TAT THANH CONG BAN SINGLE-FILE!" -ForegroundColor Green
    Write-Host "File thuc thi: dist\Zomboni_Calib_Tool.exe (kem Loading Splash Screen)" -ForegroundColor Yellow
    Write-Host "========================================================" -ForegroundColor Green
}
finally {
    # Don dep thu muc tam
    if (Test-Path $stm8_scripts) { Remove-Item $stm8_scripts -Recurse -Force -ErrorAction SilentlyContinue }
}
