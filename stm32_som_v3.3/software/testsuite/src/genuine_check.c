/**
 * @file genuine_check.c
 * @brief Comprehensive STM32F407ZET6 genuine-silicon verification routines.
 */

#include "genuine_check.h"
#include "stm32f407_regs.h"

extern uint32_t _sram1_free_start;
extern uint32_t _sram1_free_end;
extern const uint32_t g_isr_vector[];

volatile som_genuine_report_t g_som_report;

/** @brief Sector 7 base address (top 128 KB of 512 KB STM32F407ZET6 Flash). */
#define FLASH_SECTOR7_BASE  0x08060000UL
#define FLASH_SECTOR7_TOP   0x0807FFF0UL
#define FLASH_SECTOR7_NUM   7UL

/** @brief SRAM2 and CCM RAM region boundaries. */
#define SRAM2_BASE_ADDR     0x2001C000UL
#define SRAM2_SIZE_BYTES    (16UL * 1024UL)
#define CCM_BASE_ADDR       0x10000000UL
#define CCM_SIZE_BYTES      (64UL * 1024UL)

/**
 * @brief Execute a hardware single-precision FPU verification sequence.
 *
 * Uses inline ARMv7E-M vsqrt.f32 and vmul.f32 instructions to prove real
 * FPU silicon is present and enabled (catches Cortex-M3 clones).
 *
 * @return 1 if hardware FPU calculation matches IEEE-754 single precision.
 */
static uint8_t test_hardware_fpu(void)
{
    volatile float in_val = 2.0f;
    float root = 0.0f;
    float prod = 0.0f;

    __asm__ volatile("vsqrt.f32 %0, %1" : "=t"(root) : "t"(in_val));
    __asm__ volatile("vmul.f32 %0, %1, %1" : "=t"(prod) : "t"(root));

    float diff = prod - 2.0f;
    if (diff < 0.0f) {
        diff = -diff;
    }
    return (diff < 0.0001f) ? 1U : 0U;
}

/**
 * @brief Read one averaged 12-bit conversion from an internal ADC1 channel.
 *
 * @param channel ADC1 channel number (16 = Temp, 17 = VREFINT).
 * @return 16-sample averaged raw 12-bit ADC value.
 */
static uint16_t adc1_read_channel_avg(uint32_t channel)
{
    uint32_t sum = 0U;
    uint32_t i;

    /* Set maximum 480-cycle sample time for internal high-impedance channels. */
    ADC1->SMPR1 |= (7UL << ((16U - 10U) * 3U)) | (7UL << ((17U - 10U) * 3U));
    ADC1->SQR1 = 0U;
    ADC1->SQR3 = (channel & 0x1FU);

    for (i = 0U; i < 16U; i++) {
        uint32_t timeout = 200000UL;
        ADC1->SR &= ~ADC_SR_EOC;
        ADC1->CR2 |= ADC_CR2_SWSTART;
        while (((ADC1->SR & ADC_SR_EOC) == 0U) && (timeout > 0U)) {
            timeout--;
        }
        sum += (ADC1->DR & 0xFFFU);
    }

    return (uint16_t)(sum >> 4);
}

/**
 * @brief Run Flash-resident benchmark loop to fingerprint ART Accelerator.
 *
 * Marked noinline so instructions execute strictly from Flash (or RAM in RAM
 * builds) with minimal register-only overhead.
 *
 * @return Deterministic accumulator value (prevents dead-code elimination).
 */
__attribute__((noinline, noipa))
static uint32_t art_benchmark_loop(void)
{
    uint32_t acc = 0x12345678UL;
    uint32_t i;

    __asm__ volatile("" : "+r"(acc) :: "memory");
    for (i = 0U; i < 1024U; i++) {
        acc ^= (i * 0x9E3779B9UL);
        acc = (acc << 5) | (acc >> 27);
        acc += 0xA5A55A5AUL;
        acc ^= (acc >> 13);
        acc += i;
    }
    __asm__ volatile("" : "+r"(acc) :: "memory");
    return acc;
}

/**
 * @brief Measure ART Accelerator ON vs OFF cycle ratio at 5 wait states.
 *
 * Genuine ST STM32F407 Flash runs at 5 WS @ 168 MHz, so disabling ICEN+PRFTEN
 * causes a large slowdown (>= 1.4x, typically 2.5x-4.5x). GD32F407 shadows
 * Flash into 0-WS SRAM, producing a ratio near 1.0x.
 *
 * @param out Pointer to report structure to populate ART timing fields.
 */
