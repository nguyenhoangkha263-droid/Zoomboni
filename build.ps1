# ==============================================================================
# Build Script for STM8S003F3P6 Project using SDCC
# ==============================================================================
[CmdletBinding()]
param()

$ErrorActionPreference = "Stop"

Write-Host "==========================================" -ForegroundColor Cyan
Write-Host "STM8S003F3P6 Build System (SDCC)" -ForegroundColor Cyan
Write-Host "==========================================" -ForegroundColor Cyan

# 1. Ensure SDCC is accessible in PATH
$sdccCmd = Get-Command "sdcc" -ErrorAction SilentlyContinue
if (-not $sdccCmd) {
    # Check common installation path or user environment
    $defaultSdccPath = "C:\Program Files\SDCC\bin"
    $userPath = [System.Environment]::GetEnvironmentVariable("Path", "User")
    $machinePath = [System.Environment]::GetEnvironmentVariable("Path", "Machine")
    
    if (Test-Path "$defaultSdccPath\sdcc.exe") {
        $env:Path = "$defaultSdccPath;" + $env:Path
    } elseif ($userPath -like "*SDCC*") {
        $env:Path = $userPath + ";" + $machinePath + ";" + $env:Path
    }
    
    $sdccCmd = Get-Command "sdcc" -ErrorAction SilentlyContinue
    if (-not $sdccCmd) {
        Write-Error "SDCC not found in PATH! Please ensure SDCC is installed at 'C:\Program Files\SDCC\bin' and added to system PATH."
        exit 1
    }
}

Write-Host "Compiler found: $($sdccCmd.Source)" -ForegroundColor Green

# 2. Determine directories
$ProjectDir = $PSScriptRoot
$SrcDir     = Join-Path $ProjectDir "src"
$IncDir     = Join-Path $ProjectDir "inc"
$BuildDir   = Join-Path $ProjectDir "build"

if (-not (Test-Path $BuildDir)) {
    Write-Host "Creating build directory: $BuildDir"
    New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null
}

$MainSrc = Join-Path $SrcDir "main.c"
if (-not (Test-Path $MainSrc)) {
    Write-Error "Source file not found: $MainSrc"
    exit 1
}

# 3. Compile with SDCC for STM8 target
Write-Host "`n[1/2] Compiling src/main.c for target STM8..." -ForegroundColor Yellow

# Flags:
# -mstm8: target STM8 architecture
# -I<inc>: include path
# -o <dir>/: output directory
$sdccArgs = @(
    "-mstm8",
    "--no-peep",
    "--out-fmt-ihx",
    "-I`"$IncDir`"",
    "-o", "$BuildDir/",
    "`"$MainSrc`""
)

Write-Host "Running: sdcc $($sdccArgs -join ' ')"
& sdcc @sdccArgs

if ($LASTEXITCODE -ne 0) {
    Write-Host "`nBUILD FAILED: SDCC returned exit code $LASTEXITCODE" -ForegroundColor Red
    exit $LASTEXITCODE
}

# 4. Generate Intel HEX from IHX using packihx
$IhxFile = Join-Path $BuildDir "main.ihx"
$HexFile = Join-Path $BuildDir "main.hex"

if (-not (Test-Path $IhxFile)) {
    Write-Host "`nBUILD FAILED: Expected output file $IhxFile was not generated." -ForegroundColor Red
    exit 1
}

Write-Host "`n[2/2] Converting IHX to Intel HEX format..." -ForegroundColor Yellow

$packihxCmd = Get-Command "packihx" -ErrorAction SilentlyContinue
if ($packihxCmd) {
    # Use cmd redirection to cleanly capture stdout into Intel HEX file
    cmd /c "`"$($packihxCmd.Source)`" `"$IhxFile`" > `"$HexFile`""
    if (Test-Path $HexFile) {
        Write-Host "Intel HEX generated successfully: $HexFile" -ForegroundColor Green
    } else {
        Write-Warning "Could not generate $HexFile, but $IhxFile is available."
    }
} else {
    Write-Warning "packihx tool not found. Only .ihx firmware is available."
}

# 5. Output Summary
Write-Host "`n==========================================" -ForegroundColor Cyan
Write-Host "BUILD SUCCESS" -ForegroundColor Green
Write-Host "==========================================" -ForegroundColor Cyan
Write-Host "Build output directory: $BuildDir"
Get-ChildItem -Path $BuildDir | Select-Object Name, Length, LastWriteTime | Format-Table -AutoSize

Write-Host "Primary firmware files:" -ForegroundColor Cyan
if (Test-Path $HexFile) {
    $hexSize = (Get-Item $HexFile).Length
    Write-Host "  -> Intel HEX (for ST-Link / STM8 Flash Loader): main.hex ($hexSize bytes)" -ForegroundColor Green
}
if (Test-Path $IhxFile) {
    $ihxSize = (Get-Item $IhxFile).Length
    Write-Host "  -> SDCC IHX format: main.ihx ($ihxSize bytes)" -ForegroundColor Green
}
