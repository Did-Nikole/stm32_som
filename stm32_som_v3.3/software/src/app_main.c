/**
 * @file app_main.c
 * @brief Minimal reference application @ 0x08010000 for testing the v3.3 bootloader.
 *
 * Relocates SCB->VTOR to 0x08010000, configures 168 MHz clocks, reads and clears
 * the bootloader diagnostic latch in RTC->BKP0R, acknowledges successful boot in
 * 24LC16B EEPROM, and blinks the PB2 Status LED at 1 Hz (100 ms ON / 900 ms OFF).
 */

#include "board_v33.h"
#include "boot_status.h"
#include "clock.h"
#include "i2c_eeprom.h"

/** @brief Last bootloader diagnostic status latched on entry. */
volatile uint32_t g_boot_diag = 0UL;

int main(void)
{
    SCB->VTOR = APPLICATION_ADDRESS;
    cpu_dsb();
    cpu_isb();

    system_clock_init_168mhz();
    g_boot_diag = check_bootloader_status();

    eeprom_i2c_init();
    (void)app_acknowledge_successful_boot();

    /* Configure PB2 Status LED as push-pull output for 1 Hz app alive pulse. */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    (void)RCC->AHB1ENR;
    STATUS_LED_PORT->MODER = (STATUS_LED_PORT->MODER & ~(3UL << (STATUS_LED_PIN_NUM * 2U))) |
                             (1UL << (STATUS_LED_PIN_NUM * 2U));

    while (1) {
        STATUS_LED_PORT->BSRR = STATUS_LED_MASK;
        systick_delay_ms(100UL);
        STATUS_LED_PORT->BSRR = STATUS_LED_MASK << 16U;
        systick_delay_ms(900UL);
    }
}