static void test_art_fingerprint(som_genuine_report_t *out)
{
    volatile uint32_t sink;
    uint32_t saved_acr = FLASH->ACR;
    uint32_t t0;

    if (out->running_from_flash == 0U) {
        out->art_on_cycles      = 0U;
        out->art_off_cycles     = 0U;
        out->art_fingerprint_ok = 1U; /* Not applicable in RAM-only mode. */
        return;
    }

    /* Ensure DWT cycle counter is enabled even without an attached debugger. */
    COREDEBUG_DEMCR |= DEMCR_TRCENA;
    DWT_CTRL |= DWT_CTRL_CYCCNTENA;

    /* Warm up and measure with ART ON (PRFTEN + ICEN + DCEN). */
    FLASH->ACR = FLASH_ACR_LATENCY_5WS | FLASH_ACR_PRFTEN |
                 FLASH_ACR_ICEN | FLASH_ACR_DCEN;
    __asm__ volatile("dsb\nisb\n");
    sink = art_benchmark_loop();
    (void)sink;

    t0 = DWT_CYCCNT;
    sink = art_benchmark_loop();
    out->art_on_cycles = DWT_CYCCNT - t0;
    (void)sink;

    /* Flush caches and measure with ART OFF (5 WS pure Flash fetch). */
    FLASH->ACR = FLASH_ACR_LATENCY_5WS;
    FLASH->ACR = FLASH_ACR_LATENCY_5WS | FLASH_ACR_ICRST | FLASH_ACR_DCRST;
    FLASH->ACR = FLASH_ACR_LATENCY_5WS;
    __asm__ volatile("dsb\nisb\n");

    t0 = DWT_CYCCNT;
    sink = art_benchmark_loop();
    out->art_off_cycles = DWT_CYCCNT - t0;
    (void)sink;

    /* Restore ART Accelerator immediately. */
    FLASH->ACR = saved_acr;
    __asm__ volatile("dsb\nisb\n");

    /* Genuine ST Flash with ART OFF is significantly slower than ART ON. */
    out->art_fingerprint_ok =
        ((out->art_on_cycles > 0U) &&
         ((out->art_off_cycles * 10UL) >= (out->art_on_cycles * 14UL))) ? 1U : 0U;
}

/**
 * @brief Deterministic address-seeded 32-bit pattern generator.
 *
 * @param addr Memory address.
 * @param salt Region-unique salt to catch cross-region aliasing.
 * @return Unique 32-bit test pattern.
 */
static inline uint32_t ram_pattern(uint32_t addr, uint32_t salt)
{
    uint32_t v = addr ^ salt;
    v ^= (v << 13);
    v ^= (v >> 17);
    v ^= (v << 5);
    return v;
}

uint8_t genuine_test_ram_192k(som_genuine_report_t *out)
{
    volatile uint32_t *sram1_start = &_sram1_free_start;
    volatile uint32_t *sram1_end   = &_sram1_free_end;
    volatile uint32_t *sram2       = (volatile uint32_t *)SRAM2_BASE_ADDR;
    volatile uint32_t *ccm         = (volatile uint32_t *)CCM_BASE_ADDR;
    uint32_t sram1_words = (sram1_end > sram1_start)
                         ? (uint32_t)(sram1_end - sram1_start)
                         : 0U;
    uint32_t sram2_words = SRAM2_SIZE_BYTES / 4U;
    uint32_t ccm_words   = CCM_SIZE_BYTES / 4U;
    uint32_t i;
    uint8_t ok = 1U;

    /* Pass 1: write distinct salted patterns to ALL THREE regions simultaneously. */
    for (i = 0U; i < sram1_words; i++) {
        sram1_start[i] = ram_pattern((uint32_t)&sram1_start[i], 0x1111A5A5UL);
    }
    for (i = 0U; i < sram2_words; i++) {
        sram2[i] = ram_pattern((uint32_t)&sram2[i], 0x22225A5AUL);
    }
    for (i = 0U; i < ccm_words; i++) {
        ccm[i] = ram_pattern((uint32_t)&ccm[i], 0x3333C3C3UL);
    }

    /* Pass 2: verify all three regions (catches both bit errors & aliasing). */
    for (i = 0U; i < sram1_words; i++) {
        if (sram1_start[i] != ram_pattern((uint32_t)&sram1_start[i], 0x1111A5A5UL)) {
            ok = 0U;
            break;
        }
    }
    if (ok != 0U) {
        for (i = 0U; i < sram2_words; i++) {
            if (sram2[i] != ram_pattern((uint32_t)&sram2[i], 0x22225A5AUL)) {
                ok = 0U;
                break;
            }
        }
    }
    if (ok != 0U) {
        for (i = 0U; i < ccm_words; i++) {
            if (ccm[i] != ram_pattern((uint32_t)&ccm[i], 0x3333C3C3UL)) {
                ok = 0U;
                break;
            }
        }
    }

    /* Pass 3: inverted pattern spot-check on boundaries to catch stuck bits. */
    if ((ok != 0U) && (sram1_words > 0U)) {
        sram1_start[0] = 0x55AA55AAUL;
        sram2[0]       = 0xAA55AA55UL;
        ccm[0]         = 0x33CC33CCUL;
        if ((sram1_start[0] != 0x55AA55AAUL) ||
            (sram2[0] != 0xAA55AA55UL) ||
            (ccm[0] != 0x33CC33CCUL)) {
            ok = 0U;
        }
    }

    out->sram1_tested_bytes = sram1_words * 4U;
    out->sram2_tested_bytes = SRAM2_SIZE_BYTES;
    out->ccm_tested_bytes   = CCM_SIZE_BYTES;
    out->ram_192k_ok        = ok;
    return ok;
}

