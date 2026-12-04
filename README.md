# STM8S003_Blink

Chương trình Blink LED cơ bản điều khiển trực tiếp thanh ghi vi điều khiển STM8S003F3P6 sử dụng trình biên dịch SDCC (Small Device C Compiler).

## Thông số kỹ thuật

- **MCU:** STM8S003F3P6
- **Architecture:** STM8 (8-bit)
- **Package:** TSSOP20
- **Flash:** 8 KB (0x8000 - 0x9FFF)
- **RAM:** 1 KB (0x0000 - 0x03FF)
- **Clock:** 16 MHz (Internal High Speed RC Oscillator - HSI, không chia tần: `CLK_CKDIVR = 0x00`)
- **Compiler:** SDCC (Small Device C Compiler) 4.5.0
- **Application:** Blink LED
- **GPIO:** PC7 (Push-Pull Output, 2 MHz)
- **Physical Pin:** Chân 17 (TSSOP20)
- **Build command:** `.\build.ps1`
- **Flash command:** `.\flash.ps1`
- **Firmware output:**
  - `build/main.hex` (Intel HEX format, sẵn sàng nạp qua ST-Link / STM8 Flash Loader)
  - `build/main.ihx` (SDCC Intel Hex format)
  - `build/main.map` (Memory map)
- **Expected result:** LED tại chân PC7 chớp tắt với chu kỳ ~1 giây (500ms ON / 500ms OFF).

---

## Cấu trúc thư mục

```text
STM8S003_Blink/
│
├── .vscode/
│   ├── c_cpp_properties.json   # Cấu hình IntelliSense cho VS Code
│   └── tasks.json              # Task build (Ctrl+Shift+B) và task nạp flash
│
├── build/                      # Chứa các file firmware và artifacts sau khi build
│   ├── main.hex                # File Intel HEX để nạp vào MCU
│   ├── main.ihx                # File IHX từ SDCC dùng cho stm8flash
│   └── ...
│
├── inc/
│   └── stm8s003f3.h            # Định nghĩa địa chỉ thanh ghi CLK, Port B, Port C
│
├── src/
│   └── main.c                  # Mã nguồn chính điều khiển clock và toggle LED trên PC7
│
├── tools/                      # Công cụ nạp STM8
│   ├── stm8flash.exe           # Tiện ích nạp code qua ST-Link SWIM
│   ├── libusb-1.0.dll          # Thư viện USB
│   └── zadig.exe               # Cài driver WinUSB cho ST-Link nếu cần
│
├── build.ps1                   # PowerShell build script tự động hóa
├── flash.ps1                   # PowerShell script nạp firmware qua ST-Link SWIM
└── README.md                   # Tài liệu hướng dẫn project
```

---

## Kết nối phần cứng ST-Link (SWIM) với bo STM8S003

| Chân ST-Link V2 | Chân bo STM8S003 | Ghi chú |
| :--- | :--- | :--- |
| **3.3V** | **3.3V / VDD** | Cấp nguồn cho MCU (hoặc dùng 5V nếu bo có LDO) |
| **SWIM** | **SWIM (PD1 / Pin 18)** | Chân giao tiếp nạp SWIM |
| **GND** | **GND** | Nối mass chung |
| **RST** | **NRST (Pin 4)** | Chân reset phần cứng (tùy chọn) |

*Chân LED:* Nối cực dương LED (Anode) qua trở hạn dòng (~330Ω - 1kΩ) vào **PC7** (Pin 17), cực âm (Cathode) nối GND (hoặc ngược lại nếu active-low).

---

## Hướng dẫn Build & Nạp

### 1. Build Firmware
Mở PowerShell tại thư mục dự án và chạy:
```powershell
.\build.ps1
```
*(Hoặc nhấn `Ctrl + Shift + B` trong VS Code).*

### 2. Nạp Firmware (Flash qua SWIM)
Chạy lệnh:
```powershell
.\flash.ps1
```

*Lưu ý:*
- Nếu máy tính báo lỗi `The following device has no driver` hoặc `Could not open USB device`:
  1. Chạy `tools\zadig.exe`.
  2. Vào menu **Options** -> tích chọn **List All Devices**.
  3. Chọn **STM32 STLink** (hoặc ST-LINK V2).
  4. Bên ô driver đích chọn **WinUSB** rồi click **Install Driver** (hoặc **Replace Driver**).
  5. Chạy lại `.\flash.ps1`.
