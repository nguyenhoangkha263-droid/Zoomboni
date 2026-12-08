/**
 * @file stm8s003f3.h
 * @brief Memory map and hardware register definitions for STM8S003F3P6.
 * Reference: ST RM0016 Reference Manual & STM8S003F3 Datasheet.
 */

#ifndef STM8S003F3_H
#define STM8S003F3_H

#include <stdint.h>

/* ========================================================================== */
/* Tương thích VS Code IntelliSense với từ khóa riêng của SDCC                */
/* ========================================================================== */
#if defined(__INTELLISENSE__) || !defined(__SDCC)
#define __interrupt(x)
#endif

/* ========================================================================== */
/* Clock System Registers (Base: 0x50C0)                                      */
/* ========================================================================== */
#define CLK_ICKR            (*(volatile uint8_t *)(0x50C0)) /* Internal clock register */
#define CLK_ECKR            (*(volatile uint8_t *)(0x50C1)) /* External clock register */
#define CLK_CMSR            (*(volatile uint8_t *)(0x50C3)) /* Clock master status register */
#define CLK_SWR             (*(volatile uint8_t *)(0x50C4)) /* Clock master switch register */
#define CLK_SWCR            (*(volatile uint8_t *)(0x50C5)) /* Clock switch control register */
#define CLK_CKDIVR          (*(volatile uint8_t *)(0x50C6)) /* Clock divider register */
#define CLK_PCKENR1         (*(volatile uint8_t *)(0x50C7)) /* Peripheral clock gating register 1 */
#define CLK_CSSR            (*(volatile uint8_t *)(0x50C8)) /* Clock security system register */
#define CLK_CCOR            (*(volatile uint8_t *)(0x50C9)) /* Configurable clock output register */
#define CLK_PCKENR2         (*(volatile uint8_t *)(0x50CA)) /* Peripheral clock gating register 2 */
#define CLK_HSITR           (*(volatile uint8_t *)(0x50CB)) /* HSI calibration register */
#define CLK_SWIMCCR         (*(volatile uint8_t *)(0x50CD)) /* SWIM clock control register */

/* CLK_CKDIVR bit masks */
#define CLK_CKDIVR_HSIDIV_1   (0x00 << 3) /* fHSI = 16 MHz / 1 = 16 MHz */
#define CLK_CKDIVR_HSIDIV_2   (0x01 << 3) /* fHSI = 16 MHz / 2 = 8 MHz */
#define CLK_CKDIVR_HSIDIV_4   (0x02 << 3) /* fHSI = 16 MHz / 4 = 4 MHz */
#define CLK_CKDIVR_HSIDIV_8   (0x03 << 3) /* fHSI = 16 MHz / 8 = 2 MHz (Default reset) */

#define CLK_CKDIVR_CPUDIV_1   (0x00)      /* fCPU = fMASTER / 1 (Default reset) */
#define CLK_CKDIVR_CPUDIV_2   (0x01)      /* fCPU = fMASTER / 2 */
#define CLK_CKDIVR_CPUDIV_4   (0x02)      /* fCPU = fMASTER / 4 */
#define CLK_CKDIVR_CPUDIV_8   (0x03)      /* fCPU = fMASTER / 8 */
#define CLK_CKDIVR_CPUDIV_16  (0x04)      /* fCPU = fMASTER / 16 */
#define CLK_CKDIVR_CPUDIV_32  (0x05)      /* fCPU = fMASTER / 32 */
#define CLK_CKDIVR_CPUDIV_64  (0x06)      /* fCPU = fMASTER / 64 */
#define CLK_CKDIVR_CPUDIV_128 (0x07)      /* fCPU = fMASTER / 128 */

