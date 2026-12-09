/**
 * @file main.c
 * @brief STM8S003F3P6 Dual PWM Motor Controller:
 *        1. Động cơ Quạt (Fan Motor) điều khiển qua IC MX1508 (Biến trở 1 - PD5)
 *        2. Động cơ Di chuyển (Drive Motor) điều khiển qua IC L9110S (Biến trở 2 - PD6)
 * 
 * ==============================================================================
 * SƠ ĐỒ KẾT NỐI PHẦN CỨNG (PINOUT MAPPING):
 * ==============================================================================
 * 1. ĐỘNG CƠ QUẠT (FAN MOTOR - IC MX1508 / PC3, PC4):
 *    -> Tốc độ điều khiển bằng Biến trở tại chân PD5 (AIN5 - ADC Kênh 5)
 * 
 * 2. ĐỘNG CƠ DI CHUYỂN (DRIVE MOTOR - IC L9110S / PC5, PC6):
 *    -> Tốc độ điều khiển bằng Biến trở tại chân PD6 (AIN6 - ADC Kênh 6)
 * 
 * 3. NGOẠI VI KHÁC:
 *    - PC7: LED báo trạng thái nhịp tim MCU (Heartbeat LED: đảo trạng thái mỗi 500ms)
 *    - PD2: Mosfet dự phòng (giữ LOW)
 *    - PD3: Còi báo (Buzzer)
 *    - PD4: Cảm biến hồng ngoại mũi xe (IR Sensor - Input Floating: HIGH = Chạm vật cản -> Dừng xe; LOW = Đường thoáng -> Xe chạy)
 *    - PD5: Biến trở 1 (AIN5 - Analog Input điều khiển Động cơ Quạt)
 *    - PD6: Biến trở 2 (AIN6 - Analog Input điều khiển Động cơ Di chuyển)
 * ==============================================================================
 */

#include "stm8s003f3.h"

/* ========================================================================== */
/* CẤU HÌNH CHIỀU QUAY ĐỘNG CƠ (MOTOR DIRECTION CONFIG)                       */
/* ========================================================================== */

/**
 * @brief Cấu hình chiều quay Động cơ Quạt (Fan Motor qua IC MX1508):
 * 1: INA (PC4) băm xung PWM, INB (PC3) giữ mức LOW (0V).
 * 0: INB (PC3) băm xung PWM, INA (PC4) giữ mức LOW (0V).
 * (Nếu quạt quay ngược chiều gió mong muốn, đổi 1 thành 0)
 */
#define FAN_PWM_ON_INA              1

/**
 * @brief Cấu hình chiều quay Động cơ Di chuyển (Drive Motor qua IC L9110S):
 * 1: IN1 (PC6) băm xung PWM, IN2 (PC5) giữ mức LOW (0V).
 * 0: IN2 (PC5) băm xung PWM, IN1 (PC6) giữ mức LOW (0V).
 * (Nếu động cơ di chuyển bị ngược hướng, đổi 1 thành 0)
 */
#define DRIVE_PWM_ON_IN1            1

/**
 * @brief Ngưỡng ADC tối đa tương ứng 100% công suất theo yêu cầu (0 -> 1020 ADC)
 */
#define ADC_MAX_TARGET              1020

/* ========================================================================== */
/* VÙNG NHỚ SRAM DEBUG CỐ ĐỊNH (0x0080 - 0x008F) DÙNG CHO LIVE DEBUG SWIM      */
/* ========================================================================== */
#define DBG_MAGIC                   (*(volatile uint16_t *)0x0080) /* Mã định danh 0xA55A */
#define DBG_RUN_COUNT               (*(volatile uint16_t *)0x0082) /* Bộ đếm vòng lặp */
#define DBG_ADC1_RAW                (*(volatile uint16_t *)0x0084) /* Biến trở 1 - Động cơ Quạt (PD5): 0 - 1023 */
#define DBG_ADC2_RAW                (*(volatile uint16_t *)0x0086) /* Biến trở 2 - Động cơ Di chuyển (PD6): 0 - 1023 */
#define DBG_FAN_DUTY_PCT            (*(volatile uint16_t *)0x0088) /* Tốc độ Động cơ Quạt: 0% - 100% */
#define DBG_FAN_STATE               (*(volatile uint16_t *)0x008A) /* Trạng thái Quạt: 1 = Quay, 0 = Dừng */
#define DBG_DRIVE_DUTY_PCT          (*(volatile uint16_t *)0x008C) /* Tốc độ Động cơ Di chuyển: 0% - 100% */
#define DBG_DRIVE_STATE             (*(volatile uint16_t *)0x008E) /* Trạng thái Động cơ Di chuyển: 1 = Chạy, 0 = Dừng */

/* ========================================================================== */
/* SHARED MEMORY MAILBOX GIAO TIẾP VỚI PC QUA ST-LINK SWIM (0x0090 - 0x009F)   */
/* ========================================================================== */
#define MAILBOX_CMD                 (*(volatile uint16_t *)0x0090) /* Lệnh từ PC ghi vào */
#define MAILBOX_STATUS              (*(volatile uint16_t *)0x0092) /* Trạng thái phản hồi của MCU */
#define CFG_MIN_ADC1                (*(volatile uint16_t *)0x0094) /* Cấu hình Min ADC Động cơ Quạt */
#define CFG_MAX_ADC1                (*(volatile uint16_t *)0x0096) /* Cấu hình Max ADC Động cơ Quạt */
#define CFG_MIN_ADC2                (*(volatile uint16_t *)0x0098) /* Cấu hình Min ADC Động cơ Di chuyển */
#define CFG_MAX_ADC2                (*(volatile uint16_t *)0x009A) /* Cấu hình Max ADC Động cơ Di chuyển */
#define MAILBOX_ADC1_LIVE           (*(volatile uint16_t *)0x009C) /* Giá trị ADC hiện tại Biến trở 1 */
#define MAILBOX_ADC2_LIVE           (*(volatile uint16_t *)0x009E) /* Giá trị ADC hiện tại Biến trở 2 */