- Nếu chip mới chưa từng nạp hoặc bị khóa Option Bytes:
  ```powershell
  .\flash.ps1 -Unlock
  ```

---

## Sơ đồ kết nối phần cứng (Pinout Mapping)

| Chân MCU | Chân TSSOP20 | Chức năng cấu hình | Chế độ GPIO / Ngoại vi | Ghi chú thiết bị kết nối |
| :--- | :--- | :--- | :--- | :--- |
| **PC3** | Pin 13 | `INB` | Output Push-Pull | Chân INB của IC MX1508 (Động cơ 2: Tới 3s, Dừng 3s, Lùi 3s, Dừng 3s) |
| **PC4** | Pin 14 | `INA` | Output Push-Pull | Chân INA của IC MX1508 (Động cơ 2: Chạy đồng bộ với L9110S) |
| **PC5** | Pin 15 | `IN2` | Output Push-Pull | Chân IN2 của IC L9110S (Động cơ 3: Điều khiển động cơ 2 chiều) |
| **PC6** | Pin 16 | `IN1` | Output Push-Pull | Chân IN1 của IC L9110S (Động cơ 3: Tới 3s, Dừng 3s, Lùi 3s, Dừng 3s) |
| **PC7** | Pin 17 | `LED` | Output Push-Pull | LED báo trạng thái MCU |
| **PD2** | Pin 19 | `Động cơ quạt` | Output Push-Pull | PWM Timer 4: Điều khiển tốc độ quạt theo Biến trở 1 (PD5) |
| **PD3** | Pin 20 | `Buzzer` | Output Push-Pull | Còi báo / phát tần số (Default LOW) |
| **PD4** | Pin 1 | `IR Sensor` | Input with Pull-up | Cảm biến hồng ngoại phát hiện vật cản |
| **PD5** | Pin 2 | `Biến trở 1` | Analog Input (AIN5) | Đọc ADC điều khiển tốc độ Động cơ quạt (0 - 1023) |
| **PD6** | Pin 3 | `Biến trở 2` | Analog Input (AIN6) | Kích hoạt Động cơ L9110S: giảm <= 950 rồi tăng >= 1015 |
| **PD1** | Pin 18 | `SWIM` | Giao tiếp nạp / Debug | Nối với chân SWIM của ST-Link V2 |

---

## Quy luật điều khiển Động cơ quạt (PD2) bằng Biến trở 1 (PD5)

- **Ngưỡng tắt (`ADC1 < 300`):** Động cơ quạt **DỪNG HOÀN TOÀN** (`Duty = 0%`).
- **Ngưỡng điều tốc tuyến tính (`300 <= ADC1 <= 1000`):**
  - Khi bắt đầu đạt `300`: Động cơ bắt đầu quay với **30% công suất** (`Duty = 30%`).
  - Khi tăng dần từ `300` lên `1000`: Công suất tăng dần tuyến tính từ `30%` lên `100%`.
  - Công thức tính: `Duty(%) = 30 + (ADC1 - 300) / 10`.
- **Ngưỡng tối đa (`ADC1 > 1000`):** Động cơ quạt quay **FULL 100% công suất** (`Duty = 100%`).
- **Tần số PWM:** `100 Hz` (chu kỳ 10ms) được tạo bằng ngắt phần cứng Timer 4 (100 µs/tick) giúp động cơ quay êm, MOSFET không bị nóng và hoàn toàn không làm trễ hay treo hệ thống!

---

## Quy luật điều khiển Động cơ L9110S bằng Biến trở 2 (PD6)

- **Cơ chế kích hoạt (Edge Trigger with Hysteresis):**
  - **Bước 1 (Arming):** Xoay biến trở 2 để giá trị ADC2 giảm về **$\le 950$** $\rightarrow$ Hệ thống chuyển sang trạng thái sẵn sàng kích hoạt.
  - **Bước 2 (Trigger):** Xoay biến trở 2 tăng lên trên **$\ge 1015$** $\rightarrow$ Kích hoạt động cơ L9110S quay trong **10 giây**.
- **Kết thúc 10 giây:** Động cơ L9110S **dừng hẳn**.
- **Điều kiện để quay tiếp:** Người dùng phải xoay biến trở về lại mức $\le 950$ (để arm lại) rồi mới xoay lên $\ge 1015$. Giữ nguyên ở mức cao sẽ không làm động cơ chạy lại.

---

## Các hàm điều khiển đã chuẩn bị sẵn trong firmware (`src/main.c`)