/* ========================================================================== */
/* Port B Registers (Base: 0x5005)                                            */
/* STM8S003F3 TSSOP20: PB4 (Pin 12 - True Open Drain), PB5 (Pin 11 - True OD) */
/* ========================================================================== */
#define GPIOB_ODR           (*(volatile uint8_t *)(0x5005)) /* Output data register */
#define GPIOB_IDR           (*(volatile uint8_t *)(0x5006)) /* Input pin value register */
#define GPIOB_DDR           (*(volatile uint8_t *)(0x5007)) /* Data direction register (0: Input, 1: Output) */
#define GPIOB_CR1           (*(volatile uint8_t *)(0x5008)) /* Control register 1 (In Output: 0: Pseudo OD, 1: Push-Pull) */
#define GPIOB_CR2           (*(volatile uint8_t *)(0x5009)) /* Control register 2 (In Output: 0: 2MHz, 1: 10MHz speed) */

/* ========================================================================== */
/* Port C Registers (Base: 0x500A)                                            */
/* STM8S003F3 TSSOP20: PC3 (Pin 13), PC4 (Pin 14), PC5 (Pin 15), PC6 (Pin 16), PC7 (Pin 17) */
/* ========================================================================== */
#define GPIOC_ODR           (*(volatile uint8_t *)(0x500A)) /* Output data register */
#define GPIOC_IDR           (*(volatile uint8_t *)(0x500B)) /* Input pin value register */
#define GPIOC_DDR           (*(volatile uint8_t *)(0x500C)) /* Data direction register (0: Input, 1: Output) */
#define GPIOC_CR1           (*(volatile uint8_t *)(0x500D)) /* Control register 1 (In Output: 0: Pseudo OD, 1: Push-Pull) */
#define GPIOC_CR2           (*(volatile uint8_t *)(0x500E)) /* Control register 2 (In Output: 0: 2MHz, 1: 10MHz speed) */

/* ========================================================================== */
/* Port D Registers (Base: 0x500F)                                            */
/* STM8S003F3 TSSOP20: PD1 (Pin 18 - SWIM), PD2 (Pin 19), PD3 (Pin 20),       */
/*                     PD4 (Pin 1), PD5 (Pin 2 - AIN5), PD6 (Pin 3 - AIN6)   */
/* ========================================================================== */
#define GPIOD_ODR           (*(volatile uint8_t *)(0x500F)) /* Output data register */
#define GPIOD_IDR           (*(volatile uint8_t *)(0x5010)) /* Input pin value register */
#define GPIOD_DDR           (*(volatile uint8_t *)(0x5011)) /* Data direction register (0: Input, 1: Output) */
#define GPIOD_CR1           (*(volatile uint8_t *)(0x5012)) /* Control register 1 (Output: 0: OD, 1: PP; Input: 0: Float, 1: Pull-up) */
#define GPIOD_CR2           (*(volatile uint8_t *)(0x5013)) /* Control register 2 (Output: 0: 2MHz, 1: 10MHz; Input: 0: No exti, 1: Exti) */

/* ========================================================================== */
/* ADC1 Registers (Base: 0x5400)                                              */
/* ========================================================================== */
#define ADC_CSR             (*(volatile uint8_t *)(0x5400)) /* Control/status register */
#define ADC_CR1             (*(volatile uint8_t *)(0x5401)) /* Configuration register 1 */
#define ADC_CR2             (*(volatile uint8_t *)(0x5402)) /* Configuration register 2 */
#define ADC_CR3             (*(volatile uint8_t *)(0x5403)) /* Configuration register 3 */
#define ADC_DRH             (*(volatile uint8_t *)(0x5404)) /* Data register High */
#define ADC_DRL             (*(volatile uint8_t *)(0x5405)) /* Data register Low */
#define ADC_TDRH            (*(volatile uint8_t *)(0x5406)) /* Schmitt trigger disable High */
#define ADC_TDRL            (*(volatile uint8_t *)(0x5407)) /* Schmitt trigger disable Low */