/* Các mã lệnh từ PC (MAILBOX_CMD) */
#define CMD_NONE                    0x0000 /* Không có lệnh / Chờ lệnh */
#define CMD_ENTER_SETUP             0x0001 /* Lệnh 0x01: PC yêu cầu vào luồng SETUP */
#define CMD_DONE                    0x0002 /* Lệnh 0x02: PC hoàn tất setup, kiểm tra thông số và quay lại RUN */

/* Các mã trạng thái phản hồi từ MCU (MAILBOX_STATUS) */
#define STATUS_RUN_MODE             0x0000 /* MCU đang ở luồng chạy bình thường */
#define STATUS_IN_SETUP             0x00AA /* MCU xác nhận đã vào luồng SETUP */
#define STATUS_PARAM_OK             0x0001 /* MCU xác nhận 4 thông số hợp lệ */
#define STATUS_PARAM_ERR            0x0002 /* MCU báo thông số lỗi (Min >= Max hoặc > 1023) */

/* ========================================================================== */
/* BIẾN TOÀN CỤC CHIA SẺ VỚI TRÌNH PHỤC VỤ NGẮT TIMER 4                       */
/* ========================================================================== */

/**
 * @brief Mức công suất PWM Động cơ Quạt (Fan Motor): 0 - 100 (%)
 */
volatile uint8_t  g_fan_duty        = 0;

/**
 * @brief Mức công suất PWM Động cơ Di chuyển (Drive Motor): 0 - 100 (%)
 */
volatile uint8_t  g_drive_duty      = 0;

/**
 * @brief Chế độ hệ thống: 0 = RUN_MODE, 1 = SETUP_MODE (Khóa cưỡng bức động cơ ở cấp ngắt)
 */
volatile uint8_t  g_system_mode     = 0;

/**
 * @brief Bộ đếm mili-giây hệ thống tăng trong ngắt định thời
 */
volatile uint32_t g_sys_tick_ms     = 0;

/* ========================================================================== */
/* CÁC HÀM KHỞI TẠO HỆ THỐNG & NGOẠI VI                                      */
/* ========================================================================== */

/**
 * @brief Cấu hình xung nhịp hệ thống 16 MHz sử dụng HSI RC nội (không chia tần).
 */
static void CLK_Init(void)
{
    CLK_CKDIVR = 0x00; /* fHSI = 16 MHz, fCPU = 16 MHz */
}

/**
 * @brief Cấu hình các chân GPIO theo sơ đồ phần cứng.
 */
static void GPIO_Init(void)
{
    /* 1. Port C: PC3, PC4, PC5, PC6, PC7 đều là OUTPUT Push-Pull
     *    - PC3, PC4: Điều khiển IC MX1508 (Động cơ Quạt), tốc độ 10 MHz
     *    - PC5, PC6: Điều khiển IC L9110S (Động cơ Di chuyển), tốc độ 10 MHz
     *    - PC7: LED báo hiệu MCU (2 MHz)
     */
    GPIOC_DDR |= (PIN_PC3 | PIN_PC4 | PIN_PC5 | PIN_PC6 | PIN_PC7);
    GPIOC_CR1 |= (PIN_PC3 | PIN_PC4 | PIN_PC5 | PIN_PC6 | PIN_PC7);
    GPIOC_CR2 |= (PIN_PC3 | PIN_PC4 | PIN_PC5 | PIN_PC6); /* 10 MHz speed cho đáp ứng xung PWM dốc và êm */
    GPIOC_CR2 &= ~PIN_PC7;                                /* PC7: 2 MHz tiêu chuẩn cho LED */
    GPIOC_ODR &= ~(PIN_PC3 | PIN_PC4 | PIN_PC5 | PIN_PC6 | PIN_PC7); /* Mặc định ngắt tất cả đầu ra */

    /* 2. Port D:
     *    - PD2: Đã ngắt kết nối MOSFET, disable hoàn toàn (Output giữ mức LOW 0V)
     *    - PD3 (Buzzer): Output Push-Pull, 2 MHz
     */
    GPIOD_DDR |= (PIN_PD2 | PIN_PD3);
    GPIOD_CR1 |= (PIN_PD2 | PIN_PD3);
    GPIOD_CR2 &= ~(PIN_PD2 | PIN_PD3);    /* 2 MHz tiêu chuẩn */
    GPIOD_ODR &= ~(PIN_PD2 | PIN_PD3);    /* PD2 giữ mức LOW vĩnh viễn */

    /* PD4: Cảm biến hồng ngoại - Input Floating (không kéo trở nội, nhận đúng mức LOW khi không có vật cản) */
    GPIOD_DDR &= ~PIN_PD4;
    GPIOD_CR1 &= ~PIN_PD4;
    GPIOD_CR2 &= ~PIN_PD4;

    /* PD5 (Biến trở 1 - Quạt), PD6 (Biến trở 2 - Động cơ Di chuyển): Analog Input (Floating) */
    GPIOD_DDR &= ~(PIN_PD5 | PIN_PD6);
    GPIOD_CR1 &= ~(PIN_PD5 | PIN_PD6);
    GPIOD_CR2 &= ~(PIN_PD5 | PIN_PD6);
}

/**
 * @brief Đọc trạng thái cảm biến hồng ngoại tại mũi xe (chân PD4).
 * @return 1 nếu phát hiện vật cản (PD4 ở mức CAO - HIGH).
 *         0 nếu không có vật cản / đường thoáng (PD4 ở mức THẤP - LOW).
 */
uint8_t IR_Sensor_Read(void)
{
    return ((GPIOD_IDR & PIN_PD4) != 0) ? 1 : 0;
}

