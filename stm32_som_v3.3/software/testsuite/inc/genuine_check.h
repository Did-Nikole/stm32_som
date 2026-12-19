/**
 * @file genuine_check.h
 * @brief Comprehensive genuine-silicon verification suite for STM32F407ZET6.
 *
 * Tests CPUID, FPU hardware execution, DBGMCU DEV_ID/REV_ID, 96-bit UID,
 * System Memory bootloader signature, ST factory ADC calibration (VDDA and
 * die temperature), full 192 KB SRAM/CCM anti-aliasing, STM32F407-exclusive
 * peripherals (ETH MAC, DCMI, RNG, FSMC, GPIOF/G), ART Accelerator wait-state
 * fingerprinting (catches GD32 clones), and true 512 KB Flash Sector 7 verify.
 */

#ifndef GENUINE_CHECK_H
#define GENUINE_CHECK_H

#include <stdint.h>
#include "clock_test.h"

/** @brief Aggregate telemetry structure readable over USB-C or SWD debugger. */
typedef struct {
    uint32_t magic;                /**< 0x534F4D34 ('SOM4') marker for SWD inspect */
    uint32_t run_count;            /**< Number of POST runs completed */
    uint8_t  running_from_flash;   /**< 1 if linked at 0x08000000, 0 if RAM */

    /* Core & FPU */
    uint32_t cpuid;                /**< SCB->CPUID (expected 0x410FC241) */
    uint32_t mvfr0;                /**< FPU MVFR0 (expected 0x10110021) */
    uint32_t mvfr1;                /**< FPU MVFR1 (expected 0x11000011) */
    uint8_t  cpuid_ok;             /**< 1 if Cortex-M4 r0p1 */
    uint8_t  fpu_ok;               /**< 1 if hardware VSQRT/VMUL passed */

    /* ST Silicon Identity */
    uint32_t idcode;               /**< DBGMCU_IDCODE */
    uint16_t dev_id;               /**< Expected 0x413 */
    uint16_t rev_id;               /**< Silicon revision code */
    uint16_t flash_size_kb;        /**< Reported Flash size in KB (expected 512) */
    uint8_t  boot_rom_ver;         /**< Byte at 0x1FFF77DE */
    uint32_t boot_rom_sp;          /**< Initial SP at 0x1FFF0000 */
    uint32_t boot_rom_pc;          /**< Reset PC at 0x1FFF0004 */
    uint32_t uid[3];               /**< 96-bit Unique Device ID */
    uint8_t  dev_id_ok;            /**< 1 if DEV_ID == 0x413 */
    uint8_t  flash_reg_ok;         /**< 1 if FLASH_SIZE == 512 KB */
    uint8_t  uid_ok;               /**< 1 if UID is non-blank with valid ASCII lot */
    uint8_t  boot_rom_ok;          /**< 1 if ST System Memory ROM signature valid */

    /* ST Factory ADC Calibration + Live Rails */
    uint16_t vrefint_cal;          /**< Factory VREFINT_CAL @ 3.3V */
    uint16_t ts_cal1;              /**< Factory TS_CAL1 @ 30 C */
    uint16_t ts_cal2;              /**< Factory TS_CAL2 @ 110 C */
    uint16_t vrefint_raw;          /**< Live ADC1 Ch17 reading */
    uint16_t temp_raw;             /**< Live ADC1 Ch16 reading */
    uint32_t vdda_mv;              /**< Computed VDDA rail in millivolts */
    int32_t  temp_c_x10;           /**< Computed die temperature in 0.1 deg C */
    uint8_t  adc_cal_ok;           /**< 1 if factory cal values & VDDA/temp valid */

    /* 192 KB RAM & Anti-Aliasing */
    uint32_t sram1_tested_bytes;   /**< Free SRAM1 bytes verified */
    uint32_t sram2_tested_bytes;   /**< SRAM2 bytes verified (16384) */
    uint32_t ccm_tested_bytes;     /**< CCM RAM bytes verified (65536) */
    uint8_t  ram_192k_ok;          /**< 1 if all 3 regions pass w/o aliasing */

    /* STM32F407ZET6-Exclusive Peripherals */
    uint32_t rng_sample;           /**< Sample TRNG word */
    uint32_t eth_maca0hr;          /**< ETH MACA0HR probe value */
    uint32_t fsmc_bcr1;            /**< FSMC BCR1 reset value */
    uint8_t  rng_ok;               /**< 1 if hardware TRNG produces entropy */
    uint8_t  eth_ok;               /**< 1 if Ethernet MAC present (F407 vs F405) */
    uint8_t  dcmi_ok;              /**< 1 if DCMI present (F407 vs F405) */
    uint8_t  fsmc_ok;              /**< 1 if FSMC Bank 1 present (100/144-pin) */
    uint8_t  gpio_fg_ok;           /**< 1 if GPIOF & GPIOG present (144-pin) */

    /* ART Accelerator Flash Timing Fingerprint (ST vs GD32 clone) */
    uint32_t art_on_cycles;        /**< DWT cycles with ART ON (5 WS) */
    uint32_t art_off_cycles;       /**< DWT cycles with ART OFF (5 WS) */
    uint8_t  art_fingerprint_ok;   /**< 1 if ART OFF is >=1.4x slower than ON */

    /* 512 KB Flash Top-Sector Verification */
    uint8_t  flash_no_alias_ok;    /**< 1 if 0x08060000 != 0x08000000 mirror */
    uint8_t  flash_512k_tested;    /**< 1 if Sector 7 write/verify has been run */
    uint8_t  flash_512k_ok;        /**< 1 if Sector 7 write/readback succeeded */

    /* Summary Counts */
    uint8_t  passed_checks;        /**< Number of checks passed */
    uint8_t  total_checks;         /**< Total checks evaluated */
} som_genuine_report_t;

/** @brief Global report instance placed in static BSS for SWD inspection. */
extern volatile som_genuine_report_t g_som_report;

/**
 * @brief Execute all non-destructive genuine-silicon and board checks.
 *
 * @param clk Pointer to active clock status from clock_init_168mhz().
 * @param out Pointer to report structure to populate.
 */
void genuine_run_all_checks(const clock_status_t *clk, som_genuine_report_t *out);

/**
 * @brief Run the standalone 192 KB SRAM1/SRAM2/CCM RAM anti-aliasing test.
 *
 * @param out Pointer to report structure whose RAM fields will be updated.
 * @return 1 on full pass, 0 on mismatch or aliasing.
 */
uint8_t genuine_test_ram_192k(som_genuine_report_t *out);

/**
 * @brief Actively erase, write, and verify Flash Sector 7 (top 128 KB of 512 KB).
 *
 * Proves the chip physically has 512 KB of Flash (STM32F407ZET6) rather than
 * remarked 256 KB silicon (ZCT6) or aliased Flash, without disturbing Sector 0.
 *
 * @param out Pointer to report structure to update flash_512k_* fields.
 * @return 1 if Sector 7 write/readback passed and Sector 0 stayed intact.
 */
uint8_t genuine_test_flash_512k(som_genuine_report_t *out);

/**
 * @brief Decode STM32F407 DBGMCU REV_ID to a human-readable ST revision string.
 *
 * @param rev_id Upper 16 bits of DBGMCU_IDCODE.
 * @return Constant ASCII revision name.
 */
const char *genuine_rev_name(uint16_t rev_id);

#endif /* GENUINE_CHECK_H */
