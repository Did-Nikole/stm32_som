/**
 * @file main.c
 * @brief STM32 SOM v3.3r3 Hardware Testsuite Firmware.
 *
 * Executes full power-on self-test (POST) at boot:
 *   - 16 MHz HSE crystal (Y1), 168 MHz SYSCLK PLL, 48 MHz USB/SDIO PLL
 *   - Genuine STM32F407/F429 silicon check (DEV_ID, REV_ID, UID, Flash, SRAM, FPU)
 *   - PB2 Status LED (D3) + WS2812B RGB LED (D4) R->G->B sweep & PASS/FAIL indicator
 *   - I2C1 24LC16BT-I/OT EEPROM (PB6/PB7) non-destructive R/W/restore check
 *   - microSD Card-Detect (PC7) + 4-bit SDIO Sector 0 read check
 *   - USB-C OTG_FS CDC ACM console (/dev/ttyACM*) + SWD-readable globals for testsuite.py
 */

#include <stddef.h>
#include <stdint.h>

#include "board_v33.h"
#include "clock_test.h"
#include "genuine_check.h"
#include "sdio_sd.h"
#include "som_periph_test.h"
#include "stm32f407_regs.h"
#include "usb_cdc.h"

/* Non-static globals so OpenOCD SWD can inspect results directly even without USB-C. */
volatile clock_status_t      g_clk;
volatile som_periph_report_t g_periph;
volatile uint32_t            g_testsuite_done = 0UL;

static void print_u32(uint32_t val)
{
    char buf[12];
    int idx = 0;

    if (val == 0U) {
        usb_cdc_puts("0");
        return;
    }
    while (val > 0U) {
        buf[idx++] = (char)('0' + (val % 10U));
        val /= 10U;
    }
    while (idx > 0) {
        uint8_t ch = (uint8_t)buf[--idx];
        usb_cdc_write(&ch, 1U);
    }
}

static void print_hex(uint32_t val, uint8_t digits)
{
    static const char hex_chars[16] = "0123456789ABCDEF";
    char buf[10];

    buf[0] = '0';
    buf[1] = 'x';
    for (uint8_t i = 0U; i < digits; i++) {
        uint8_t shift = (uint8_t)((digits - 1U - i) * 4U);
        buf[2U + i] = hex_chars[(val >> shift) & 0x0FUL];
    }
    usb_cdc_write((const uint8_t *)buf, (size_t)(digits + 2U));
}

static void print_result(const char *tag, const char *name, const char *detail)
{
    usb_cdc_puts(tag);
    usb_cdc_puts(" ");
    usb_cdc_puts(name);
    if (detail != NULL && detail[0] != '\0') {
        usb_cdc_puts(": ");
        usb_cdc_puts(detail);
    }
    usb_cdc_puts("\r\n");
}

static uint8_t compute_overall_pass(void)
{
    const volatile som_genuine_report_t *r = &g_som_report;
    if (!g_clk.hse_ok || !g_clk.pll_ok || !g_clk.usb_clock_ok) {
        return 0U;
    }
    if (r->total_checks == 0U || r->passed_checks != r->total_checks) {
        return 0U;
    }
    if (!g_periph.led_ok || !g_periph.eeprom_ok) {
        return 0U;
    }
    if (g_periph.sd_card_present && (!g_periph.sd_init_ok || !g_periph.sd_read_ok)) {
        return 0U;
    }
    return 1U;
}

static void run_all_tests(void)
{
    g_testsuite_done = 0UL;
    genuine_run_all_checks((const clock_status_t *)&g_clk, (som_genuine_report_t *)&g_som_report);
    som_periph_run_tests((som_periph_report_t *)&g_periph, g_clk.sysclk_hz);
    g_testsuite_done = 0x50415353UL; /* 'PASS' sentinel indicating POST finished */
}