/**
 * @brief Khởi tạo bộ chuyển đổi tương tự - số ADC1 cho PD5 (AIN5) và PD6 (AIN6).
 */
static void ADC_Init(void)
{
    CLK_PCKENR2 |= (1 << 3); /* Bật clock cho ngoại vi ADC */
    ADC_TDRL |= (1 << ADC_CHANNEL_5) | (1 << ADC_CHANNEL_6); /* Vô hiệu hóa Schmitt trigger tiết kiệm điện */
    ADC_CR1 = ADC_CR1_SPSEL_DIV8; /* fADC = 16 MHz / 8 = 2 MHz */
    ADC_CR2 = ADC_CR2_ALIGN;      /* Canh lề phải 10-bit: DRH chứa 2 bit cao, DRL chứa 8 bit thấp */
    ADC_CR1 |= ADC_CR1_ADON;      /* Bật nguồn ADC */
}

/**
 * @brief Đọc giá trị đơn lẻ 10-bit (0 - 1023) từ kênh ADC chỉ định.
 */
uint16_t ADC_Read(uint8_t channel)
{
    uint8_t drh;
    uint8_t drl;
    volatile uint8_t w;
    uint16_t timeout = 5000;

    /* 1. Chọn kênh chuyển đổi */
    ADC_CSR = channel & 0x0F;

    /* 2. Đợi tụ lấy mẫu điện áp ổn định */
    for (w = 0; w < 30; w++)
    {
        __asm__("nop");
    }

    /* 3. Bắt đầu chuyển đổi */
    ADC_CR1 |= ADC_CR1_ADON;

    /* 4. Chờ cờ EOC (End of Conversion) với timeout an toàn chống treo CPU */
    while (!(ADC_CSR & ADC_CSR_EOC) && --timeout);

    /* 5. Đọc DRH trước, DRL sau theo chuẩn STM8 RM0016 */
    drh = ADC_DRH;
    drl = ADC_DRL;

    /* 6. Xóa cờ EOC */
    ADC_CSR &= ~ADC_CSR_EOC;

    return (((uint16_t)drh << 8) | drl);
}

/**
 * @brief Đọc giá trị ADC có lọc trung bình nhiều mẫu để chống nhiễu biến trở.
 */
uint16_t ADC_ReadAverage(uint8_t channel, uint8_t samples)
{
    uint16_t sum = 0;
    uint8_t i;

    ADC_Read(channel); /* Bỏ mẫu đầu tiên khi đổi kênh */

    for (i = 0; i < samples; i++)
    {
        sum += ADC_Read(channel);
    }

    return (sum / samples);
}

/**
 * @brief Đảo trạng thái LED PC7 (Heartbeat)
 */
void LED_Toggle(void)
{
    GPIOC_ODR ^= PIN_PC7;
}

/* ========================================================================== */
/* TRÌNH PHỤC VỤ NGẮT ĐỊNH THỜI TIMER 4 & ĐIỀU CHẾ XUNG PWM ĐA ĐỘNG CƠ        */
/* ========================================================================== */

/**
 * @brief Trình phục vụ ngắt tràn Timer 4 (TIM4 Update / Overflow Interrupt).
 * IRQ number = 23 (Vector index 25, địa chỉ 0x805C / 0x8064 trên STM8S).
 * Chu kỳ ngắt: 100 µs (10 kHz).
 * 
 * Chức năng:
 *   1. Tạo chu kỳ PWM 100 Hz (10ms) với 100 cấp độ (0% - 100%) cho:
 *      - Động cơ Quạt (Fan Motor) qua IC MX1508 (PC3, PC4)
 *      - Động cơ Di chuyển (Drive Motor) qua IC L9110S (PC5, PC6)
 *   2. Cứ mỗi 10 chu kỳ ngắt (10 x 100µs = 1ms) thì tăng g_sys_tick_ms lên 1.
 */
