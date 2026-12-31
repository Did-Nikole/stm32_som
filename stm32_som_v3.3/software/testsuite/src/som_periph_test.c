/**
 * @file som_periph_test.c
 * @brief Onboard peripheral self-tests for stm32_som_v3.3 (REV 3.3r3).
 */

#include "som_periph_test.h"
#include "board_v33.h"
#include "clock_test.h"
#include "i2c_eeprom.h"
#include "sdio_sd.h"

/* Scratch location in 24LC16B Block 7 (7-bit addr 0x57), last byte (0xFF), leaving Block 0 BootState_t untouched. */
#define EEPROM_TEST_BLOCK   0x57U
#define EEPROM_TEST_OFFSET  0xFFU

static uint8_t g_sd_sector0[512] __attribute__((aligned(4)));

static inline uint32_t irq_save(void)
{
    uint32_t primask;
    __asm__ volatile ("mrs %0, primask\n\tcpsid i" : "=r"(primask) :: "memory");
    return primask;
}

static inline void irq_restore(uint32_t primask)
{
    __asm__ volatile ("msr primask, %0" :: "r"(primask) : "memory");
}

void som_led_set(uint8_t on)
{
    if (on != 0U) {
        STATUS_LED_PORT->BSRR = STATUS_LED_MASK;
    } else {
        STATUS_LED_PORT->BSRR = STATUS_LED_MASK << 16U;
    }
}

void som_led_toggle(void)
{
    if ((STATUS_LED_PORT->ODR & STATUS_LED_MASK) != 0UL) {
        STATUS_LED_PORT->BSRR = STATUS_LED_MASK << 16U;
    } else {
        STATUS_LED_PORT->BSRR = STATUS_LED_MASK;
    }
}

static void pb2_init_fast_output(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    (void)RCC->AHB1ENR;

    /* PB2 push-pull output, very high speed (for crisp WS2812B edges), no pull. */
    STATUS_LED_PORT->MODER = (STATUS_LED_PORT->MODER & ~(3UL << (STATUS_LED_PIN_NUM * 2U))) |
                             (1UL << (STATUS_LED_PIN_NUM * 2U));
    STATUS_LED_PORT->OTYPER &= ~STATUS_LED_MASK;
    STATUS_LED_PORT->OSPEEDR |= (3UL << (STATUS_LED_PIN_NUM * 2U));
    STATUS_LED_PORT->PUPDR &= ~(3UL << (STATUS_LED_PIN_NUM * 2U));
}

void som_ws2812_set_rgb(uint8_t r, uint8_t g, uint8_t b, uint32_t sysclk_hz)
{
    pb2_init_fast_output();

    /* Ensure DWT cycle counter is enabled. */
    COREDEBUG_DEMCR |= DEMCR_TRCENA;
    DWT_CTRL |= DWT_CTRL_CYCCNTENA;

    uint32_t mhz   = (sysclk_hz >= 1000000UL) ? (sysclk_hz / 1000000UL) : 16UL;
    uint32_t t0h   = (mhz * 35UL) / 100UL;   /* ~350 ns */
    uint32_t t1h   = (mhz * 75UL) / 100UL;   /* ~750 ns */
    uint32_t t_tot = (mhz * 125UL) / 100UL;  /* ~1250 ns */
    if (t0h < 2UL)   { t0h = 2UL; }
    if (t1h < 4UL)   { t1h = 4UL; }
    if (t_tot < 8UL) { t_tot = 8UL; }

    uint32_t grb = ((uint32_t)g << 16U) | ((uint32_t)r << 8U) | (uint32_t)b;
    uint32_t mask_set = STATUS_LED_MASK;
    uint32_t mask_clr = STATUS_LED_MASK << 16U;

    /* Hold low >= 60 us latch before frame. */
    STATUS_LED_PORT->BSRR = mask_clr;
    uint32_t latch_cycles = mhz * 80UL;
    uint32_t t_latch = DWT_CYCCNT;
    while ((uint32_t)(DWT_CYCCNT - t_latch) < latch_cycles) {
        /* spin */
    }

    uint32_t primask = irq_save();
    for (uint8_t bit = 0U; bit < 24U; bit++) {
        uint32_t t_high = ((grb & 0x00800000UL) != 0UL) ? t1h : t0h;
        uint32_t t0 = DWT_CYCCNT;
        STATUS_LED_PORT->BSRR = mask_set;
        while ((uint32_t)(DWT_CYCCNT - t0) < t_high) {
            /* spin */
        }
        STATUS_LED_PORT->BSRR = mask_clr;
        while ((uint32_t)(DWT_CYCCNT - t0) < t_tot) {
            /* spin */
        }
        grb <<= 1U;
    }
    irq_restore(primask);
}

