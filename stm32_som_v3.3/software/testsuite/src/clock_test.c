/**
 * @file clock_test.c
 * @brief 16 MHz HSE crystal bring-up, 168 MHz PLL configuration, and MCO1.
 */

#include "clock_test.h"
#include "stm32f407_regs.h"

/** @brief Maximum polling iterations waiting for HSE or PLL lock. */
#define CLOCK_LOCK_TIMEOUT 2000000UL

void clock_init_168mhz(clock_status_t *out)
{
    uint32_t loops = 0U;

    out->sysclk_hz      = 16000000UL;
    out->reset_csr      = RCC->CSR;
    out->hse_wait_loops = 0U;
    out->pll_wait_loops = 0U;
    out->hse_ok         = 0U;
    out->pll_ok         = 0U;
    out->usb_clock_ok   = 0U;
    out->mco1_enabled   = 0U;

    /* Clear latched reset flags so subsequent SW1 reset presses read cleanly. */
    RCC->CSR |= RCC_CSR_RMVF;

    /* Enable PWR peripheral and select Voltage Scale 1 (required for 168 MHz). */
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    (void)RCC->APB1ENR;
    PWR->CR |= PWR_CR_VOS;

    /* Start 16 MHz external crystal oscillator (Y1 on PH0/PH1). */
    RCC->CR |= RCC_CR_HSEON;
    while (((RCC->CR & RCC_CR_HSERDY) == 0U) && (loops < CLOCK_LOCK_TIMEOUT)) {
        loops++;
    }
    out->hse_wait_loops = loops;

    if ((RCC->CR & RCC_CR_HSERDY) == 0U) {
        /* HSE failed to oscillate: fall back safely to 16 MHz internal HSI. */
        RCC->CR &= ~RCC_CR_HSEON;
        systick_init(out->sysclk_hz);
        return;
    }
    out->hse_ok = 1U;

    /* Configure 5 wait states + prefetch + I-cache + D-cache for 168 MHz @ 3.3V. */
    FLASH->ACR = FLASH_ACR_LATENCY_5WS | FLASH_ACR_PRFTEN |
                 FLASH_ACR_ICEN | FLASH_ACR_DCEN;

    /* Configure bus prescalers: AHB=/1 (168 MHz), APB1=/4 (42 MHz), APB2=/2 (84 MHz). */
    RCC->CFGR = (RCC->CFGR & ~(0xFUL << 4 | 0x7UL << 10 | 0x7UL << 13)) |
                RCC_CFGR_PPRE1_DIV4 | RCC_CFGR_PPRE2_DIV2;

    /*
     * PLL configuration for 16 MHz HSE:
     *   VCO_in  = 16 MHz / PLLM(8)  = 2 MHz
     *   VCO_out = 2 MHz * PLLN(168) = 336 MHz
     *   SYSCLK  = 336 MHz / PLLP(2) = 168 MHz (PLLP encoding 0 => div 2)
     *   PLL48   = 336 MHz / PLLQ(7) = 48 MHz  (exact for USB OTG_FS & RNG)
     */
    RCC->CR &= ~RCC_CR_PLLON;
    while ((RCC->CR & RCC_CR_PLLRDY) != 0U) {
        __asm__ volatile("nop");
    }

    RCC->PLLCFGR = (8UL << 0) |
                   (168UL << 6) |
                   (0UL << 16) |
                   RCC_PLLCFGR_PLLSRC_HSE |
                   (7UL << 24);

    RCC->CR |= RCC_CR_PLLON;
    loops = 0U;
    while (((RCC->CR & RCC_CR_PLLRDY) == 0U) && (loops < CLOCK_LOCK_TIMEOUT)) {
        loops++;
    }
    out->pll_wait_loops = loops;

    if ((RCC->CR & RCC_CR_PLLRDY) == 0U) {
        systick_init(out->sysclk_hz);
        return;
    }

    /* Switch SYSCLK source to PLL. */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW_MASK) | RCC_CFGR_SW_PLL;
    loops = 0U;
    while (((RCC->CFGR & RCC_CFGR_SWS_MASK) != RCC_CFGR_SWS_PLL) &&
           (loops < CLOCK_LOCK_TIMEOUT)) {
        loops++;
    }

    if ((RCC->CFGR & RCC_CFGR_SWS_MASK) == RCC_CFGR_SWS_PLL) {
        out->pll_ok       = 1U;
        out->usb_clock_ok = 1U;
        out->sysclk_hz    = 168000000UL;
    }

    systick_init(out->sysclk_hz);
}

void clock_set_mco1(uint8_t enable, clock_status_t *status)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    (void)RCC->AHB1ENR;

    if (enable != 0U) {
        /* Route HSE / 4 (4.000 MHz) to PA8 (AF0 = MCO1). */
        RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_MCO1_MASK | RCC_CFGR_MCO1PRE_MASK)) |
                    RCC_CFGR_MCO1_HSE | RCC_CFGR_MCO1PRE_DIV4;
        GPIOA->MODER   = (GPIOA->MODER & ~(3UL << (8U * 2U))) | (2UL << (8U * 2U));
        GPIOA->OSPEEDR = (GPIOA->OSPEEDR & ~(3UL << (8U * 2U))) | (3UL << (8U * 2U));
        GPIOA->AFR[1] &= ~(0xFUL << 0U);
        status->mco1_enabled = 1U;
    } else {
        /* Return PA8 to high-Z input. */
        GPIOA->MODER &= ~(3UL << (8U * 2U));
        status->mco1_enabled = 0U;
    }
}
