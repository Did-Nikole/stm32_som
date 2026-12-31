/**
 * @file som_periph_test.h
 * @brief Onboard peripheral self-tests for stm32_som_v3.3 (REV 3.3r3).
 *
 * Tests:
 *   - PB2 Status LED (D3) / WS2812B RGB NeoPixel (D4) on PB2
 *   - I2C1 24LC16BT-I/OT EEPROM (U5, PB6/PB7) non-destructive scratch R/W/restore
 *   - microSD Card-Detect (PC7) + 4-bit SDIO (PC8..PC12, PD2) Sector 0 read
 */

#ifndef SOM_PERIPH_TEST_H
#define SOM_PERIPH_TEST_H

#include <stdint.h>

typedef struct {
    uint8_t  led_ok;           /**< 1 if PB2 output readback toggles high & low */
    uint8_t  eeprom_ok;        /**< 1 if 24LC16B scratch write/readback/restore passed */
    uint8_t  sd_card_present;  /**< 1 if PC7 active-low card detect is asserted */
    uint8_t  sd_init_ok;       /**< 1 if 4-bit SDIO init succeeded */
    uint8_t  sd_read_ok;       /**< 1 if Sector 0 (512B) DMA read succeeded */
    uint8_t  ws2812_swept;     /**< 1 if WS2812B R->G->B sweep completed on PB2 */
    uint16_t sd_mbr_sig;       /**< Last two bytes of Sector 0 (0xAA55 for valid MBR) */
} som_periph_report_t;

/** @brief Run all v3.3r3 onboard peripheral tests. */
void som_periph_run_tests(som_periph_report_t *out, uint32_t sysclk_hz);

/** @brief Set PB2 Status LED state (non-zero = ON, 0 = OFF). */
void som_led_set(uint8_t on);

/** @brief Toggle PB2 Status LED. */
void som_led_toggle(void);

/** @brief Send a single 24-bit GRB frame to WS2812B D4 on PB2 using DWT_CYCCNT. */
void som_ws2812_set_rgb(uint8_t r, uint8_t g, uint8_t b, uint32_t sysclk_hz);

/** @brief Run a visible Red -> Green -> Blue sweep on WS2812B D4 (PB2). */
void som_ws2812_rgb_sweep(uint32_t sysclk_hz);

#endif /* SOM_PERIPH_TEST_H */