void som_ws2812_rgb_sweep(uint32_t sysclk_hz)
{
    /* Gentle brightness (32/255) Red -> Green -> Blue visual check on D4. */
    som_ws2812_set_rgb(32U, 0U, 0U, sysclk_hz);
    delay_ms(250U);
    som_ws2812_set_rgb(0U, 32U, 0U, sysclk_hz);
    delay_ms(250U);
    som_ws2812_set_rgb(0U, 0U, 32U, sysclk_hz);
    delay_ms(250U);
    som_ws2812_set_rgb(0U, 0U, 0U, sysclk_hz);
}

static uint8_t test_status_led(void)
{
    pb2_init_fast_output();

    som_led_set(1U);
    delay_ms(2U);
    uint8_t hi_ok = ((STATUS_LED_PORT->IDR & STATUS_LED_MASK) != 0UL) ? 1U : 0U;

    som_led_set(0U);
    delay_ms(2U);
    uint8_t lo_ok = ((STATUS_LED_PORT->IDR & STATUS_LED_MASK) == 0UL) ? 1U : 0U;

    return (hi_ok && lo_ok) ? 1U : 0U;
}

static uint8_t test_i2c_eeprom(void)
{
    uint8_t orig = 0U;
    uint8_t rd   = 0U;
    uint8_t pat1 = 0xA5U;
    uint8_t pat2 = 0x5AU;

    eeprom_i2c_init();

    if (!eeprom_read_bytes(EEPROM_TEST_BLOCK, EEPROM_TEST_OFFSET, &orig, 1U)) {
        return 0U;
    }

    if (!eeprom_write_page_ack_poll(EEPROM_TEST_BLOCK, EEPROM_TEST_OFFSET, &pat1, 1U)) {
        return 0U;
    }
    if (!eeprom_read_bytes(EEPROM_TEST_BLOCK, EEPROM_TEST_OFFSET, &rd, 1U) || rd != pat1) {
        (void)eeprom_write_page_ack_poll(EEPROM_TEST_BLOCK, EEPROM_TEST_OFFSET, &orig, 1U);
        return 0U;
    }

    if (!eeprom_write_page_ack_poll(EEPROM_TEST_BLOCK, EEPROM_TEST_OFFSET, &pat2, 1U)) {
        (void)eeprom_write_page_ack_poll(EEPROM_TEST_BLOCK, EEPROM_TEST_OFFSET, &orig, 1U);
        return 0U;
    }
    if (!eeprom_read_bytes(EEPROM_TEST_BLOCK, EEPROM_TEST_OFFSET, &rd, 1U) || rd != pat2) {
        (void)eeprom_write_page_ack_poll(EEPROM_TEST_BLOCK, EEPROM_TEST_OFFSET, &orig, 1U);
        return 0U;
    }

    /* Restore original byte so test is non-destructive. */
    if (!eeprom_write_page_ack_poll(EEPROM_TEST_BLOCK, EEPROM_TEST_OFFSET, &orig, 1U)) {
        return 0U;
    }
    return 1U;
}

static void test_microsd(som_periph_report_t *out)
{
    out->sd_card_present = 0U;
    out->sd_init_ok      = 0U;
    out->sd_read_ok      = 0U;
    out->sd_mbr_sig      = 0U;

    sd_cd_init();
    delay_ms(5U);

    if (!sd_is_card_inserted()) {
        return;
    }

    out->sd_card_present = 1U;

    if (!sd_init()) {
        sd_deinit();
        return;
    }
    out->sd_init_ok = 1U;

    if (sd_read_blocks(0UL, 1UL, g_sd_sector0)) {
        out->sd_read_ok = 1U;
        out->sd_mbr_sig = (uint16_t)((uint16_t)g_sd_sector0[510] |
                                     ((uint16_t)g_sd_sector0[511] << 8U));
    }

    sd_deinit();
}

void som_periph_run_tests(som_periph_report_t *out, uint32_t sysclk_hz)
{
    out->led_ok       = test_status_led();
    out->eeprom_ok    = test_i2c_eeprom();
    test_microsd(out);
    som_ws2812_rgb_sweep(sysclk_hz);
    out->ws2812_swept = 1U;
}