void TIM4_UPD_OVF_IRQHandler(void) __interrupt(TIM4_UPD_OVF_IRQ)
{
    static uint8_t pwm_cnt = 0;
    static uint8_t sub_ms_cnt = 0;
    uint8_t fan_step;
    uint8_t drive_step;

    /* 1. Xóa cờ ngắt Update */
    TIM4_SR &= ~TIM4_SR_UIF;

    /* Tính toán cấp độ xung (0 - 20) từ duty (0 - 100%) */
    fan_step = g_fan_duty / 5;
    drive_step = g_drive_duty / 5;

    /* 2. Điều chế PWM cho Động cơ Quạt (Fan Motor qua IC MX1508 trên PC4, PC3) */
    if (g_system_mode == 1 || g_sys_tick_ms < 1500 || g_fan_duty == 0)
    {
        /* Động cơ Quạt DỪNG HẲN: Ngắt toàn bộ cực INA, INB của IC MX1508 */
        GPIOC_ODR &= ~(PIN_PC3 | PIN_PC4);
    }
    else
    {
#if FAN_PWM_ON_INA
        /* Chiều chuẩn: INB (PC3) giữ mức LOW (0V), INA (PC4) băm xung PWM */
        GPIOC_ODR &= ~PIN_PC3;
        if (pwm_cnt < fan_step)
        {
            GPIOC_ODR |= PIN_PC4;   /* BẬT nguồn quạt */
        }
        else
        {
            GPIOC_ODR &= ~PIN_PC4;  /* TẮT xung */
        }
#else
        /* Chiều đảo: INA (PC4) giữ mức LOW (0V), INB (PC3) băm xung PWM */
        GPIOC_ODR &= ~PIN_PC4;
        if (pwm_cnt < fan_step)
        {
            GPIOC_ODR |= PIN_PC3;   /* BẬT nguồn quạt */
        }
        else
        {
            GPIOC_ODR &= ~PIN_PC3;  /* TẮT xung */
        }
#endif
    }

    /* 3. Điều chế PWM cho Động cơ Di chuyển (Drive Motor qua IC L9110S trên PC6, PC5) */
    if (g_system_mode == 1 || g_sys_tick_ms < 1500 || g_drive_duty == 0)
    {
        /* Động cơ Di chuyển DỪNG HẲN: Ngắt toàn bộ cực */
        GPIOC_ODR &= ~(PIN_PC5 | PIN_PC6);
    }
    else
    {
#if DRIVE_PWM_ON_IN1
        /* Chiều chuẩn: IN2 (PC5) = LOW, IN1 (PC6) băm xung PWM */
        GPIOC_ODR &= ~PIN_PC5;
        if (pwm_cnt < drive_step)
        {
            GPIOC_ODR |= PIN_PC6;   /* BẬT nguồn động cơ di chuyển */
        }
        else
        {
            GPIOC_ODR &= ~PIN_PC6;  /* TẮT xung */
        }
#else
        /* Chiều đảo: IN1 (PC6) = LOW, IN2 (PC5) băm xung PWM */
        GPIOC_ODR &= ~PIN_PC6;
        if (pwm_cnt < drive_step)
        {
            GPIOC_ODR |= PIN_PC5;   /* BẬT nguồn động cơ di chuyển */
        }
        else
        {
            GPIOC_ODR &= ~PIN_PC5;  /* TẮT xung */
        }
#endif
    }

    /* 4. Tăng bộ đếm chu kỳ PWM (0 - 19: 20 cấp độ, tần số 500 Hz êm ái) */
    pwm_cnt++;
    if (pwm_cnt >= 20)
    {
        pwm_cnt = 0;
    }

    /* 5. Tăng bộ đếm hệ thống mili-giây: 10 lần ngắt 100µs = 1ms (chuẩn xác 100%) */
    sub_ms_cnt++;
    if (sub_ms_cnt >= 10)
    {
        sub_ms_cnt = 0;
        g_sys_tick_ms++;
    }
}

/**
 * @brief Đọc giá trị thời gian hệ thống (ms) an toàn trong môi trường ngắt.
 */
static uint32_t millis(void)
{
    uint32_t ms;
    disable_interrupts();
    ms = g_sys_tick_ms;
    enable_interrupts();
    return ms;
}

/**
 * @brief Khởi tạo Timer 4 tạo ngắt định thời chu kỳ 100 µs (10 kHz).
 * Xung nhịp MASTER = 16 MHz (HSI).
 * Prescaler: 2^4 = 16 -> f_timer = 16 MHz / 16 = 1 MHz (1 tick = 1 µs).
 * Auto-reload ARR = 99 -> Tràn sau (99 + 1) = 100 ticks = 100 µs (10 kHz).
 * 
 * Lợi ích:
 *   - Giảm tải 80% cho CPU so với mức 50 kHz cũ, giải phóng hoàn toàn bus giao tiếp SWIM.
 *   - ST-Link và OpenOCD có thể HALT/RESUME CPU mượt mà khi calib mà không bị timeout.
 *   - Chu kỳ PWM 20 nấc x 100 µs = 2 ms -> Duy trì tần số 500 Hz êm ru cho động cơ.
 *   - Bộ đếm thời gian millis() chuẩn xác: 10 ticks x 100 µs = 1 ms.
 */
static void TIM4_Init(void)
{
    CLK_PCKENR1 |= (1 << 4); /* Bật clock cho Timer 4 */
    TIM4_CR1 = 0x00;        /* Dừng timer để cấu hình */
    TIM4_PSCR = 0x04;       /* Prescaler = 16 (1 MHz tick) */
    TIM4_ARR = 99;          /* ARR = 99 -> Chu kỳ 100 µs (10 kHz) */
    TIM4_CNTR = 0x00;       /* Reset thanh ghi đếm */
    TIM4_EGR = TIM4_EGR_UG; /* Cập nhật cấu hình vào thanh ghi đệm */
    TIM4_SR &= ~TIM4_SR_UIF;/* Xóa cờ ngắt do cập nhật tạo ra */
    TIM4_IER |= TIM4_IER_UIE;/* Cho phép ngắt Update */
    TIM4_CR1 |= TIM4_CR1_CEN;/* Bắt đầu đếm */
}

/**
 * @brief Chuyển đổi giá trị ADC sang mức duty PWM (0 - 100%) dựa trên cấu hình Min/Max riêng biệt.
 * 
 * Quy luật chuyển đổi:
 *   - ADC <= Min: PWM = 0%
 *   - ADC >= Max: PWM = 100%
 *   - Min < ADC < Max: PWM = (ADC - Min) * 100 / (Max - Min)
 * 
 * An toàn số học:
 *   1. Giới hạn PWM chặt chẽ từ 0% đến 100%.
 *   2. Kiểm tra điều kiện Min < Max.
 *   3. Tránh chia cho 0 (range == 0).
 *   4. Hai động cơ hoạt động độc lập với Min/Max riêng.
 *   5. Sử dụng phép tính số nguyên 32-bit (uint32_t) để tránh tràn 16-bit khi nhân 100.
 * 
 * @param adc_raw: Giá trị đọc từ ADC (0 - 1023)
 * @param min_val: Ngưỡng Min ADC cấu hình
 * @param max_val: Ngưỡng Max ADC cấu hình
 * @return Mức duty cycle từ 0% đến 100%
 */
