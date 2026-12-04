/**
 * @file main.c
 * @brief STM8S003F3P6 Direct PWM Fan Controller & Multi-Motor System
 * 
 * Sơ đồ chân kết nối:
 *   - PC3: INB (Chân số 3 của IC MX1508 điều khiển Động cơ 2)
 *   - PC4: INA (Chân số 2 của IC MX1508 điều khiển Động cơ 2)
 *   - PC5: IN2 (Nối với IC L9110S điều khiển Động cơ 3)
 *   - PC6: IN1 (Nối với IC L9110S điều khiển Động cơ 3)
 *     -> L9110S & MX1508: Tới 3s -> Dừng 3s -> Lùi 3s -> Dừng 3s -> Lặp lại
 *   - PC7: LED báo trạng thái MCU
 *   - PD2: ĐỘNG CƠ QUẠT (Mosfet 1) - Điều khiển độ rộng xung PWM theo Biến trở 1:
 *          + ADC1 < 300: Quạt DỪNG (0% công suất, chân PD2 = 0V)
 *          + ADC1 = 300 .. 1000: Quay từ 30% tăng tuyến tính lên 100%
 *          + ADC1 > 1000: Quay FULL 100% công suất (chân PD2 = 3.3V liên tục)
 *   - PD3: Buzzer có tần số
 *   - PD4: Cảm biến hồng ngoại (IR Sensor)
 *   - PD5: ADC kênh 1 (Biến trở 1 - Điều khiển động cơ quạt)
 *   - PD6: ADC kênh 2 (Biến trở 2)
 */

#include "stm8s003f3.h"

/**
 * @brief Vùng nhớ SRAM cố định (0x0080 - 0x008F) dùng cho Live Debug qua ST-Link SWIM.
 * 8 word 16-bit = 16 bytes:
 */
#define DBG_MAGIC               (*(volatile uint16_t *)0x0080) /* 0xA55A */
#define DBG_RUN_COUNT           (*(volatile uint16_t *)0x0082) /* Bộ đếm vòng lặp */
#define DBG_ADC1_RAW            (*(volatile uint16_t *)0x0084) /* Biến trở 1 (PD5): 0 - 1023 */
#define DBG_ADC2_RAW            (*(volatile uint16_t *)0x0086) /* Biến trở 2 (PD6): 0 - 1023 */
#define DBG_FAN_DUTY_PCT        (*(volatile uint16_t *)0x0088) /* Công suất Quạt: 0% hoặc 30% - 100% */
#define DBG_FAN_STATE           (*(volatile uint16_t *)0x008A) /* Trạng thái Quạt: 1 = Quay, 0 = Dừng */
#define DBG_MOTOR_STATE         (*(volatile uint16_t *)0x008C) /* L9110S & MX1508: 1 = TỚI, 0 = DỪNG, 2 = LÙI */
#define DBG_MOTOR_REMAIN_SEC    (*(volatile uint16_t *)0x008E) /* Động cơ: Số giây còn lại (3, 2, 1) */

/**
 * @brief Các biến toàn cục debug
 */
volatile uint16_t debug_loop_count        = 0;
volatile uint16_t debug_adc1_raw          = 0;
volatile uint16_t debug_adc2_raw          = 0;
volatile uint16_t debug_fan_duty          = 0;
volatile uint16_t debug_fan_state         = 0;
volatile uint16_t debug_motor_state       = 0;
volatile uint16_t debug_motor_remain_sec  = 0;

/**
 * @brief Biến toàn cục điều khiển ngắt Timer 4 & PWM Quạt (PD2)
 */
volatile uint8_t  g_fan_duty              = 0; /* Mức công suất PWM quạt: 0 - 100 (%) */
volatile uint32_t g_sys_tick_ms           = 0; /* Bộ đếm mili-giây hệ thống */

/**
 * @brief Cấu hình xung nhịp hệ thống 16 MHz (Sử dụng HSI RC nội).
 */
static void CLK_Init(void)
{
    CLK_CKDIVR = 0x00; /* fHSI = 16 MHz, fCPU = 16 MHz */
}