/**
 * @brief Wait for internal Flash controller BSY bit to clear.
 *
 * @return 1 if Flash completed without errors, 0 on error or timeout.
 */
static uint8_t flash_wait_ready(void)
{
    uint32_t timeout = 50000000UL;
    while (((FLASH->SR & FLASH_SR_BSY) != 0U) && (timeout > 0U)) {
        timeout--;
    }
    if ((timeout == 0U) || ((FLASH->SR & FLASH_SR_ERR_MASK) != 0U)) {
        return 0U;
    }
    return 1U;
}

uint8_t genuine_test_flash_512k(som_genuine_report_t *out)
{
    const uint32_t pat_lo[4] = {
        0x5A3C0001UL, 0xA5C30002UL, 0xF4075120UL, 0xCAFEBEEFUL
    };
    const uint32_t pat_hi[4] = {
        0xDEAD5120UL, 0x1234F407UL, 0x87654321UL, 0x55AA33CCUL
    };
    uint32_t vec0_before = *(__IO uint32_t *)0x08000000UL;
    uint32_t vec1_before = *(__IO uint32_t *)0x08000004UL;
    uint32_t i;
    uint8_t ok = 1U;

    out->flash_512k_tested = 1U;
    out->flash_512k_ok     = 0U;

    /* Unlock Flash control register. */
    if ((FLASH->CR & FLASH_CR_LOCK) != 0U) {
        FLASH->KEYR = FLASH_KEY1;
        FLASH->KEYR = FLASH_KEY2;
    }
    if ((FLASH->CR & FLASH_CR_LOCK) != 0U) {
        return 0U;
    }

    /* Clear any sticky error flags. */
    FLASH->SR = FLASH_SR_EOP | FLASH_SR_ERR_MASK;

    /* Erase Sector 7 (0x08060000..0x0807FFFF, 128 KB). */
    if (flash_wait_ready() == 0U) {
        FLASH->CR |= FLASH_CR_LOCK;
        return 0U;
    }
    FLASH->CR = FLASH_CR_SER | (FLASH_SECTOR7_NUM << FLASH_CR_SNB_SHIFT) |
                FLASH_CR_PSIZE_32;
    FLASH->CR |= FLASH_CR_STRT;

    if (flash_wait_ready() == 0U) {
        ok = 0U;
    }
    FLASH->CR &= ~(FLASH_CR_SER | (0xFUL << FLASH_CR_SNB_SHIFT));

    /* Verify erased state (0xFFFFFFFF) at both start and end of Sector 7. */
    if (ok != 0U) {
        for (i = 0U; i < 4U; i++) {
            if ((*(__IO uint32_t *)(FLASH_SECTOR7_BASE + (i * 4U)) != 0xFFFFFFFFUL) ||
                (*(__IO uint32_t *)(FLASH_SECTOR7_TOP + (i * 4U)) != 0xFFFFFFFFUL)) {
                ok = 0U;
            }
        }
    }

    /* Program 32-bit words at 0x08060000 and 0x0807FFF0 (top of 512 KB). */
    if (ok != 0U) {
        FLASH->CR = FLASH_CR_PG | FLASH_CR_PSIZE_32;
        for (i = 0U; i < 4U; i++) {
            *(__IO uint32_t *)(FLASH_SECTOR7_BASE + (i * 4U)) = pat_lo[i];
            if (flash_wait_ready() == 0U) {
                ok = 0U;
                break;
            }
        }
        for (i = 0U; (ok != 0U) && (i < 4U); i++) {
            *(__IO uint32_t *)(FLASH_SECTOR7_TOP + (i * 4U)) = pat_hi[i];
            if (flash_wait_ready() == 0U) {
                ok = 0U;
                break;
            }
        }
        FLASH->CR &= ~FLASH_CR_PG;
    }

    /* Re-lock Flash and flush data cache before verifying readback. */
    FLASH->CR |= FLASH_CR_LOCK;
    FLASH->ACR &= ~FLASH_ACR_DCEN;
    FLASH->ACR |= FLASH_ACR_DCRST;
    FLASH->ACR &= ~FLASH_ACR_DCRST;
    FLASH->ACR |= FLASH_ACR_DCEN;
    __asm__ volatile("dsb\nisb\n");

    if (ok != 0U) {
        for (i = 0U; i < 4U; i++) {
            if ((*(__IO uint32_t *)(FLASH_SECTOR7_BASE + (i * 4U)) != pat_lo[i]) ||
                (*(__IO uint32_t *)(FLASH_SECTOR7_TOP + (i * 4U)) != pat_hi[i])) {
                ok = 0U;
            }
        }
    }

    /* Confirm Sector 0 vector table was NOT corrupted (anti-aliasing proof). */
    if ((*(__IO uint32_t *)0x08000000UL != vec0_before) ||
        (*(__IO uint32_t *)0x08000004UL != vec1_before)) {
        ok = 0U;
    }

    out->flash_512k_ok = ok;
    return ok;
}

