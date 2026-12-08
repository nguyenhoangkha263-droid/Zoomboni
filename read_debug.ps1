# ==============================================================================
# Script giam sat thoi gian thuc STM8S003 qua ST-Link SWIM
# Hien thi: 
#   - Bien tro 1 (PD5) -> Toc do Dong co Quat (IC MX1508: PC3, PC4): 0% - 100%
#   - Bien tro 2 (PD6) -> Toc do Dong co Di chuyen (IC L9110S: PC5, PC6): 0% - 100%
# ==============================================================================
[CmdletBinding()]
param(
    [switch]$Watch,
    [int]$IntervalMs = 300
)

[Console]::OutputEncoding = [System.Text.Encoding]::UTF8

$OpenOCD    = Join-Path $PSScriptRoot "tools\openocd\xpack-openocd-0.12.0-7\bin\openocd.exe"
$ScriptsDir = Join-Path $PSScriptRoot "tools\openocd\xpack-openocd-0.12.0-7\openocd\scripts"

if (-not (Test-Path $OpenOCD)) {
    Write-Error "Khong tim thay openocd.exe tai $OpenOCD"
    exit 1
}

function Get-ProgressBar([int]$val, [int]$max = 100, [int]$width = 10) {
    if ($val -lt 0) { $val = 0 }
    if ($val -gt $max) { $val = $max }
    $ratio = [double]$val / [double]$max
    $filled = [int][Math]::Round($ratio * $width)
    if ($filled -gt $width) { $filled = $width }
    $empty = $width - $filled
    return "[" + ("#" * $filled) + ("-" * $empty) + "]"
}

function Read-DebugVar {
    # Doc 8 word (16 bytes) tu 0x0080:
    # 0x0080: MAGIC (0xA55A)
    # 0x0082: RUN_COUNT
    # 0x0084: ADC1_RAW (PD5: 0 - 1023)
    # 0x0086: ADC2_RAW (PD6: 0 - 1023)
    # 0x0088: FAN_DUTY_PCT (0 - 100%)
    # 0x008A: FAN_STATE (1 = Quay, 0 = Dung)
    # 0x008C: DRIVE_DUTY_PCT (0 - 100%)
    # 0x008E: DRIVE_STATE (1 = Chay, 0 = Dung)
    $tclCmd = "init; halt; wait_halt 50; echo [read_memory 0x0080 16 8]; resume; shutdown"
    $output = & $OpenOCD -s "$ScriptsDir" -f interface/stlink.cfg -f target/stm8s003.cfg -c $tclCmd 2>&1
    
    $strLines = $output | ForEach-Object { $_.ToString() }
    $dataLine = $strLines | Where-Object { $_ -match '^0x[a-fA-F0-9]{4}\s+0x[a-fA-F0-9]+' } | Select-Object -First 1

    if (-not $dataLine) {
        Start-Sleep -Milliseconds 50
        $output = & $OpenOCD -s "$ScriptsDir" -f interface/stlink.cfg -f target/stm8s003.cfg -c $tclCmd 2>&1
        $strLines = $output | ForEach-Object { $_.ToString() }
        $dataLine = $strLines | Where-Object { $_ -match '^0x[a-fA-F0-9]{4}\s+0x[a-fA-F0-9]+' } | Select-Object -First 1
    }

    if ($dataLine) {
        $tokens = $dataLine.Trim().Split(' ', [System.StringSplitOptions]::RemoveEmptyEntries)
        if ($tokens.Count -ge 8) {
            $magic        = [Convert]::ToInt32($tokens[0], 16)
            $runCount     = [Convert]::ToInt32($tokens[1], 16)
            $adc1Raw      = [Convert]::ToInt32($tokens[2], 16)
            $adc2Raw      = [Convert]::ToInt32($tokens[3], 16)
            $fanDuty      = [Convert]::ToInt32($tokens[4], 16)
            $fanState     = [Convert]::ToInt32($tokens[5], 16)
            $driveDuty    = [Convert]::ToInt32($tokens[6], 16)
            $driveState   = [Convert]::ToInt32($tokens[7], 16)

            $v1 = (($adc1Raw * 3.3) / 1023.0).ToString("0.00")
            $v2 = (($adc2Raw * 3.3) / 1023.0).ToString("0.00")
            $barFan = Get-ProgressBar -val $fanDuty -max 100 -width 8
            $barDrive = Get-ProgressBar -val $driveDuty -max 100 -width 8
            $timestamp = (Get-Date).ToString("HH:mm:ss.fff")

            Write-Host "[$timestamp] " -NoNewline -ForegroundColor DarkGray
            
            # Hien thi ADC1 & Toc do Dong co Quat (IC MX1508)
            Write-Host "ADC1(PD5): " -NoNewline -ForegroundColor Cyan
            Write-Host ("{0,4} ({1}V) " -f $adc1Raw, $v1) -NoNewline -ForegroundColor White
            Write-Host "-> [QUAT MX1508]: " -NoNewline -ForegroundColor White
            if ($fanDuty -gt 0) {
                Write-Host ("{0,3}% {1} " -f $fanDuty, $barFan) -NoNewline -ForegroundColor Green
            } else {
                Write-Host ("  0% {0} " -f $barFan) -NoNewline -ForegroundColor DarkGray
            }

            # Hien thi ADC2 & Toc do Dong co Di chuyen (IC L9110S)
            Write-Host "| ADC2(PD6): " -NoNewline -ForegroundColor Yellow
            Write-Host ("{0,4} ({1}V) " -f $adc2Raw, $v2) -NoNewline -ForegroundColor White
            Write-Host "-> [DI CHUYEN L9110S]: " -NoNewline -ForegroundColor White
            if ($driveDuty -gt 0) {
                Write-Host ("{0,3}% {1}" -f $driveDuty, $barDrive) -ForegroundColor Cyan
            } else {
                Write-Host ("  0% {0}" -f $barDrive) -ForegroundColor DarkGray
            }
            return
        }
    }

    Write-Warning "Khong the doc du lieu qua ST-Link SWIM. Kiem tra lai ket noi!"
    return
}

Write-Host "==========================================================================================" -ForegroundColor Cyan
Write-Host "        STM8S003 DUAL MOTOR PWM: BIEN TRO 1 (QUAT) & BIEN TRO 2 (DI CHUYEN)               " -ForegroundColor Cyan
Write-Host "   - ADC1 (PD5): 0 -> 1020 ADC => 0% -> 100% cong suat Dong co Quat (IC MX1508)          " -ForegroundColor White
Write-Host "   - ADC2 (PD6): 0 -> 1020 ADC => 0% -> 100% cong suat Dong co Di chuyen (IC L9110S)     " -ForegroundColor White
Write-Host "==========================================================================================" -ForegroundColor Cyan

if ($Watch) {
    Write-Host "Dang theo doi lien tuc (Nhan Ctrl + C de dung):`n" -ForegroundColor Magenta
    while ($true) {
        Read-DebugVar
        Start-Sleep -Milliseconds $IntervalMs
    }
} else {
    Read-DebugVar
    Write-Host "`nMeo: Chay '.\read_debug.ps1 -Watch' de quan sat truc tiep ca 2 bien tro va toc do ca 2 dong co!" -ForegroundColor Yellow
}