/**
 * @brief Cấu hình các chân GPIO theo sơ đồ kết nối phần cứng.
 */
static void GPIO_Init(void)
{
    /* 1. Port C: PC3, PC4, PC5, PC6, PC7 đều là OUTPUT Push-Pull */
    GPIOC_DDR |= (PIN_PC3 | PIN_PC4 | PIN_PC5 | PIN_PC6 | PIN_PC7);
    GPIOC_CR1 |= (PIN_PC3 | PIN_PC4 | PIN_PC5 | PIN_PC6 | PIN_PC7);
    GPIOC_CR2 &= ~(PIN_PC3 | PIN_PC4 | PIN_PC5 | PIN_PC6 | PIN_PC7);
    GPIOC_ODR &= ~(PIN_PC3 | PIN_PC4 | PIN_PC5 | PIN_PC6 | PIN_PC7);

    /* 2. Port D:
     *    - PD2 (Động cơ quạt / Mosfet 1): Output Push-Pull, 10 MHz speed để đáp ứng xung nhanh
     *    - PD3 (Buzzer): Output Push-Pull
     */
    GPIOD_DDR |= (PIN_PD2 | PIN_PD3);
    GPIOD_CR1 |= (PIN_PD2 | PIN_PD3);     /* Push-Pull */
    GPIOD_CR2 |= PIN_PD2;                 /* PD2: Tốc độ cao 10 MHz cho MOSFET */
    GPIOD_CR2 &= ~PIN_PD3;
    GPIOD_ODR &= ~(PIN_PD2 | PIN_PD3);    /* Mặc định ban đầu LOW */

    /* PD4: Cảm biến hồng ngoại - Input Pull-up */
    GPIOD_DDR &= ~PIN_PD4;
    GPIOD_CR1 |= PIN_PD4;
    GPIOD_CR2 &= ~PIN_PD4;

    /* PD5 (Biến trở 1), PD6 (Biến trở 2): Analog Input (Floating) */
    GPIOD_DDR &= ~(PIN_PD5 | PIN_PD6);
    GPIOD_CR1 &= ~(PIN_PD5 | PIN_PD6);
    GPIOD_CR2 &= ~(PIN_PD5 | PIN_PD6);
}

/**
 * @brief Khởi tạo bộ chuyển đổi tương tự - số ADC1 cho PD5 (AIN5) và PD6 (AIN6).
 */
static void ADC_Init(void)
{
    CLK_PCKENR2 |= (1 << 3);
    ADC_TDRL |= (1 << ADC_CHANNEL_5) | (1 << ADC_CHANNEL_6);
    ADC_CR1 = ADC_CR1_SPSEL_DIV8;
    ADC_CR2 = ADC_CR2_ALIGN;
    ADC_CR1 |= ADC_CR1_ADON;
}

/**
 * @brief Đọc giá trị đơn lẻ 10-bit từ kênh ADC chỉ định theo chuẩn RM0016.
 */
uint16_t ADC_Read(uint8_t channel)
{
    uint8_t drh;
    uint8_t drl;
    volatile uint8_t w;

    /* 1. Chọn kênh chuyển đổi */
    ADC_CSR = channel & 0x0F;

    /* 2. Đợi tụ lấy mẫu ổn định điện áp */
    for (w = 0; w < 30; w++)
    {
        __asm__("nop");
    }

    /* 3. Bắt đầu chuyển đổi */
    ADC_CR1 |= ADC_CR1_ADON;

    /* 4. Chờ cờ EOC */
    while (!(ADC_CSR & ADC_CSR_EOC));

    /* 5. Đọc DRH trước, sau đó đọc DRL */
    drh = ADC_DRH;
    drl = ADC_DRL;

    /* 6. Xóa cờ EOC */
    ADC_CSR &= ~ADC_CSR_EOC;

    return (((uint16_t)drh << 8) | drl);
}

/**
 * @brief Đọc giá trị ADC có lọc trung bình.
 */
uint16_t ADC_ReadAverage(uint8_t channel, uint8_t samples)
{
    uint16_t sum = 0;
    uint8_t i;

    ADC_Read(channel); /* Bỏ mẫu đầu khi đổi kênh */

    for (i = 0; i < samples; i++)
    {
        sum += ADC_Read(channel);
    }

    return (sum / samples);
}