/* ========================================================================== */
/* TIM4 Registers (Base: 0x5340) - Low-Density STM8S (STM8S003 / STM8S103)   */
/* Lưu ý: Trên dòng Low-Density 0x5341-0x5342 là Reserved, IER nằm ở 0x5343! */
/* ========================================================================== */
#define TIM4_CR1            (*(volatile uint8_t *)(0x5340)) /* Control register 1 */
#define TIM4_IER            (*(volatile uint8_t *)(0x5343)) /* Interrupt enable register */
#define TIM4_SR             (*(volatile uint8_t *)(0x5344)) /* Status register */
#define TIM4_EGR            (*(volatile uint8_t *)(0x5345)) /* Event generation register */
#define TIM4_CNTR           (*(volatile uint8_t *)(0x5346)) /* Counter register */
#define TIM4_PSCR           (*(volatile uint8_t *)(0x5347)) /* Prescaler register */
#define TIM4_ARR            (*(volatile uint8_t *)(0x5348)) /* Auto-reload register */

#define TIM4_CR1_CEN        (1 << 0) /* Counter enable */
#define TIM4_IER_UIE        (1 << 0) /* Update interrupt enable */
#define TIM4_SR_UIF         (1 << 0) /* Update interrupt flag */
#define TIM4_EGR_UG         (1 << 0) /* Update generation */

#define TIM4_UPD_OVF_IRQ    (23)     /* Vector IRQ cho TIM4 Update/Overflow trên SDCC */

/* Macro điều khiển ngắt toàn cục */
#define enable_interrupts()  __asm__("rim\n")
#define disable_interrupts() __asm__("sim\n")

/* ADC_CSR bit masks */
#define ADC_CSR_EOC         (1 << 7) /* End of conversion */
#define ADC_CSR_AWD         (1 << 6) /* Analog watchdog flag */
#define ADC_CSR_EOCIE       (1 << 5) /* Interrupt enable for EOC */
#define ADC_CSR_AWDIE       (1 << 4) /* Analog watchdog interrupt enable */

/* ADC Channels for STM8S003 */
#define ADC_CHANNEL_5       (5)      /* AIN5 on PD5 (Pin 2 TSSOP20) */
#define ADC_CHANNEL_6       (6)      /* AIN6 on PD6 (Pin 3 TSSOP20) */

/* ADC_CR1 bit masks */
#define ADC_CR1_ADON        (1 << 0) /* A/D Converter on/off */
#define ADC_CR1_CONT        (1 << 1) /* Continuous conversion mode */
#define ADC_CR1_SPSEL_DIV2  (0x00 << 4) /* fADC = fMASTER / 2 */
#define ADC_CR1_SPSEL_DIV8  (0x04 << 4) /* fADC = fMASTER / 8 (2 MHz at 16 MHz fMASTER) */

/* ADC_CR2 bit masks */
#define ADC_CR2_ALIGN       (1 << 3) /* Data alignment: 1 = Right aligned (10-bit) */

/* ========================================================================== */
/* UART1 Registers (Base: 0x5230)                                             */
/* STM8S003F3 TSSOP20: Pin 2 (PD5 - UART1_TX), Pin 3 (PD6 - UART1_RX)        */
/* ========================================================================== */
#define UART1_SR            (*(volatile uint8_t *)(0x5230)) /* Status register */
#define UART1_DR            (*(volatile uint8_t *)(0x5231)) /* Data register */
#define UART1_BRR1          (*(volatile uint8_t *)(0x5232)) /* Baud rate register 1 */
#define UART1_BRR2          (*(volatile uint8_t *)(0x5233)) /* Baud rate register 2 */
#define UART1_CR1           (*(volatile uint8_t *)(0x5234)) /* Control register 1 */
#define UART1_CR2           (*(volatile uint8_t *)(0x5235)) /* Control register 2 */
#define UART1_CR3           (*(volatile uint8_t *)(0x5236)) /* Control register 3 */

