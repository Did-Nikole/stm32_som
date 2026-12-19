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

static uint8_t test_status_led(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    (void)RCC->AHB1ENR;

    /* PB2 push-pull output, low speed, no pull. */
    STATUS_LED_PORT->MODER = (STATUS_LED_PORT->MODER & ~(3UL << (STATUS_LED_PIN_NUM * 2U))) |
                             (1UL << (STATUS_LED_PIN_NUM * 2U));
    STATUS_LED_PORT->OTYPER &= ~STATUS_LED_MASK;
    STATUS_LED_PORT->PUPDR &= ~(3UL << (STATUS_LED_PIN_NUM * 2U));

    som_led_set(1U);
    delay_ms(5U);
    uint8_t hi_ok = ((STATUS_LED_PORT->IDR & STATUS_LED_MASK) != 0UL) ? 1U : 0U;

    som_led_set(0U);
    delay_ms(5U);
    uint8_t lo_ok = ((STATUS_LED_PORT->IDR & STATUS_LED_MASK) == 0UL) ? 1U : 0U;

    /* Leave LED on to indicate alive state. */
    som_led_set(1U);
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

void som_periph_run_tests(som_periph_report_t *out)
{
    out->led_ok    = test_status_led();
    out->eeprom_ok = test_i2c_eeprom();
    test_microsd(out);
}
