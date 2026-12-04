# ==============================================================================
# Script doc du lieu UART Debug tu STM8S003 qua cong COM Serial tren PC
# Giup in gia tri bien ngau nhien va trang thai LED theo thoi gian thuc
# ma software tren STM8 van chay 100% lien tuc, khong bi dung hay reset!
# ==============================================================================
[CmdletBinding()]
param(
    [string]$Port,
    [int]$Baud = 115200
)

Write-Host "==========================================" -ForegroundColor Cyan
Write-Host "STM8 Real-time UART Serial Monitor" -ForegroundColor Cyan
Write-Host "==========================================" -ForegroundColor Cyan

# 1. Tu dong tim kiem cong COM neu chua chi dinh
if (-not $Port) {
    $availablePorts = [System.IO.Ports.SerialPort]::GetPortNames() | Sort-Object -Unique

    if ($availablePorts.Count -eq 0) {
        Write-Warning "Khong tim thay cong COM nao tren may tinh!"
        Write-Host "`nHuong dan ket noi:" -ForegroundColor Yellow
        Write-Host "1. Cam module USB-to-TTL (CH340 / CP2102 / FT232...) vao cong USB may tinh." -ForegroundColor White
        Write-Host "2. Ket noi 2 day giua module USB-TTL va chip STM8S003:" -ForegroundColor White
        Write-Host "   - Pin PD5 tren STM8 (Pin 2 TSSOP20 / Chân UART1 TX)  ->  Chân RX tren USB-TTL" -ForegroundColor Cyan
        Write-Host "   - Chân GND tren STM8                                  ->  Chân GND tren USB-TTL" -ForegroundColor Cyan
        Write-Host "3. Chay lai lenh: .\read_serial.ps1" -ForegroundColor Yellow
        exit 1
    }

    Write-Host "Danh sach cac cong COM dang co tren may:" -ForegroundColor Yellow
    for ($i = 0; $i -lt $availablePorts.Count; $i++) {
        Write-Host "  [$($i + 1)] $($availablePorts[$i])" -ForegroundColor Green
    }

    if ($availablePorts.Count -eq 1) {
        $Port = $availablePorts[0]
        Write-Host "Tu dong chon cong: $Port`n" -ForegroundColor Cyan
    } else {
        $choice = Read-Host "`nNhap so thu tu cong COM hoac ten cong (vi du: 1 hoac $($availablePorts[0]))"
        if ($choice -match '^\d+$' -and [int]$choice -ge 1 -and [int]$choice -le $availablePorts.Count) {
            $Port = $availablePorts[[int]$choice - 1]
        } elseif ($availablePorts -contains $choice.ToUpper()) {
            $Port = $choice.ToUpper()
        } else {
            Write-Error "Lua chon cong COM khong hop le!"
            exit 1
        }
    }
}

Write-Host "Dang mo cong $Port voi toc do $Baud baud..." -ForegroundColor Yellow
Write-Host "Nhan Ctrl + C de dung theo doi va dong cong Serial.`n" -ForegroundColor DarkGray

$serial = New-Object System.IO.Ports.SerialPort($Port, $Baud, [System.IO.Ports.Parity]::None, 8, [System.IO.Ports.StopBits]::One)
$serial.ReadTimeout = 1000
$serial.NewLine = "`n"

try {
    $serial.Open()
    Write-Host "[$Port] Da ket noi thanh cong! Dang cho du lieu tu STM8...`n" -ForegroundColor Green

    while ($true) {
        try {
            $rawLine = $serial.ReadLine()
            $line = $rawLine.TrimEnd("`r`n")
            if ($line.Length -gt 0) {
                $now = (Get-Date).ToString("HH:mm:ss.fff")
                if ($line -match 'DEBUG') {
                    Write-Host "[$now] " -NoNewline -ForegroundColor DarkGray
                    if ($line -match 'LED: ON') {
                        Write-Host $line -ForegroundColor Green
                    } else {
                        Write-Host $line -ForegroundColor Yellow
                    }
                } else {
                    Write-Host "[$now] $line" -ForegroundColor White
                }
            }
        } catch [TimeoutException] {
            # Timeout doc binh thuong, tiep tuc cho
        }
    }
} catch {
    Write-Host "`nLoi ket noi cong $Port: $($_.Exception.Message)" -ForegroundColor Red
} finally {
    if ($serial -and $serial.IsOpen) {
        $serial.Close()
        $serial.Dispose()
        Write-Host "`nDa dong cong $Port an toan." -ForegroundColor Cyan
    }
}