static void print_full_report(void)
{
    const volatile som_genuine_report_t *r = &g_som_report;
    uint8_t all_core_ok = compute_overall_pass();

    usb_cdc_puts("\r\n=== STM32_SOM_V3.3_TESTSUITE_BEGIN ===\r\n");

    /* 1. Silicon ID & Revision */
    usb_cdc_puts("INFO MCU_DEV_ID=");
    print_hex(r->dev_id, 3U);
    usb_cdc_puts(" REV_ID=");
    print_hex(r->rev_id, 4U);
    usb_cdc_puts(" FLASH_KB=");
    print_u32(r->flash_size_kb);
    usb_cdc_puts(" UID=");
    print_hex(r->uid[2], 8U);
    usb_cdc_puts("-");
    print_hex(r->uid[1], 8U);
    usb_cdc_puts("-");
    print_hex(r->uid[0], 8U);
    usb_cdc_puts("\r\n");

    /* 2. Clocks */
    if (g_clk.hse_ok) {
        print_result("[PASS]", "CLOCK_HSE_16MHZ", "16 MHz crystal Y1 oscillating");
    } else {
        print_result("[FAIL]", "CLOCK_HSE_16MHZ", "HSE failed, running on HSI");
    }

    if (g_clk.pll_ok && g_clk.usb_clock_ok) {
        print_result("[PASS]", "CLOCK_PLL_168MHZ", "SYSCLK=168MHz PLL48=48MHz");
    } else {
        print_result("[FAIL]", "CLOCK_PLL_168MHZ", "PLL lock failed");
    }

    /* 3. Genuine Silicon & Core POST */
    if (r->total_checks > 0U && r->passed_checks == r->total_checks) {
        usb_cdc_puts("[PASS] SILICON_POST: ");
        print_u32(r->passed_checks);
        usb_cdc_puts("/");
        print_u32(r->total_checks);
        usb_cdc_puts(" genuine STM32F4 core/memory/periph checks passed\r\n");
    } else {
        usb_cdc_puts("[FAIL] SILICON_POST: ");
        print_u32(r->passed_checks);
        usb_cdc_puts("/");
        print_u32(r->total_checks);
        usb_cdc_puts(" checks passed\r\n");
    }

    /* 4. USB-C OTG_FS (inherently verified if host receives this report) */
    print_result("[PASS]", "USB_C_CDC", "OTG_FS Full-Speed CDC ACM active");

    /* 5. Status LED & WS2812B PB2 */
    if (g_periph.led_ok && g_periph.ws2812_swept) {
        print_result("[PASS]", "WS2812B_PB2", "PB2 I/O OK + WS2812B R->G->B sweep complete");
    } else {
        print_result("[FAIL]", "WS2812B_PB2", "PB2 readback mismatch");
    }

    /* 6. I2C1 EEPROM 24LC16B */
    if (g_periph.eeprom_ok) {
        print_result("[PASS]", "I2C1_EEPROM_24LC16B", "PB6/PB7 scratch R/W/restore OK");
    } else {
        print_result("[FAIL]", "I2C1_EEPROM_24LC16B", "No ACK or readback mismatch on 24LC16B");
    }

    /* 7. microSD Card-Detect (PC7) & 4-bit SDIO */
    if (!g_periph.sd_card_present) {
        print_result("[SKIP]", "MICROSD_SDIO", "No card inserted (PC7 HIGH)");
    } else if (g_periph.sd_init_ok && g_periph.sd_read_ok) {
        usb_cdc_puts("[PASS] MICROSD_SDIO: PC7 LOW, 4-bit SDIO Sector 0 read OK (sig=");
        print_hex(g_periph.sd_mbr_sig, 4U);
        usb_cdc_puts(")\r\n");
    } else {
        uint8_t  sd_stage = 0U;
        uint32_t sd_sta   = 0UL;
        uint8_t  sd_v2    = 0U;
        sd_get_last_diag(&sd_stage, &sd_sta, &sd_v2);
        usb_cdc_puts("[FAIL] MICROSD_SDIO: ");
        usb_cdc_puts(g_periph.sd_init_ok ? "4-bit SDIO Sector 0 read failed" : "4-bit SDIO init failed");
        usb_cdc_puts(" (stage=");
        print_u32(sd_stage);
        usb_cdc_puts(" v2=");
        print_u32(sd_v2);
        usb_cdc_puts(" STA=");
        print_hex(sd_sta, 8U);
        usb_cdc_puts(")\r\n");
    }

    if (all_core_ok) {
        usb_cdc_puts("SUMMARY: PASS\r\n");
    } else {
        usb_cdc_puts("SUMMARY: FAIL\r\n");
    }
    usb_cdc_puts("=== STM32_SOM_V3.3_TESTSUITE_END ===\r\n");
}

static void print_help(void)
{
    usb_cdc_puts(
        "\r\nSTM32 SOM v3.3r3 Testsuite Commands:\r\n"
        "  r  - Print full test report\r\n"
        "  t  - Re-run all tests and print report\r\n"
        "  w  - Run WS2812B R->G->B color sweep on PB2\r\n"
        "  m  - Toggle 4 MHz MCO1 on PA8\r\n"
        "  h  - Show this help\r\n"
    );
}

int main(void)
{
    clock_init_168mhz((clock_status_t *)&g_clk);
    systick_init(g_clk.sysclk_hz);

    run_all_tests();

    if (g_clk.usb_clock_ok) {
        usb_cdc_init();
    }

    uint32_t last_blink = millis();
    uint8_t  led_phase = 0U;
    uint8_t  banner_sent = 0U;
    uint8_t  overall_ok = compute_overall_pass();

    /* Immediately display PASS (green) or FAIL (red) on WS2812B D4. */
    if (overall_ok) {
        som_ws2812_set_rgb(0U, 24U, 0U, g_clk.sysclk_hz);
    } else {
        som_ws2812_set_rgb(32U, 0U, 0U, g_clk.sysclk_hz);
    }

    while (1) {
        if ((uint32_t)(millis() - last_blink) >= 500UL) {
            last_blink = millis();
            led_phase ^= 1U;
            if (overall_ok) {
                som_ws2812_set_rgb(0U, led_phase ? 28U : 6U, 0U, g_clk.sysclk_hz);
            } else {
                som_ws2812_set_rgb(led_phase ? 36U : 4U, 0U, 0U, g_clk.sysclk_hz);
            }
        }

        if (usb_cdc_is_configured()) {
            if (!banner_sent) {
                delay_ms(150U);
                print_full_report();
                banner_sent = 1U;
            }

            uint8_t ch = 0U;
            if (usb_cdc_getc(&ch) == 1U) {
                switch (ch) {
                case 'r':
                case 'R':
                    print_full_report();
                    break;
                case 't':
                case 'T':
                    run_all_tests();
                    overall_ok = compute_overall_pass();
                    print_full_report();
                    break;
                case 'w':
                case 'W':
                    som_ws2812_rgb_sweep(g_clk.sysclk_hz);
                    usb_cdc_puts("WS2812B R->G->B sweep complete\r\n");
                    break;
                case 'm':
                case 'M':
                    clock_set_mco1((uint8_t)(!g_clk.mco1_enabled), (clock_status_t *)&g_clk);
                    usb_cdc_puts(g_clk.mco1_enabled ? "MCO1 ON (4 MHz on PA8)\r\n" : "MCO1 OFF\r\n");
                    break;
                case 'h':
                case 'H':
                case '?':
                    print_help();
                    break;
                default:
                    break;
                }
            }
        } else {
            banner_sent = 0U;
        }
    }
}