static uint8_t Calculate_Motor_Duty(uint16_t adc_raw, uint16_t min_val, uint16_t max_val)
{
    uint32_t diff;
    uint32_t range;
    uint32_t calc_duty;

    /* 1. Kiểm tra điều kiện hợp lệ Min < Max */
    if (min_val >= max_val)
    {
        return 0;
    }

    /* 2. Tránh chia cho 0 */
    range = (uint32_t)(max_val - min_val);
    if (range == 0)
    {
        return 0;
    }

    /* 3. ADC <= Min: PWM = 0% */
    if (adc_raw <= min_val)
    {
        return 0;
    }

    /* 4. ADC >= Max: PWM = 100% */
    if (adc_raw >= max_val)
    {
        return 100;
    }

    /* 5. Min < ADC < Max: PWM = (ADC - Min) * 100 / (Max - Min) */
    diff = (uint32_t)(adc_raw - min_val);
    calc_duty = (diff * 100) / range;

    /* 6. Giới hạn chặt chẽ từ 0% đến 100% */
    if (calc_duty > 100)
    {
        calc_duty = 100;
    }

    return (uint8_t)calc_duty;
}

/**
 * @brief Tính mức công suất PWM tuyến tính thực sự từ 0% đến 100% cho cả 2 kênh động cơ.
 * - ADC <= Min + Deadband: Dừng hoàn toàn 0% (chống trôi ở điểm 0 do nhiễu tiếp xúc).
 * - Vừa qua Deadband: Bắt đầu chạy từ từ từ đúng 1%, sau đó tăng tuyến tính 100% lên 100%.
 * - Sử dụng thuật toán làm tròn số học (Round to nearest) để 100 nấc phân bố đều tăm tắp,
 *   không bị giật cấp, không nhảy vọt ào ạt ở ngưỡng.
 */
static uint8_t Calculate_Linear_Duty(uint16_t adc_raw, uint16_t min_val, uint16_t max_val)
{
    uint32_t deadband;
    uint32_t range;
    uint32_t diff;
    uint32_t calc;

    deadband = (uint32_t)min_val + 6; /* Deadband chống trôi ga nhẹ ở điểm bắt đầu */

    if (adc_raw <= deadband)
    {
        return 0;
    }
    if (adc_raw >= max_val)
    {
        return 100;
    }
    if (deadband >= max_val)
    {
        return 0;
    }

    range = (uint32_t)(max_val - deadband);
    diff = (uint32_t)(adc_raw - deadband);

    /* Ánh xạ tuyến tính hoàn hảo từ 1% đến 100% kèm làm tròn số học:
     * calc = 1 + round(diff * 99 / range)
     */
    calc = 1 + ((diff * 99) + (range / 2)) / range;
    if (calc > 100)
    {
        calc = 100;
    }

    return (uint8_t)calc;
}

/* ========================================================================== */
/* CÁC HÀM QUẢN LÝ DATA EEPROM NỘI (0x4000 - 0x407F) TRÊN STM8S003F3          */
/* ========================================================================== */
#define EE_MAGIC_VAL                0x55AA
#define EE_ADDR_MAGIC               0x4000 /* 2 bytes: Magic Word 0x55AA */
#define EE_ADDR_MIN_ADC1            0x4002 /* 2 bytes: Min ADC Động cơ Quạt */
#define EE_ADDR_MAX_ADC1            0x4004 /* 2 bytes: Max ADC Động cơ Quạt */
#define EE_ADDR_MIN_ADC2            0x4006 /* 2 bytes: Min ADC Động cơ Di chuyển */
#define EE_ADDR_MAX_ADC2            0x4008 /* 2 bytes: Max ADC Động cơ Di chuyển */
#define EE_ADDR_CHKSUM              0x400A /* 2 bytes: Checksum kiểm tra toàn vẹn */

/**
 * @brief Mở khóa Data EEPROM bằng trình tự ghi 2 MASS Keys vào FLASH_DUKR.
 */
static void EEPROM_Unlock(void)
{
    FLASH_DUKR = FLASH_RASS_KEY1; /* 0xAE */
    FLASH_DUKR = FLASH_RASS_KEY2; /* 0x56 */
    while (!(FLASH_IAPSR & FLASH_IAPSR_DUL)); /* Đợi cờ DUL bật lên 1 */
}

/**
 * @brief Khóa lại Data EEPROM sau khi hoàn tất ghi.
 */
static void EEPROM_Lock(void)
{
    FLASH_IAPSR &= ~FLASH_IAPSR_DUL; /* Xóa cờ DUL */
}

/**
 * @brief Ghi 1 byte vào EEPROM có cơ chế kiểm tra giá trị cũ để tránh ghi thừa (chống hao mòn ô nhớ).
 * @param addr: Địa chỉ ô nhớ EEPROM (0x4000 - 0x407F)
 * @param val: Giá trị cần ghi
 */
static void EEPROM_WriteByte(uint16_t addr, uint8_t val)
{
    /* Yêu cầu 5: Tránh ghi EEPROM không cần thiết nếu giá trị ô nhớ đã đúng */
    if (*(volatile uint8_t *)addr != val)
    {
        *(volatile uint8_t *)addr = val;
        while (!(FLASH_IAPSR & FLASH_IAPSR_EOP)); /* Chờ phần cứng ghi xong */
    }
}

/**
 * @brief Ghi số nguyên 16-bit vào EEPROM (Big-endian: byte cao trước, byte thấp sau).
 */
static void EEPROM_WriteWord(uint16_t addr, uint16_t val)
{
    EEPROM_WriteByte(addr, (uint8_t)(val >> 8));
    EEPROM_WriteByte(addr + 1, (uint8_t)(val & 0xFF));
}

/**
 * @brief Đọc số nguyên 16-bit từ EEPROM (Big-endian).
 */
static uint16_t EEPROM_ReadWord(uint16_t addr)
{
    uint8_t h = *(volatile uint8_t *)addr;
    uint8_t l = *(volatile uint8_t *)(addr + 1);
    return (((uint16_t)h << 8) | l);
}

/**
 * @brief Tính Checksum XOR để kiểm tra tính toàn vẹn của dữ liệu cấu hình.
 */