1. **Điều khiển động cơ MX1508:**
   - `MX1508_Set(ina, inb)`: Truyền 0 hoặc 1 cho INA (PC4) và INB (PC3).
2. **Điều khiển động cơ L9110S:**
   - `L9110S_Set(in1, in2)`: Truyền 0 hoặc 1 cho IN1 (PC6) và IN2 (PC5).
3. **Điều khiển MOSFET 1 (Động cơ 1):**
   - `Mosfet1_Set(state)`: `1` là BẬT Mosfet (PD2 HIGH), `0` là TẮT (PD2 LOW).
4. **Điều khiển Còi (Buzzer):**
   - `Buzzer_Set(state)`: `1` là BẬT còi (PD3 HIGH), `0` là TẮT còi (PD3 LOW).
5. **Đọc Cảm biến hồng ngoại:**
   - `IR_Sensor_Read()`: Đọc mức logic chân PD4 (trả về 0 hoặc 1).
6. **Đọc ADC 10-bit:**
   - `ADC_Read(ADC_CHANNEL_5)`: Đọc ADC Kênh 1 trên chân PD5 (trả về 0 - 1023).
   - `ADC_Read(ADC_CHANNEL_6)`: Đọc ADC Kênh 2 trên chân PD6 (trả về 0 - 1023).
7. **Điều khiển LED trạng thái:**
   - `LED_Set(state)` / `LED_Toggle()`: Bật, tắt, đảo trạng thái LED PC7.

Để in giá trị biến ra màn hình máy tính và **đảm bảo software trên STM8 vẫn chạy hoàn toàn bình thường (không bị dừng/halt, không bị reset, LED vẫn chớp tắt liên tục)**:

---

### Phương pháp 1 (Khuyên dùng): In qua UART Serial (Non-Intrusive Real-Time Debug)
Đây là phương pháp chuẩn và tối ưu nhất trong lập trình vi điều khiển thực tế.

- **Nguyên lý:** Chip STM8 phát tín hiệu UART1 một chiều qua chân **PD5 (TX)** với tốc độ **115200 Baud**. Thao tác này chỉ nạp thanh ghi dịch phần cứng mất vài micro giây, vi điều khiển **hoàn toàn không bị dừng (Halt)**, vòng lặp `while(1)` và việc chớp tắt LED PC7 vẫn chạy liên tục 100% thời gian thực.
- **Kết nối phần cứng:**
  - Nối chân **PD5** (chân số 2 trên chip STM8S003 TSSOP20) vào chân **RX** của module USB-to-TTL (như CH340, CP2102, FT232...).
  - Nối chân **GND** của STM8 vào chân **GND** của module USB-TTL.
- **Cách xem màn hình debug:**
  Chạy lệnh PowerShell có sẵn trong project:
  ```powershell
  .\read_serial.ps1
  ```
  *(Hoặc trong VS Code: Nhấn `Ctrl + Shift + P` -> **Tasks: Run Task** -> **Monitor STM8 Serial Output (UART)**).*

- **Dữ liệu hiển thị ra màn hình theo thời gian thực:**
  ```text
  [22:40:01.120] [DEBUG] Loop: #1 | LED: ON  | Random Val: 42109 (0xA47D)
  [22:40:01.620] [DEBUG] Loop: #2 | LED: OFF | Random Val: 18234 (0x473A)
  [22:40:02.120] [DEBUG] Loop: #3 | LED: ON  | Random Val: 60128 (0xEAE0)
  ```

---

### Phương pháp 2: Đọc trực tiếp từ RAM qua ST-Link SWIM (`read_debug.ps1`)
Nếu bạn chưa có sẵn mạch USB-to-TTL và chỉ muốn kiểm tra nhanh giá trị biến:
- Sử dụng trực tiếp 4 dây ST-Link SWIM sẵn có.
- Chạy lệnh:
  ```powershell
  # Đọc snapshot 1 lần:
  .\read_debug.ps1

  # Hoặc theo dõi định kỳ:
  .\read_debug.ps1 -Watch
  ```
- *Lưu ý kỹ thuật:* Chuẩn SWIM trên lõi STM8 yêu cầu Debug Module truy xuất bus bộ nhớ, do đó mỗi lần đọc RAM, lõi CPU sẽ tạm thời bị gián đoạn. Để phần mềm chạy liên tục mượt mà nhất, hãy ưu tiên dùng **Phương pháp 1 (UART)**.
