/**
 * @file clock_test.h
 * @brief 16 MHz HSE crystal bring-up, 168 MHz PLL lock, and MCO1 clock output.
 */

#ifndef CLOCK_TEST_H
#define CLOCK_TEST_H

#include <stdint.h>

/** @brief Results of the STM32 SOM clock bring-up sequence. */
typedef struct {
    uint32_t sysclk_hz;        /**< Active SYSCLK frequency in Hz */
    uint32_t reset_csr;        /**< Raw RCC->CSR reset flags captured on boot */
    uint32_t hse_wait_loops;   /**< Poll iterations until HSERDY asserted */
    uint32_t pll_wait_loops;   /**< Poll iterations until PLLRDY asserted */
    uint8_t  hse_ok;           /**< 1 if 16 MHz HSE crystal started cleanly */
    uint8_t  pll_ok;           /**< 1 if 168 MHz / 48 MHz PLL locked cleanly */
    uint8_t  usb_clock_ok;     /**< 1 if exact 48 MHz PLL48CLK is available */
    uint8_t  mco1_enabled;     /**< 1 if PA8 MCO1 (HSE/4 = 4 MHz) is active */
} clock_status_t;

/** @brief SysTick helper provided by startup.c. */
extern void systick_init(uint32_t sysclk_hz);
extern uint32_t millis(void);
extern void delay_ms(uint32_t ms);

/**
 * @brief Initialize system clocks from the 16 MHz HSE crystal (Y1).
 *
 * Configures Voltage Scale 1, 5 Flash wait states + ART Accelerator, and PLL
 * (PLLM=8, PLLN=168, PLLP=2, PLLQ=7) for 168 MHz SYSCLK and 48 MHz USB/RNG.
 * Falls back cleanly to 16 MHz HSI if Y1 fails to oscillate.
 *
 * @param out Pointer to clock status structure populated by this routine.
 */
void clock_init_168mhz(clock_status_t *out);

/**
 * @brief Enable or disable 4.000 MHz (HSE/4) reference clock on PA8 (MCO1).
 *
 * Allows direct frequency verification of Y1 with an oscilloscope or logic
 * analyzer without touching crystal pins PH0/PH1.
 *
 * @param enable Non-zero to drive MCO1 on PA8; 0 to return PA8 to input.
 * @param status Pointer to clock status struct to update mco1_enabled flag.
 */
void clock_set_mco1(uint8_t enable, clock_status_t *status);

#endif /* CLOCK_TEST_H */