static uint16_t EEPROM_CalculateChecksum(uint16_t min1, uint16_t max1, uint16_t min2, uint16_t max2)
{
    return (uint16_t)(EE_MAGIC_VAL ^ min1 ^ max1 ^ min2 ^ max2);
}

/**
 * @brief Lưu cấu hình Min/Max vào EEPROM và kiểm tra lại kết quả sau khi ghi.
 * @return 1 nếu ghi và xác thực (verify) thành công 100%, 0 nếu thất bại.
 */
static uint8_t EEPROM_SaveConfig(uint16_t min1, uint16_t max1, uint16_t min2, uint16_t max2)
{
    uint16_t chksum = EEPROM_CalculateChecksum(min1, max1, min2, max2);

    /* 1. Mở khóa EEPROM */
    EEPROM_Unlock();

    /* 2. Ghi từng thông số (chỉ ghi byte có thay đổi) */
    EEPROM_WriteWord(EE_ADDR_MAGIC, EE_MAGIC_VAL);
    EEPROM_WriteWord(EE_ADDR_MIN_ADC1, min1);
    EEPROM_WriteWord(EE_ADDR_MAX_ADC1, max1);
    EEPROM_WriteWord(EE_ADDR_MIN_ADC2, min2);
    EEPROM_WriteWord(EE_ADDR_MAX_ADC2, max2);
    EEPROM_WriteWord(EE_ADDR_CHKSUM, chksum);

    /* 3. Khóa lại EEPROM bảo vệ dữ liệu */
    EEPROM_Lock();

    /* 4. Yêu cầu 6: Kiểm tra kết quả sau khi ghi (Readback Verify) */
    if (EEPROM_ReadWord(EE_ADDR_MAGIC) != EE_MAGIC_VAL) return 0;
    if (EEPROM_ReadWord(EE_ADDR_MIN_ADC1) != min1) return 0;
    if (EEPROM_ReadWord(EE_ADDR_MAX_ADC1) != max1) return 0;
    if (EEPROM_ReadWord(EE_ADDR_MIN_ADC2) != min2) return 0;
    if (EEPROM_ReadWord(EE_ADDR_MAX_ADC2) != max2) return 0;
    if (EEPROM_ReadWord(EE_ADDR_CHKSUM) != chksum) return 0;

    return 1; /* Lưu và xác thực thành công */
}

/* ========================================================================== */
/* BIẾN CẤU HÌNH ĐANG ÁP DỤNG TRÊN HỆ THỐNG (RUNTIME CONFIGURATION)           */
/* ========================================================================== */
static uint16_t g_min_adc1 = 0;
static uint16_t g_max_adc1 = 1020;
static uint16_t g_min_adc2 = 0;
static uint16_t g_max_adc2 = 1020;

/**
 * @brief Đọc cấu hình từ EEPROM khi MCU khởi động.
 * Nếu chưa có cấu hình hợp lệ: gán Min = 0, Max = 1020.
 */
static void EEPROM_LoadConfig(void)
{
    uint16_t magic;
    uint16_t min1, max1, min2, max2, chksum;

    magic  = EEPROM_ReadWord(EE_ADDR_MAGIC);
    min1   = EEPROM_ReadWord(EE_ADDR_MIN_ADC1);
    max1   = EEPROM_ReadWord(EE_ADDR_MAX_ADC1);
    min2   = EEPROM_ReadWord(EE_ADDR_MIN_ADC2);
    max2   = EEPROM_ReadWord(EE_ADDR_MAX_ADC2);
    chksum = EEPROM_ReadWord(EE_ADDR_CHKSUM);

    /* Yêu cầu 3: Kiểm tra tính hợp lệ của dữ liệu (Magic word, Checksum, Min < Max <= 1023) */
    if ((magic == EE_MAGIC_VAL) &&
        (chksum == EEPROM_CalculateChecksum(min1, max1, min2, max2)) &&
        (min1 < max1) && (max1 <= 1023) &&
        (min2 < max2) && (max2 <= 1023))
    {
        /* Cấu hình trong EEPROM hoàn toàn hợp lệ -> Nạp vào cấu hình đang chạy */
        g_min_adc1 = min1;
        g_max_adc1 = max1;
        g_min_adc2 = min2;
        g_max_adc2 = max2;
    }
    else
    {
        /* Yêu cầu 2: Chưa có cấu hình hợp lệ -> Mặc định Min = 0, Max = 1020 */
        g_min_adc1 = 0;
        g_max_adc1 = 1020;
        g_min_adc2 = 0;
        g_max_adc2 = 1020;
    }

    /* Đồng bộ sang RAM Mailbox cho PC đọc */
    CFG_MIN_ADC1 = g_min_adc1;
    CFG_MAX_ADC1 = g_max_adc1;
    CFG_MIN_ADC2 = g_min_adc2;
    CFG_MAX_ADC2 = g_max_adc2;
}

/* ========================================================================== */
/* CHƯƠNG TRÌNH CHÍNH (MAIN FUNCTION)                                         */
/* ========================================================================== */