/* ========================================================================== */
/* Các hàm điều khiển động cơ L9110S & MX1508                                 */
/* ========================================================================== */

void L9110S_Motor_Set(uint8_t direction)
{
    if (direction == 1)
    {
        GPIOC_ODR |= PIN_PC6;
        GPIOC_ODR &= ~PIN_PC5;
    }
    else if (direction == 2)
    {
        GPIOC_ODR &= ~PIN_PC6;
        GPIOC_ODR |= PIN_PC5;
    }
    else
    {
        GPIOC_ODR &= ~(PIN_PC5 | PIN_PC6);
    }
}

void MX1508_Motor_Set(uint8_t direction)
{
    if (direction == 1)
    {
        GPIOC_ODR |= PIN_PC4;
        GPIOC_ODR &= ~PIN_PC3;
    }
    else if (direction == 2)
    {
        GPIOC_ODR &= ~PIN_PC4;
        GPIOC_ODR |= PIN_PC3;
    }
    else
    {
        GPIOC_ODR &= ~(PIN_PC3 | PIN_PC4);
    }
}

void LED_Toggle(void)
{
    GPIOC_ODR ^= PIN_PC7;
}

/**
 * @brief Trình phục vụ ngắt tràn Timer 4 (TIM4 Update / Overflow Interrupt).
 * IRQ number = 23 (Vector index 25, địa chỉ 0x805C / 0x8064 trên STM8S).
 * Chu kỳ ngắt: 100 µs (10 kHz).
 *   - pwm_cnt chạy từ 0 đến 99: tạo chu kỳ PWM 10ms (100 Hz), 100 cấp độ mịn (0% - 100%).
 *   - sub_ms_cnt: cứ 10 ngắt (10 x 100µs = 1ms) thì tăng g_sys_tick_ms lên 1.
 */