const char *genuine_rev_name(uint16_t rev_id)
{
#ifdef TARGET_F429ZGT6
    switch (rev_id) {
        case 0x1000U: return "Rev A";
        case 0x1003U: return "Rev Y";
        case 0x1007U: return "Rev 1";
        case 0x2001U: return "Rev 3";
        case 0x2003U: return "Rev 5/B";
        default:      return "Unknown";
    }
#else
    switch (rev_id) {
        case 0x1000U: return "Rev A";
        case 0x1001U: return "Rev Z";
        case 0x1003U: return "Rev 1";
        case 0x1007U: return "Rev 2";
        case 0x100FU: return "Rev Y";
        case 0x101FU: return "Rev 3/4/5";
        default:      return "Unknown";
    }
#endif
}

void genuine_run_all_checks(const clock_status_t *clk, som_genuine_report_t *out)
{
    uint32_t i;
    uint8_t passed = 0U;
    uint8_t total  = 0U;

    out->magic              = 0x534F4D34UL;
    out->run_count         += 1U;
    out->running_from_flash = (((uint32_t)g_isr_vector & 0xFF000000UL) == 0x08000000UL)
                            ? 1U : 0U;

    /* 1. Core CPUID & Hardware FPU */
    out->cpuid    = SCB->CPUID;
    out->mvfr0    = FPU_MVFR0;
    out->mvfr1    = FPU_MVFR1;
    out->cpuid_ok = (out->cpuid == 0x410FC241UL) ? 1U : 0U;
    out->fpu_ok   = ((out->mvfr0 == 0x10110021UL) &&
                     (out->mvfr1 == 0x11000011UL) &&
                     (test_hardware_fpu() != 0U)) ? 1U : 0U;

    /* 2. ST Silicon ID, Flash Size Register, 96-bit UID & System ROM */
    out->idcode        = DBGMCU_IDCODE;
    out->dev_id        = (uint16_t)(out->idcode & 0x0FFFUL);
    out->rev_id        = (uint16_t)(out->idcode >> 16);
    out->flash_size_kb = STM32_FLASHSIZE_REG;
#ifdef TARGET_F429ZGT6
    out->dev_id_ok     = (out->dev_id == 0x0419U) ? 1U : 0U;
    out->flash_reg_ok  = (out->flash_size_kb == 1024U) ? 1U : 0U;
#else
    out->dev_id_ok     = (out->dev_id == 0x0413U) ? 1U : 0U;
    out->flash_reg_ok  = (out->flash_size_kb == 512U) ? 1U : 0U;
#endif

    out->uid[0] = *(__IO uint32_t *)(STM32_UID_ADDR + 0U);
    out->uid[1] = *(__IO uint32_t *)(STM32_UID_ADDR + 4U);
    out->uid[2] = *(__IO uint32_t *)(STM32_UID_ADDR + 8U);
    out->uid_ok = (((out->uid[0] | out->uid[1] | out->uid[2]) != 0U) &&
                   ((out->uid[0] & out->uid[1] & out->uid[2]) != 0xFFFFFFFFUL))
                ? 1U : 0U;

    out->boot_rom_sp  = *(__IO uint32_t *)(STM32_SYS_MEM_BASE + 0U);
    out->boot_rom_pc  = *(__IO uint32_t *)(STM32_SYS_MEM_BASE + 4U);
#ifdef TARGET_F429ZGT6
    out->boot_rom_ver = *(__IO uint8_t *)0x1FFF76DEUL;
    out->boot_rom_ok  = ((out->boot_rom_sp >= 0x20000000UL) &&
                         (out->boot_rom_sp <= 0x20030000UL) &&
                         (out->boot_rom_pc >= 0x1FFF0001UL) &&
                         (out->boot_rom_pc <= 0x1FFF7800UL) &&
                         (out->boot_rom_ver != 0x00U) &&
                         (out->boot_rom_ver != 0xFFU)) ? 1U : 0U;
#else
    out->boot_rom_ver = STM32_BOOT_VER_REG;
    out->boot_rom_ok  = ((out->boot_rom_sp >= 0x20000000UL) &&
                         (out->boot_rom_sp <= 0x20020000UL) &&
                         (out->boot_rom_pc >= 0x1FFF0001UL) &&
                         (out->boot_rom_pc <= 0x1FFF7800UL) &&
                         (out->boot_rom_ver != 0x00U) &&
                         (out->boot_rom_ver != 0xFFU)) ? 1U : 0U;
#endif

    /* 3. ST Factory ADC Calibration + Live VDDA & Die Temperature */
    out->vrefint_cal = STM32_VREFINT_CAL;
    out->ts_cal1     = STM32_TS_CAL1;
    out->ts_cal2     = STM32_TS_CAL2;

    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
    (void)RCC->APB2ENR;
    ADC_COMMON->CCR = ADC_CCR_ADCPRE_DIV4 | ADC_CCR_TSVREFE;
    ADC1->CR1 = 0U;
    ADC1->CR2 = ADC_CR2_ADON;
    delay_ms(2U);

    out->vrefint_raw = adc1_read_channel_avg(17U);
    out->temp_raw    = adc1_read_channel_avg(16U);
    ADC1->CR2 = 0U;

    if ((out->vrefint_raw > 0U) && (out->vrefint_cal > 1000U) &&
        (out->vrefint_cal < 2200U) && (out->ts_cal2 > out->ts_cal1) &&
        (out->ts_cal2 < 0xFFFU)) {
        out->vdda_mv = (3300UL * (uint32_t)out->vrefint_cal) / (uint32_t)out->vrefint_raw;
        /* Normalize raw temp reading to 3.3V reference before interpolating. */
        int32_t temp_norm = (int32_t)(((uint32_t)out->temp_raw * out->vdda_mv) / 3300UL);
        int32_t num = (temp_norm - (int32_t)out->ts_cal1) * 800; /* (110-30)*10 */
        int32_t den = (int32_t)out->ts_cal2 - (int32_t)out->ts_cal1;
        out->temp_c_x10 = 300 + (num / den);
        out->adc_cal_ok = ((out->vdda_mv >= 3000UL) && (out->vdda_mv <= 3600UL) &&
                           (out->temp_c_x10 >= 0) && (out->temp_c_x10 <= 900))
                        ? 1U : 0U;
    } else {
        out->vdda_mv    = 0U;
        out->temp_c_x10 = 0;
        out->adc_cal_ok = 0U;
    }

    /* 4. Full 192 KB SRAM1 + SRAM2 + CCM RAM Anti-Aliasing Check */
    (void)genuine_test_ram_192k(out);

    /* 5a. Hardware TRNG (requires 48 MHz PLL48CLK) */
    out->rng_ok     = 0U;
    out->rng_sample = 0U;
    if (clk->usb_clock_ok != 0U) {
        RCC->AHB2ENR |= RCC_AHB2ENR_RNGEN;
        (void)RCC->AHB2ENR;
        RNG->CR = RNG_CR_RNGEN;
        uint32_t prev = 0U;
        uint32_t diff_count = 0U;
        uint8_t err = 0U;
        for (i = 0U; i < 16U; i++) {
            uint32_t timeout = 200000UL;
            while (((RNG->SR & RNG_SR_DRDY) == 0U) && (timeout > 0U)) {
                timeout--;
            }
            if ((timeout == 0U) || ((RNG->SR & (RNG_SR_CECS | RNG_SR_SECS)) != 0U)) {
                err = 1U;
                break;
            }
            uint32_t val = RNG->DR;
            if ((i > 0U) && (val != prev)) {
                diff_count++;
            }
            prev = val;
            out->rng_sample = val;
        }
        RNG->CR = 0U;
        RCC->AHB2ENR &= ~RCC_AHB2ENR_RNGEN;
        out->rng_ok = ((err == 0U) && (diff_count >= 12U)) ? 1U : 0U;
    }

    /* 5b. Ethernet MAC presence (F407-exclusive vs F405) */
    RCC->AHB1ENR |= RCC_AHB1ENR_ETHMACEN;
    (void)RCC->AHB1ENR;
    out->eth_maca0hr = ETH_MACA0HR;
    out->eth_ok      = ((out->eth_maca0hr & 0xFFFFUL) == 0xFFFFUL) ? 1U : 0U;
    RCC->AHB1ENR &= ~RCC_AHB1ENR_ETHMACEN;

    /* 5c. DCMI presence (F407-exclusive vs F405) */
    RCC->AHB2ENR |= RCC_AHB2ENR_DCMIEN;
    (void)RCC->AHB2ENR;
    DCMI_IER = 0x1FUL;
    out->dcmi_ok = ((DCMI_IER & 0x1FUL) == 0x1FUL) ? 1U : 0U;
    DCMI_IER = 0U;
    RCC->AHB2ENR &= ~RCC_AHB2ENR_DCMIEN;

    /* 5d. FSMC Bank 1 presence (100/144-pin F407ZET6) */
    RCC->AHB3ENR |= RCC_AHB3ENR_FSMCEN;
    (void)RCC->AHB3ENR;
    out->fsmc_bcr1 = FSMC_BCR1;
    out->fsmc_ok   = ((out->fsmc_bcr1 & 0xFFFFUL) == 0x30DBUL) ? 1U : 0U;
    RCC->AHB3ENR &= ~RCC_AHB3ENR_FSMCEN;

    /* 5e. 144-pin GPIO Ports F & G register check (safe pull-up bit probe) */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOFEN | RCC_AHB1ENR_GPIOGEN;
    (void)RCC->AHB1ENR;
    uint32_t saved_pf = GPIOF->PUPDR;
    uint32_t saved_pg = GPIOG->PUPDR;
    GPIOF->PUPDR = (saved_pf & ~3UL) | 1UL;
    GPIOG->PUPDR = (saved_pg & ~3UL) | 2UL;
    out->gpio_fg_ok = (((GPIOF->PUPDR & 3UL) == 1UL) &&
                       ((GPIOG->PUPDR & 3UL) == 2UL)) ? 1U : 0U;
    GPIOF->PUPDR = saved_pf;
    GPIOG->PUPDR = saved_pg;

    /* 6. ART Accelerator Flash wait-state fingerprint (ST vs GD32) */
    test_art_fingerprint(out);

    /* 7. Non-destructive Flash 512 KB anti-mirror check */
    out->flash_no_alias_ok =
        ((*(__IO uint32_t *)FLASH_SECTOR7_BASE != *(__IO uint32_t *)0x08000000UL) ||
         (*(__IO uint32_t *)(FLASH_SECTOR7_BASE + 4U) != *(__IO uint32_t *)0x08000004UL))
        ? 1U : 0U;

    /* Tally scorecard */
    const uint8_t flags[] = {
        clk->hse_ok,
        clk->pll_ok,
        out->cpuid_ok,
        out->fpu_ok,
        out->dev_id_ok,
        out->flash_reg_ok,
        out->uid_ok,
        out->boot_rom_ok,
        out->adc_cal_ok,
        out->ram_192k_ok,
        out->rng_ok,
        out->eth_ok,
        out->dcmi_ok,
        out->fsmc_ok,
        out->gpio_fg_ok,
        out->art_fingerprint_ok,
        out->flash_no_alias_ok
    };
    total = (uint8_t)(sizeof(flags) / sizeof(flags[0]));
    for (i = 0U; i < total; i++) {
        if (flags[i] != 0U) {
            passed++;
        }
    }
    out->passed_checks = passed;
    out->total_checks  = total;
}