/* UART1 Status Register Flags */
#define UART1_SR_TXE        (1 << 7) /* Transmit data register empty */
#define UART1_SR_TC         (1 << 6) /* Transmission complete */
#define UART1_SR_RXNE       (1 << 5) /* Read data register not empty */

/* UART1 Control Register 2 Flags */
#define UART1_CR2_TEN       (1 << 3) /* Transmitter enable */
#define UART1_CR2_REN       (1 << 2) /* Receiver enable */

/* ========================================================================== */
/* Flash & Data EEPROM Registers (Base: 0x505A)                               */
/* ========================================================================== */
#define FLASH_CR1           (*(volatile uint8_t *)(0x505A)) /* Flash control register 1 */
#define FLASH_CR2           (*(volatile uint8_t *)(0x505B)) /* Flash control register 2 */
#define FLASH_NCR2          (*(volatile uint8_t *)(0x505C)) /* Flash complementary control register 2 */
#define FLASH_FPR           (*(volatile uint8_t *)(0x505D)) /* Flash protection register */
#define FLASH_NFPR          (*(volatile uint8_t *)(0x505E)) /* Flash complementary protection register */
#define FLASH_IAPSR         (*(volatile uint8_t *)(0x505F)) /* Flash in-application programming status register */
#define FLASH_PUKR          (*(volatile uint8_t *)(0x5062)) /* Flash program memory unprotection register */
#define FLASH_DUKR          (*(volatile uint8_t *)(0x5064)) /* Flash data EEPROM unprotection register */

/* FLASH_IAPSR Bit Masks */
#define FLASH_IAPSR_DUL     (1 << 3) /* Data EEPROM unlocked flag */
#define FLASH_IAPSR_EOP     (1 << 2) /* End of programming (write / erase) flag */
#define FLASH_IAPSR_PUL     (1 << 1) /* Program memory unlocked flag */

/* Data EEPROM Address Range (128 Bytes on STM8S003F3) */
#define EEPROM_BASE_ADDR    0x4000
#define EEPROM_END_ADDR     0x407F

/* Flash DUKR Keys for Data EEPROM Unlock (MASS Keys) */
#define FLASH_RASS_KEY1     0xAE
#define FLASH_RASS_KEY2     0x56

/* ========================================================================== */
/* Pin Mappings & Definitions theo so do ket noi cua nguoi dung             */
/* ========================================================================== */

/* Port C Pins */
#define PIN_PC3             (1 << 3) /* Pin 13 TSSOP20: MX1508 INB (Chân số 3 IC MX1508) */
#define PIN_PC4             (1 << 4) /* Pin 14 TSSOP20: MX1508 INA (Chân số 2 IC MX1508) */
#define PIN_PC5             (1 << 5) /* Pin 15 TSSOP20: L9110S IN2 */
#define PIN_PC6             (1 << 6) /* Pin 16 TSSOP20: L9110S IN1 */
#define PIN_PC7             (1 << 7) /* Pin 17 TSSOP20: Led */

/* Port D Pins */
#define PIN_PD2             (1 << 2) /* Pin 19 TSSOP20: Mosfet 1 (Động cơ quạt) */
#define PIN_FAN_MOTOR       PIN_PD2  /* Alias: Động cơ quạt */
#define PIN_PD3             (1 << 3) /* Pin 20 TSSOP20: Buzzer co tan so */
#define PIN_PD4             (1 << 4) /* Pin 1  TSSOP20: Cam bien hong ngoai (IR Sensor) */
#define PIN_PD5             (1 << 5) /* Pin 2  TSSOP20: ADC kenh 1 (AIN5) */
#define PIN_PD6             (1 << 6) /* Pin 3  TSSOP20: ADC kenh 2 (AIN6) */

/* Port B Pins (True Open Drain Pins on STM8S003) */
#define PIN_PB4             (1 << 4) /* Pin 12 TSSOP20 */
#define PIN_PB5             (1 << 5) /* Pin 11 TSSOP20 */

#endif /* STM8S003F3_H */