void TIM4_UPD_OVF_IRQHandler(void) __interrupt(TIM4_UPD_OVF_IRQ)
{
    static uint8_t pwm_cnt = 0;
    static uint8_t sub_ms_cnt = 0;

    /* 1. Xóa cờ ngắt Update để không bị ngắt lặp vô hạn */
    TIM4_SR &= ~TIM4_SR_UIF;

    /* 2. Điều chế PWM cho Quạt (PD2) với độ mịn 100 cấp độ */
    if (pwm_cnt < g_fan_duty)
    {
        GPIOD_ODR |= PIN_PD2;   /* BẬT MOSFET */
    }
    else
    {
        GPIOD_ODR &= ~PIN_PD2;  /* TẮT MOSFET */
    }

    pwm_cnt++;
    if (pwm_cnt >= 100)
    {
        pwm_cnt = 0;
    }

    /* 3. Tăng bộ đếm hệ thống mili-giây: 10 lần 100µs = 1ms */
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
 * Auto-reload ARR = 99 -> Tràn sau (99 + 1) = 100 ticks = 100 µs.
 */
static void TIM4_Init(void)
{
    /* 1. Bật clock cho Timer 4 trong CLK_PCKENR1 (Bit 4) */
    CLK_PCKENR1 |= (1 << 4);

    /* 2. Dừng bộ đếm Timer 4 trong khi cấu hình */
    TIM4_CR1 = 0x00;

    /* 3. Cấu hình Prescaler chia 16:
     * f_timer = 16 MHz / 16 = 1 MHz (1 tick = 1 µs)
     * TIM4_PSCR = 0x04 (2^4 = 16)
     */
    TIM4_PSCR = 0x04;

    /* 4. Cấu hình Auto-reload ARR = 99 (100 ticks = 100 µs) */
    TIM4_ARR = 99;

    /* 5. Khởi tạo lại giá trị thanh ghi đếm */
    TIM4_CNTR = 0x00;

    /* 6. Tạo sự kiện cập nhật để nạp cấu hình Prescaler và ARR vào shadow register */
    TIM4_EGR = TIM4_EGR_UG;
    TIM4_SR &= ~TIM4_SR_UIF; /* Xóa cờ ngắt do EGR_UG tạo ra */

    /* 7. Cho phép ngắt Update */
    TIM4_IER |= TIM4_IER_UIE;

    /* 8. Kích hoạt bộ đếm Timer 4 */
    TIM4_CR1 |= TIM4_CR1_CEN;
}

/**
 * @brief Chương trình chính
 */
void main(void)
{
    uint32_t last_adc_time = 0;
    uint32_t last_dbg_time = 0;
    uint32_t last_motor_time = 0;
    uint32_t last_led_time = 0;
    uint32_t now;
    uint16_t motor_cycle_ms;
    uint8_t current_duty = 0;

    /* Biến quản lý kích hoạt Động cơ L9110S qua Biến trở 2 (PD6) */
    uint8_t trigger_armed = 0;
    uint8_t l9110s_running = 0;
    uint32_t l9110s_start_time = 0;

    /* 1. Khởi tạo xung nhịp 16 MHz */
    CLK_Init();

    /* 2. Cấu hình tất cả các chân GPIO */
    GPIO_Init();

    /* 3. Khởi tạo ngoại vi ADC1 cho Biến trở 1 (PD5) và Biến trở 2 (PD6) */
    ADC_Init();

    /* 4. Khởi tạo Timer 4 ngắt định thời 100µs cho PWM Quạt và bộ đếm ms */
    TIM4_Init();

    /* 5. Cho phép ngắt toàn cục (RIM) */
    enable_interrupts();

    /* Khởi tạo cờ Magic và bộ đếm vòng lặp */
    if (DBG_MAGIC != 0xA55A)
    {
        DBG_MAGIC = 0xA55A;
        DBG_RUN_COUNT = 1;
    }

    /* Đọc giá trị biến trở ban đầu */
    debug_adc1_raw = ADC_ReadAverage(ADC_CHANNEL_5, 4);
    debug_adc2_raw = ADC_ReadAverage(ADC_CHANNEL_6, 4);

    /* Xác định trạng thái Arming ban đầu của Biến trở 2:
     * - Nếu ban đầu <= 950: Đã arm, khi vặn lên >= 1015 sẽ kích hoạt ngay.
     * - Nếu ban đầu > 950: Chưa arm, phải vặn về <= 950 trước mới được kích hoạt.
     */
    if (debug_adc2_raw <= 950)
    {
        trigger_armed = 1;
    }
    else
    {
        trigger_armed = 0;
    }

    /* 6. Vòng lặp chính non-blocking 100%: hoàn toàn không dùng delay_ms() */
    while (1)
    {
        now = millis();

        /* ================================================================== */
        /* [1] CẬP NHẬT ADC & TÍNH TOÁN ĐIỀU KHIỂN (MỖI 25MS - NON-BLOCKING)  */
        /* ================================================================== */
        if ((uint32_t)(now - last_adc_time) >= 25)
        {
            last_adc_time = now;

            debug_adc1_raw = ADC_ReadAverage(ADC_CHANNEL_5, 4);
            DBG_ADC1_RAW   = debug_adc1_raw;

            debug_adc2_raw = ADC_ReadAverage(ADC_CHANNEL_6, 4);
            DBG_ADC2_RAW   = debug_adc2_raw;

            /* 1.1 Quy tắc điều khiển động cơ quạt bằng Biến trở 1 (PD5):
             *   - ADC1 < 300: Quạt DỪNG (0% công suất)
             *   - ADC1 từ 300 đến 1000: Bắt đầu từ 30% tăng dần tuyến tính lên 100%
             *     Duty% = 30 + (ADC1 - 300) / 10
             *   - ADC1 > 1000: Quay FULL 100% công suất
             */
            if (debug_adc1_raw < 300)
            {
                current_duty = 0;
                debug_fan_state = 0;
            }
            else if (debug_adc1_raw <= 1000)
            {
                current_duty = 30 + (uint8_t)((debug_adc1_raw - 300) / 10);
                if (current_duty > 100) current_duty = 100;
                debug_fan_state = 1;
            }
            else
            {
                current_duty = 100;
                debug_fan_state = 1;
            }

            /* Cập nhật mức duty cho ngắt Timer 4 thực thi nền */
            g_fan_duty = current_duty;

            debug_fan_duty = current_duty;
            DBG_FAN_DUTY_PCT = debug_fan_duty;
            DBG_FAN_STATE = debug_fan_state;

            /* 1.2 Logic kích hoạt Động cơ L9110S bằng Biến trở 2 (PD6):
             *   - Khi ADC2 giảm về <= 950: Arming (sẵn sàng kích hoạt)
             *   - Khi đã Arming và ADC2 tăng lên >= 1015: KÍCH HOẠT động cơ quay 10s!
             *   - Điều kiện để quay tiếp: xoay về <= 950 rồi xoay lên >= 1015.
             */
            if (debug_adc2_raw <= 950)
            {
                trigger_armed = 1;
            }
            else if (debug_adc2_raw >= 1015)
            {
                if (trigger_armed == 1)
                {
                    trigger_armed = 0;          /* Xóa cờ Arming: muốn chạy tiếp phải giảm về <= 950 */
                    l9110s_running = 1;         /* Đánh dấu bắt đầu chạy 10s */
                    l9110s_start_time = now;    /* Ghi nhận mốc thời gian bắt đầu */
                    L9110S_Motor_Set(1);        /* Bật động cơ L9110S quay */
                }
            }
        }

        /* Tăng bộ đếm vòng lặp debug mỗi 100ms */
        if ((uint32_t)(now - last_dbg_time) >= 100)
        {
            last_dbg_time = now;
            DBG_RUN_COUNT = DBG_RUN_COUNT + 1;
            debug_loop_count = DBG_RUN_COUNT;
        }

        /* ================================================================== */
        /* [2] ĐIỀU KHIỂN CÁC ĐỘNG CƠ (NON-BLOCKING MỖI 10MS)                  */
        /* ================================================================== */
        if ((uint32_t)(now - last_motor_time) >= 10)
        {
            last_motor_time = now;

            /* 2.1 Quản lý thời gian chạy 10 giây của Động cơ L9110S */
            if (l9110s_running)
            {
                uint32_t elapsed = (uint32_t)(now - l9110s_start_time);
                if (elapsed < 10000)
                {
                    L9110S_Motor_Set(1); /* Tiếp tục quay trong 10 giây */
                    debug_motor_state = 1; /* Đang chạy */
                    debug_motor_remain_sec = (uint16_t)((10000 - elapsed + 999) / 1000);
                }
                else
                {
                    L9110S_Motor_Set(0); /* Đủ 10s -> DỪNG HẲN */
                    l9110s_running = 0;
                    debug_motor_state = 0; /* Dừng hẳn */
                    debug_motor_remain_sec = 0;
                }
            }
            else
            {
                L9110S_Motor_Set(0);     /* Dừng hẳn */
                debug_motor_state = 0;
                debug_motor_remain_sec = 0;
            }

            DBG_MOTOR_STATE = debug_motor_state;
            DBG_MOTOR_REMAIN_SEC = debug_motor_remain_sec;

            /* 2.2 Động cơ MX1508 chạy tuần hoàn chu kỳ 12 giây */
            motor_cycle_ms = (uint16_t)(now % 12000);
            if (motor_cycle_ms < 3000)
            {
                MX1508_Motor_Set(1); /* TỚI 3s */
            }
            else if (motor_cycle_ms < 6000)
            {
                MX1508_Motor_Set(0); /* DỪNG 3s */
            }
            else if (motor_cycle_ms < 9000)
            {
                MX1508_Motor_Set(2); /* LÙI 3s */
            }
            else
            {
                MX1508_Motor_Set(0); /* DỪNG 3s */
            }
        }

        /* ================================================================== */
        /* [3] ĐẢO LED PC7 MỖI 500MS CHUẨN XÁC THEO MILLIS (NON-BLOCKING)     */
        /* ================================================================== */
        if ((uint32_t)(now - last_led_time) >= 500)
        {
            last_led_time = now;
            LED_Toggle();
        }
    }
}
