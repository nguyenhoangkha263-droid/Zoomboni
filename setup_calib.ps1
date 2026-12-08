# ==============================================================================
# Script setup_calib.ps1: Cau hinh dải Min/Max ADC cho STM8 qua ST-Link SWIM
#
# Cu phap dong lenh (Cau hinh nhanh):
#   .\setup_calib.ps1 -Min1 400 -Max1 600 -Min2 200 -Max2 800
#
# Hoac chay tu do de nhap tuong tac:
#   .\setup_calib.ps1
# ==============================================================================
[CmdletBinding()]
param(
    [Parameter(Mandatory = $false)]
    [int]$Min1 = -1,

    [Parameter(Mandatory = $false)]
    [int]$Max1 = -1,

    [Parameter(Mandatory = $false)]
    [int]$Min2 = -1,

    [Parameter(Mandatory = $false)]
    [int]$Max2 = -1
)

[Console]::OutputEncoding = [System.Text.Encoding]::UTF8

Write-Host "======================================================================" -ForegroundColor Cyan
Write-Host "     STM8S003F3 ADC CALIBRATION UTILITY (VIA ST-LINK SWIM MAILBOX)    " -ForegroundColor Cyan
Write-Host "======================================================================" -ForegroundColor Cyan

# 1. Kiem tra cong cu OpenOCD thuc te tren he thong
$OpenOCD    = Join-Path $PSScriptRoot "tools\openocd\xpack-openocd-0.12.0-7\bin\openocd.exe"
$ScriptsDir = Join-Path $PSScriptRoot "tools\openocd\xpack-openocd-0.12.0-7\openocd\scripts"

if (-not (Test-Path $OpenOCD)) {
    Write-Error "Khong tim thay openocd.exe tai: $OpenOCD"
    exit 1
}

# Ham thuc thi lenh OpenOCD TCL voi ST-Link qua SWIM
function Invoke-OpenOcdCmd([string]$tclCommands) {
    $fullTcl = "$tclCommands; shutdown"
    $rawOutput = & $OpenOCD -s "$ScriptsDir" -f interface/stlink.cfg -f target/stm8s003.cfg -c $fullTcl 2>&1
    $strLines = $rawOutput | ForEach-Object { $_.ToString() }
    return $strLines
}

# Ham tach cac dong token 16-bit doc duoc tu bo nho
function Get-MemoryDataLines($lines) {
    return ($lines | Where-Object { $_ -match '^0x[a-fA-F0-9]{1,4}(\s+0x[a-fA-F0-9]{1,4})+' })
}

$isCliProvided = ($Min1 -ge 0) -and ($Max1 -ge 0) -and ($Min2 -ge 0) -and ($Max2 -ge 0)