void main(void)
{
    uint32_t last_adc_time = 0;
    uint32_t last_dbg_time = 0;
    uint32_t last_led_time = 0;
    uint32_t now;
    uint16_t led_interval = 500;

    uint16_t adc1_raw = 0;
    uint16_t adc2_raw = 0;
    uint8_t fan_duty = 0;
    uint8_t drive_duty = 0;
    uint16_t last_cmd = CMD_NONE; /* Lưu mã lệnh đã xử lý gần nhất */

    /* 1. Khởi tạo xung nhịp 16 MHz */
    CLK_Init();

    /* 2. Cấu hình tất cả các chân GPIO */
    GPIO_Init();

    /* 3. Khởi tạo bộ chuyển đổi ADC1 cho PD5 (Biến trở 1) và PD6 (Biến trở 2) */
    ADC_Init();

    /* 4. Khởi tạo Timer 4 ngắt 100µs cho PWM và bộ đếm millis */
    TIM4_Init();

    /* 5. Cho phép ngắt toàn cục */
    enable_interrupts();

    /* Khởi tạo các giá trị giám sát Live Debug */
    DBG_MAGIC = 0xA55A;
    DBG_RUN_COUNT = 1;

    /* Khởi tạo Shared Memory Mailbox cho ST-Link SWIM */
    MAILBOX_CMD = CMD_NONE;
    MAILBOX_STATUS = STATUS_RUN_MODE;

    /* Yêu cầu 1 & 2: Đọc cấu hình từ EEPROM khi khởi động (nếu chưa hợp lệ -> Min = 0, Max = 1020) */
    EEPROM_LoadConfig();

    /* Khởi động an toàn: Ban đầu giữ động cơ DỪNG để chống sụt áp nguồn và chống giật */
    g_system_mode = 0;
    g_fan_duty = 0;
    g_drive_duty = 0;

    adc1_raw = ADC_ReadAverage(ADC_CHANNEL_5, 2);
    adc2_raw = ADC_ReadAverage(ADC_CHANNEL_6, 2);

    DBG_ADC1_RAW = adc1_raw;
    DBG_ADC2_RAW = adc2_raw;
    DBG_FAN_DUTY_PCT = 0;
    DBG_FAN_STATE = 0;
    DBG_DRIVE_DUTY_PCT = 0;
    DBG_DRIVE_STATE = 0;
    MAILBOX_ADC1_LIVE = adc1_raw;
    MAILBOX_ADC2_LIVE = adc2_raw;

    /* 6. Vòng lặp chính non-blocking 100%: hoàn toàn không dùng delay blocking */
    while (1)
    {
        now = millis();

        /* ================================================================== */
        /* [1] ĐỌC BIẾN TRỞ & ĐIỀU KHIỂN TỨC THỜI (MỖI 10MS - ZERO LATENCY)    */
        /* ================================================================== */
        if ((uint32_t)(now - last_adc_time) >= 10)
        {
            last_adc_time = now;

            /* Đọc ADC trực tiếp thời gian thực, không sử dụng lọc IIR để phản hồi tức thì */
            adc1_raw = ADC_ReadAverage(ADC_CHANNEL_5, 2);
            adc2_raw = ADC_ReadAverage(ADC_CHANNEL_6, 2);

            /* Cập nhật giá trị ADC cho Live Debug và Mailbox ST-Link để PC đọc thời gian thực */
            DBG_ADC1_RAW = adc1_raw;
            DBG_ADC2_RAW = adc2_raw;
            MAILBOX_ADC1_LIVE = adc1_raw;
            MAILBOX_ADC2_LIVE = adc2_raw;

            /* --- 1.1 Xử lý lệnh từ PC qua Shared Memory Mailbox --- */
            if (MAILBOX_CMD == CMD_ENTER_SETUP)
            {
                /* Khi MCU nhận lệnh 0x01 ENTER_SETUP:
                 * 1. Dừng ngay cả 2 động cơ.
                 * 2. Đặt PWM của cả 2 động cơ về 0%.
                 * 3. Đặt INA/INB và IN1/IN2 về mức LOW.
                 * 4. Chuyển hệ thống sang trạng thái SETUP.
                 * 5. Phản hồi trạng thái SETUP cho PC.
                 */
                g_system_mode = 1; /* KHÓA CỨNG HỆ THỐNG Ở SETUP */
                g_fan_duty = 0;
                g_drive_duty = 0;
                fan_duty = 0;
                drive_duty = 0;
                GPIOD_ODR &= ~PIN_PD2; /* Tắt MOSFET quạt */
                GPIOC_ODR &= ~(PIN_PC3 | PIN_PC4 | PIN_PC5 | PIN_PC6);

                /* Đồng bộ cấu hình đang chạy lên Mailbox để PC quan sát */
                CFG_MIN_ADC1 = g_min_adc1;
                CFG_MAX_ADC1 = g_max_adc1;
                CFG_MIN_ADC2 = g_min_adc2;
                CFG_MAX_ADC2 = g_max_adc2;

                MAILBOX_STATUS = STATUS_IN_SETUP;
                MAILBOX_CMD = CMD_NONE; /* Xác nhận đã tiếp nhận lệnh */
            }
            else if (MAILBOX_CMD == CMD_DONE)
            {
                /* Khi PC gửi lệnh 0x02 DONE:
                 * 1. Đọc 4 thông số Min/Max từ RAM Mailbox
                 */
                uint16_t req_min1 = CFG_MIN_ADC1;
                uint16_t req_max1 = CFG_MAX_ADC1;
                uint16_t req_min2 = CFG_MIN_ADC2;
                uint16_t req_max2 = CFG_MAX_ADC2;

                /* 2. Kiểm tra tính hợp lệ:
                 *    - Min1 < Max1
                 *    - Min2 < Max2
                 *    - Các giá trị nằm trong phạm vi ADC (0 - 1023)
                 */
                if ((req_min1 < req_max1) && (req_max1 <= 1023) &&
                    (req_min2 < req_max2) && (req_max2 <= 1023))
                {
                    /* 3. Nếu hợp lệ, lưu cấu hình vào EEPROM
                     * 4. Kiểm tra kết quả lưu EEPROM (EEPROM_SaveConfig kiểm tra readback verify)
                     */
                    if (EEPROM_SaveConfig(req_min1, req_max1, req_min2, req_max2))
                    {
                        /* 5. Áp dụng cấu hình Min/Max mới */
                        g_min_adc1 = req_min1;
                        g_max_adc1 = req_max1;
                        g_min_adc2 = req_min2;
                        g_max_adc2 = req_max2;

                        /* 6. Phản hồi kết quả thành công cho PC */
                        MAILBOX_STATUS = STATUS_PARAM_OK;   /* 0x0001 */

                        /* 7. Thoát SETUP và quay lại chế độ NORMAL */
                        g_system_mode = 0;
                    }
                    else
                    {
                        /* Lưu EEPROM thất bại:
                         * - Trả về trạng thái lỗi
                         * - Giữ nguyên cấu hình cũ
                         * - Không cho động cơ hoạt động trở lại
                         */
                        MAILBOX_STATUS = STATUS_PARAM_ERR;  /* 0x0002 */
                        CFG_MIN_ADC1 = g_min_adc1;          /* Khôi phục thông số cũ lên Mailbox */
                        CFG_MAX_ADC1 = g_max_adc1;
                        CFG_MIN_ADC2 = g_min_adc2;
                        CFG_MAX_ADC2 = g_max_adc2;
                        g_system_mode = 1;                  /* Tiếp tục khóa ở SETUP */
                    }
                }
                else
                {
                    /* Dữ liệu không hợp lệ:
                     * - Trả về trạng thái lỗi
                     * - Giữ nguyên cấu hình cũ
                     * - Không cho động cơ hoạt động trở lại
                     */
                    MAILBOX_STATUS = STATUS_PARAM_ERR;      /* 0x0002 */
                    CFG_MIN_ADC1 = g_min_adc1;              /* Khôi phục thông số cũ lên Mailbox */
                    CFG_MAX_ADC1 = g_max_adc1;
                    CFG_MIN_ADC2 = g_min_adc2;
                    CFG_MAX_ADC2 = g_max_adc2;
                    g_system_mode = 1;                      /* Tiếp tục khóa ở SETUP */
                }

                MAILBOX_CMD = CMD_NONE; /* Xác nhận đã hoàn tất xử lý lệnh */
            }

            /* --- 1.2 Thực thi điều khiển động cơ theo chế độ hệ thống --- */
            if (g_system_mode == 1 || now < 1500)
            {
                /* TRONG CHẾ ĐỘ SETUP HOẶC VỪA KHỞI ĐỘNG (1.5S ĐẦU):
                 * - Tuyệt đối không cho phép động cơ hoạt động
                 * - Giữ PWM ở 0%, tắt MOSFET và ngắt toàn bộ cực đầu ra
                 * - Đảm bảo nếu MCU bị reset trong lúc calib, động cơ không bao giờ bị giật quay!
                 */
                g_fan_duty = 0;
                g_drive_duty = 0;
                fan_duty = 0;
                drive_duty = 0;
                GPIOD_ODR &= ~PIN_PD2; /* Tắt MOSFET quạt */
                GPIOC_ODR &= ~(PIN_PC3 | PIN_PC4 | PIN_PC5 | PIN_PC6);

                DBG_FAN_DUTY_PCT = 0;
                DBG_FAN_STATE = 0;
                DBG_DRIVE_DUTY_PCT = 0;
                DBG_DRIVE_STATE = 0;
            }
            else
            {
                /* TRONG CHẾ ĐỘ CHẠY BÌNH THƯỜNG (RUN MODE):
                 * PHẢN HỒI TỨC THỜI 100% THEO BIẾN TRỞ - ZERO LATENCY:
                 * Không sử dụng bất kỳ hàm làm mượt, ramp hay trễ thời gian nào.
                 */
                
                /* Động cơ 1 - Quạt (Biến trở 1 - ADC1): Phản hồi trực tiếp */
                fan_duty = Calculate_Linear_Duty(adc1_raw, g_min_adc1, g_max_adc1);
                g_fan_duty = fan_duty;
                DBG_FAN_DUTY_PCT = (uint16_t)fan_duty;
                DBG_FAN_STATE = (fan_duty > 0) ? 1 : 0;

                /* Động cơ 2 - Bánh xe (Biến trở 2 - ADC2): Phản hồi trực tiếp */
                if (IR_Sensor_Read() != 0)
                {
                    /* Chạm vật cản (PD4 = HIGH): Ngắt động cơ bánh xe tức thời */
                    drive_duty = 0;
                    g_drive_duty = 0;
                    GPIOC_ODR &= ~(PIN_PC5 | PIN_PC6);
                }
                else
                {
                    drive_duty = Calculate_Linear_Duty(adc2_raw, g_min_adc2, g_max_adc2);
                    g_drive_duty = drive_duty;
                }

                DBG_DRIVE_DUTY_PCT = (uint16_t)drive_duty;
                DBG_DRIVE_STATE = (drive_duty > 0) ? 1 : 0;
            }
        }

        /* Phản xạ dừng khẩn cấp tức thời (Emergency Stop):
         * Nếu đang ở chế độ chạy bình thường mà cảm biến phát hiện chạm vật cản (PD4 = HIGH),
         * ngắt ngay lập tức động cơ bánh xe mà không cần chờ chu kỳ 10ms tiếp theo.
         */
        if (g_system_mode == 0 && IR_Sensor_Read() != 0)
        {
            drive_duty = 0;
            g_drive_duty = 0;
            GPIOC_ODR &= ~(PIN_PC5 | PIN_PC6);
        }

        /* ================================================================== */
        /* [2] BỘ ĐẾM VÒNG LẶP DEBUG (MỖI 100MS)                              */
        /* ================================================================== */
        if ((uint32_t)(now - last_dbg_time) >= 100)
        {
            last_dbg_time = now;
            DBG_RUN_COUNT = DBG_RUN_COUNT + 1;
        }

        /* ================================================================== */
        /* [3] ĐẢO LED TRẠNG THÁI PC7 (HEARTBEAT LED)                         */
        /* ================================================================== */
        led_interval = (g_system_mode == 1) ? 150 : 500;
        if ((uint32_t)(now - last_led_time) >= led_interval)
        {
            last_led_time = now;
            LED_Toggle();
        }
    }
}
