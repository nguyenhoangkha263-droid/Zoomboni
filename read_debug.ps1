# ==============================================================================
# Script giam sat thoi gian thuc STM8S003 qua ST-Link SWIM
# Hien thi: Bien tro 1 (PD5) & PWM Quat PD2, Bien tro 2 (PD6), Dong co L9110S & MX1508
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
    # 0x0088: FAN_DUTY_PCT (0% hoac 30% - 100%)
    # 0x008A: FAN_STATE (1 = Quay, 0 = Dung)
    # 0x008C: MOTOR_STATE (1 = TOI, 0 = DUNG, 2 = LUI)
    # 0x008E: MOTOR_REMAIN_SEC (3, 2, 1)
    $tclCmd = "init; halt; wait_halt 200; echo [read_memory 0x0080 16 8]; resume; shutdown"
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
            $motorState   = [Convert]::ToInt32($tokens[6], 16)
            $motorRemain  = [Convert]::ToInt32($tokens[7], 16)

            $v1 = (($adc1Raw * 3.3) / 1023.0).ToString("0.00")
            $v2 = (($adc2Raw * 3.3) / 1023.0).ToString("0.00")
            $barFan = Get-ProgressBar -val $fanDuty -max 100 -width 8
            $timestamp = (Get-Date).ToString("HH:mm:ss.fff")

            Write-Host "[$timestamp] " -NoNewline -ForegroundColor DarkGray
            
            # Hien thi ADC1 & PWM Quat
            Write-Host "ADC1(PD5): " -NoNewline -ForegroundColor Cyan
            Write-Host ("{0,4} ({1}V) " -f $adc1Raw, $v1) -NoNewline -ForegroundColor White
            Write-Host "-> [QUAT PD2]: " -NoNewline -ForegroundColor White
            if ($fanDuty -eq 0) {
                Write-Host "DUNG (0%)  $barFan " -NoNewline -ForegroundColor DarkGray
            } elseif ($fanDuty -eq 100) {
                Write-Host "FULL (100%)$barFan " -NoNewline -ForegroundColor Magenta
            } else {
                Write-Host ("PWM: {0,2}% $barFan " -f $fanDuty) -NoNewline -ForegroundColor Green
            }

            # Hien thi ADC2
            Write-Host "| ADC2(PD6): " -NoNewline -ForegroundColor Yellow
            Write-Host ("{0,4} ({1}V) " -f $adc2Raw, $v2) -NoNewline -ForegroundColor White

            # Hien thi trang thai Dong co L9110S & MX1508
            Write-Host "| [DONG CO]: " -NoNewline -ForegroundColor DarkCyan
            if ($motorState -eq 1) {
                Write-Host "TOI " -NoNewline -ForegroundColor Green
                Write-Host "(con $($motorRemain)s)" -ForegroundColor Cyan
            } elseif ($motorState -eq 2) {
                Write-Host "LUI " -NoNewline -ForegroundColor Magenta
                Write-Host "(con $($motorRemain)s)" -ForegroundColor Cyan
            } else {
                Write-Host "DUNG" -NoNewline -ForegroundColor Yellow
                Write-Host "(con $($motorRemain)s)" -ForegroundColor DarkGray
            }
            return
        }
    }

    Write-Warning "Khong the doc du lieu qua ST-Link SWIM. Kiem tra lai ket noi!"
    return
}

Write-Host "==========================================================================================" -ForegroundColor Cyan
Write-Host "       STM8S003 REAL-TIME SYSTEM: BIEN TRO 1 (PD5) & 2 (PD6) + PWM QUAT + DONG CO         " -ForegroundColor Cyan
Write-Host "   - ADC1 (PD5): Bien tro 1 dieu khien Quat | ADC2 (PD6): Bien tro 2                      " -ForegroundColor White
Write-Host "   - Quy tac Quat: ADC1 < 300 -> DUNG (0%); ADC1 = 300..1000 -> Quay 30%..100%           " -ForegroundColor White
Write-Host "   - Dong co MX1508 & L9110S: Chay dong bo chu ky 12 giay: Toi 3s, Dung 3s, Lui 3s, Dung 3s" -ForegroundColor White
Write-Host "==========================================================================================" -ForegroundColor Cyan

if ($Watch) {
    Write-Host "Dang theo doi lien tuc (Nhan Ctrl + C de dung):`n" -ForegroundColor Magenta
    while ($true) {
        Read-DebugVar
        Start-Sleep -Milliseconds $IntervalMs
    }
} else {
    Read-DebugVar
    Write-Host "`nMeo: Chay '.\read_debug.ps1 -Watch' de quan sat truc tiep ca 2 bien tro va cac dong co!" -ForegroundColor Yellow
}