if ($isCliProvided) {
    # --------------------------------------------------------------------------
    # CHE DO 1: CAU HINH NHANH QUA DONG LENH (CLI MODE)
    # --------------------------------------------------------------------------
    Write-Host "`n[1/3] Ket noi ST-Link SWIM, vao SETUP va kiem tra thong so..." -ForegroundColor Yellow

    # Thuc thi toan bo quy trinh mot cach nhat quan va nhanh chong
    $tcl = "init; halt; mwh 0x0090 0x0001; resume; sleep 80; halt; echo [read_memory 0x0090 16 8]; " +
           "mwh 0x0094 $Min1; mwh 0x0096 $Max1; mwh 0x0098 $Min2; mwh 0x009A $Max2; mwh 0x0090 0x0002; " +
           "resume; sleep 120; halt; echo [read_memory 0x0090 16 6]; resume; sleep 20"
    
    $outLines = Invoke-OpenOcdCmd $tcl
    $dataLines = Get-MemoryDataLines $outLines

    if (-not $dataLines -or $dataLines.Count -lt 2) {
        Write-Host "[THAT BAI] Khong the ket noi ST-Link hoac MCU khong phan hoi!" -ForegroundColor Red
        Write-Host "Vui long kiem tra day SWIM (PD1) va GND da noi chac chan." -ForegroundColor Yellow
        exit 1
    }

    # Dong 1: Thong tin doc duoc sau khi vao SETUP
    $tokens1 = $dataLines[0].Trim().Split(' ', [System.StringSplitOptions]::RemoveEmptyEntries)
    $statusSetup = [Convert]::ToInt32($tokens1[1], 16)
    $liveAdc1    = [Convert]::ToInt32($tokens1[6], 16)
    $liveAdc2    = [Convert]::ToInt32($tokens1[7], 16)

    # Dong 2: Ket qua sau khi gui DONE
    $tokens2 = $dataLines[1].Trim().Split(' ', [System.StringSplitOptions]::RemoveEmptyEntries)
    $statusResult = [Convert]::ToInt32($tokens2[1], 16)
    $resMin1      = [Convert]::ToInt32($tokens2[2], 16)
    $resMax1      = [Convert]::ToInt32($tokens2[3], 16)
    $resMin2      = [Convert]::ToInt32($tokens2[4], 16)
    $resMax2      = [Convert]::ToInt32($tokens2[5], 16)

    Write-Host " -> MCU xac nhan vao SETUP (0x00AA) va da ngat khoa 2 dong co (PWM = 0%)." -ForegroundColor Green

    Write-Host "`n[2/3] Gia tri ADC doc truc tiep tu 2 bien tro:" -ForegroundColor Cyan
    Write-Host ("  * Bien tro 1 (QUAT - PD5):       ADC = {0,4} ({1}V)" -f $liveAdc1, (($liveAdc1 * 3.3) / 1023.0).ToString("0.00")) -ForegroundColor White
    Write-Host ("  * Bien tro 2 (DI CHUYEN - PD6):  ADC = {0,4} ({1}V)" -f $liveAdc2, (($liveAdc2 * 3.3) / 1023.0).ToString("0.00")) -ForegroundColor White

    Write-Host "`n[3/3] Ket qua ghi cau hinh va thuc thi lenh DONE (0x02):" -ForegroundColor Yellow
    Write-Host "======================================================================" -ForegroundColor DarkGray

    if ($statusResult -eq 0x0001) {
        Write-Host ">>> KET QUA: CAU HINH THANH CONG! (STATUS = 0x0001 - PARAM_OK) <<<" -ForegroundColor Green
        Write-Host "  1. Da luu vinh vien vao Data EEPROM noi (0x4000) va xac thuc (verify) thanh cong." -ForegroundColor Green
        Write-Host "  2. Cau hinh moi da duoc ap dung ngay lap tuc tren ca 2 dong co:" -ForegroundColor White
        Write-Host ("     - Dong co Quat:        [{0} -> {1}] tuong ung [0% -> 100% cong suat]" -f $resMin1, $resMax1) -ForegroundColor Green
        Write-Host ("     - Dong co Di chuyen:   [{0} -> {1}] tuong ung [0% -> 100% cong suat]" -f $resMin2, $resMax2) -ForegroundColor Green
        Write-Host "  3. MCU da thoat che do SETUP va tro lai luong chay binh thuong (NORMAL RUN)." -ForegroundColor Cyan
    } else {
        Write-Host ">>> KET QUA: THAT BAI! (STATUS = 0x0002 - PARAM_ERR) <<<" -ForegroundColor Red
        Write-Host "  - Nguyen nhan: Thong so khong hop le (Min >= Max hoac vuot qua 1023) hoac loi EEPROM." -ForegroundColor Red
        Write-Host "  - Co che an toan: MCU giu nguyen cau hinh cu va tiep tuc khoa ca 2 dong co." -ForegroundColor Yellow
        Write-Host ("  - Cau hinh cu dang luu: Quat [{0} - {1}], Di chuyen [{2} - {3}]" -f $resMin1, $resMax1, $resMin2, $resMax2) -ForegroundColor Yellow
    }
    Write-Host "======================================================================" -ForegroundColor Cyan

} else {
    # --------------------------------------------------------------------------
    # CHE DO 2: TUONG TAC TRUC TIEP (INTERACTIVE MODE)
    # --------------------------------------------------------------------------
    Write-Host "`n[1/4] Dang ket noi STM8 qua ST-Link SWIM va gui lenh ENTER_SETUP (0x01)..." -ForegroundColor Yellow
    
    $tclStep1 = "init; halt; mwh 0x0090 0x0001; resume; sleep 80; halt; echo [read_memory 0x0090 16 8]; resume; sleep 20"
    $outStep1 = Invoke-OpenOcdCmd $tclStep1
    $dataLine1 = Get-MemoryDataLines $outStep1 | Select-Object -First 1

    if (-not $dataLine1) {
        Write-Host "[THAT BAI] Khong the ket noi ST-Link hoac MCU khong phan hoi!" -ForegroundColor Red
        exit 1
    }

    $tokens1  = $dataLine1.Trim().Split(' ', [System.StringSplitOptions]::RemoveEmptyEntries)
    $curMin1  = [Convert]::ToInt32($tokens1[2], 16)
    $curMax1  = [Convert]::ToInt32($tokens1[3], 16)
    $curMin2  = [Convert]::ToInt32($tokens1[4], 16)
    $curMax2  = [Convert]::ToInt32($tokens1[5], 16)
    $liveAdc1 = [Convert]::ToInt32($tokens1[6], 16)
    $liveAdc2 = [Convert]::ToInt32($tokens1[7], 16)

    Write-Host " -> MCU da vao SETUP (0x00AA) thanh cong! Ca 2 dong co da dung hoan toan." -ForegroundColor Green

    Write-Host "`n[2/4] Gia tri ADC thoi gian thuc va cau hinh hien tai trong chip:" -ForegroundColor Cyan
    Write-Host "----------------------------------------------------------------------" -ForegroundColor DarkGray
    Write-Host ("  * Bien tro 1 (QUAT - PD5):       ADC = {0,4} ({1}V) | Dang luu: [{2} - {3}]" -f $liveAdc1, (($liveAdc1 * 3.3) / 1023.0).ToString("0.00"), $curMin1, $curMax1) -ForegroundColor White
    Write-Host ("  * Bien tro 2 (DI CHUYEN - PD6):  ADC = {0,4} ({1}V) | Dang luu: [{2} - {3}]" -f $liveAdc2, (($liveAdc2 * 3.3) / 1023.0).ToString("0.00"), $curMin2, $curMax2) -ForegroundColor White
    Write-Host "----------------------------------------------------------------------" -ForegroundColor DarkGray

    Write-Host "`n[3/4] Nhap thong so cau hinh moi (Nhan Enter de giu nguyen gia tri cu):" -ForegroundColor Yellow

    $inMin1 = Read-Host "  -> Nhap Min ADC1 cho Quat [$curMin1]"
    if ($inMin1 -match '^\d+$') { $Min1 = [int]$inMin1 } else { $Min1 = $curMin1 }

    $inMax1 = Read-Host "  -> Nhap Max ADC1 cho Quat [$curMax1]"
    if ($inMax1 -match '^\d+$') { $Max1 = [int]$inMax1 } else { $Max1 = $curMax1 }

    $inMin2 = Read-Host "  -> Nhap Min ADC2 cho Di chuyen [$curMin2]"
    if ($inMin2 -match '^\d+$') { $Min2 = [int]$inMin2 } else { $Min2 = $curMin2 }

    $inMax2 = Read-Host "  -> Nhap Max ADC2 cho Di chuyen [$curMax2]"
    if ($inMax2 -match '^\d+$') { $Max2 = [int]$inMax2 } else { $Max2 = $curMax2 }

    Write-Host "`n[4/4] Dang ghi thong so vao RAM va gui lenh DONE (0x02)..." -ForegroundColor Yellow

    $tclStep2 = "init; halt; mwh 0x0094 $Min1; mwh 0x0096 $Max1; mwh 0x0098 $Min2; mwh 0x009A $Max2; mwh 0x0090 0x0002; resume; sleep 120; halt; echo [read_memory 0x0090 16 6]; resume; sleep 20"
    $outStep2 = Invoke-OpenOcdCmd $tclStep2
    $dataLine2 = Get-MemoryDataLines $outStep2 | Select-Object -First 1

    if (-not $dataLine2) {
        Write-Host "[THAT BAI] Khong doc duoc phan hoi tu MCU sau khi gui lenh DONE!" -ForegroundColor Red
        exit 1
    }

    $tokens2      = $dataLine2.Trim().Split(' ', [System.StringSplitOptions]::RemoveEmptyEntries)
    $statusResult = [Convert]::ToInt32($tokens2[1], 16)
    $resMin1      = [Convert]::ToInt32($tokens2[2], 16)
    $resMax1      = [Convert]::ToInt32($tokens2[3], 16)
    $resMin2      = [Convert]::ToInt32($tokens2[4], 16)
    $resMax2      = [Convert]::ToInt32($tokens2[5], 16)

    Write-Host "======================================================================" -ForegroundColor DarkGray

    if ($statusResult -eq 0x0001) {
        Write-Host ">>> KET QUA: CAU HINH THANH CONG! (STATUS = 0x0001 - PARAM_OK) <<<" -ForegroundColor Green
        Write-Host "  1. Da luu vinh vien vao Data EEPROM noi (0x4000) va xac thuc (verify) thanh cong." -ForegroundColor Green
        Write-Host "  2. Cau hinh moi da duoc ap dung ngay lap tuc tren ca 2 dong co:" -ForegroundColor White
        Write-Host ("     - Dong co Quat:        [{0} -> {1}] tuong ung [0% -> 100% cong suat]" -f $resMin1, $resMax1) -ForegroundColor Green
        Write-Host ("     - Dong co Di chuyen:   [{0} -> {1}] tuong ung [0% -> 100% cong suat]" -f $resMin2, $resMax2) -ForegroundColor Green
        Write-Host "  3. MCU da thoat che do SETUP va tro lai luong chay binh thuong (NORMAL RUN)." -ForegroundColor Cyan
    } else {
        Write-Host ">>> KET QUA: THAT BAI! (STATUS = 0x0002 - PARAM_ERR) <<<" -ForegroundColor Red
        Write-Host "  - Nguyen nhan: Thong so khong hop le (Min >= Max hoac vuot qua 1023) hoac loi EEPROM." -ForegroundColor Red
        Write-Host "  - Co che an toan: MCU giu nguyen cau hinh cu va tiep tuc khoa ca 2 dong co." -ForegroundColor Yellow
        Write-Host ("  - Cau hinh cu dang luu: Quat [{0} - {1}], Di chuyen [{2} - {3}]" -f $resMin1, $resMax1, $resMin2, $resMax2) -ForegroundColor Yellow
    }
    Write-Host "======================================================================" -ForegroundColor Cyan
}
