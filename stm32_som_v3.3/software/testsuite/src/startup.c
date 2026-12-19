/**
 * @file startup.c
 * @brief Minimal Cortex-M4 startup, vector table, and millisecond SysTick.
 *
 * Supports both Flash (0x08000000) and RAM-only (0x20000000) builds by setting
 * SCB->VTOR to the linked vector table base during Reset_Handler.
 */

#include <stdint.h>
#include "stm32f407_regs.h"

extern uint32_t _estack;
extern uint32_t _sidata;
extern uint32_t _sdata;
extern uint32_t _edata;
extern uint32_t _sbss;
extern uint32_t _ebss;

extern int main(void);

/** @brief Global monotonic 1 ms system tick counter. */
static volatile uint32_t g_systick_ms = 0U;

/** @brief Forward declarations of core and peripheral handlers. */
void Reset_Handler(void);
void Default_Handler(void);
void SysTick_Handler(void);
void OTG_FS_IRQHandler(void) __attribute__((weak, alias("Default_Handler")));

/**
 * @brief Default unexpected interrupt trap.
 *
 * Spins forever so a debugger attached to J4 SWD can inspect the fault state.
 */
void Default_Handler(void)
{
    while (1) {
        __asm__ volatile("nop");
    }
}

/**
 * @brief SysTick 1 ms interrupt handler.
 */
void SysTick_Handler(void)
{
    g_systick_ms++;
}

/**
 * @brief Return elapsed milliseconds since SysTick initialization.
 * @return Monotonic millisecond counter.
 */
uint32_t millis(void)
{
    return g_systick_ms;
}

/**
 * @brief Busy-wait delay using the 1 ms SysTick counter.
 * @param ms Duration in milliseconds.
 */
void delay_ms(uint32_t ms)
{
    uint32_t start = g_systick_ms;
    while ((uint32_t)(g_systick_ms - start) < ms) {
        __asm__ volatile("nop");
    }
}

/**
 * @brief Configure SysTick for a 1 kHz (1 ms) interrupt rate.
 * @param sysclk_hz Active CPU clock frequency in Hz.
 */
void systick_init(uint32_t sysclk_hz)
{
    SYSTICK->CTRL = 0U;
    SYSTICK->LOAD = (sysclk_hz / 1000U) - 1U;
    SYSTICK->VAL  = 0U;
    SYSTICK->CTRL = (1UL << 2) | (1UL << 1) | (1UL << 0);
}

/**
 * @brief STM32F407ZET6 interrupt vector table (16 core + 82 IRQ slots).
 */
__attribute__((section(".isr_vector"), used))
const uint32_t g_isr_vector[16 + 82] = {
    [0]  = (uint32_t)&_estack,
    [1]  = (uint32_t)Reset_Handler,
    [2]  = (uint32_t)Default_Handler, /* NMI */
    [3]  = (uint32_t)Default_Handler, /* HardFault */
    [4]  = (uint32_t)Default_Handler, /* MemManage */
    [5]  = (uint32_t)Default_Handler, /* BusFault */
    [6]  = (uint32_t)Default_Handler, /* UsageFault */
    [11] = (uint32_t)Default_Handler, /* SVCall */
    [14] = (uint32_t)Default_Handler, /* PendSV */
    [15] = (uint32_t)SysTick_Handler,
    [16 + OTG_FS_IRQn] = (uint32_t)OTG_FS_IRQHandler,
};

/**
 * @brief Reset entry point: initializes VTOR, FPU, .data, .bss, and calls main.
 */
void Reset_Handler(void)
{
    /* Point VTOR to this image's vector table (handles both Flash and RAM). */
    SCB->VTOR = (uint32_t)g_isr_vector;

    /* Enable CP10 and CP11 full access for Cortex-M4 hardware FPU. */
    SCB->CPACR |= (0xFUL << 20);
    __asm__ volatile("dsb\nisb\n");

    /* Copy initialized .data from LMA to VMA (no-op when LMA == VMA in RAM). */
    uint32_t *src = &_sidata;
    uint32_t *dst = &_sdata;
    if (src != dst) {
        while (dst < &_edata) {
            *dst++ = *src++;
        }
    }

    /* Zero-initialize .bss. */
    dst = &_sbss;
    while (dst < &_ebss) {
        *dst++ = 0U;
    }

    /* Enable DWT cycle counter for timing and ART-accelerator fingerprinting. */
    COREDEBUG_DEMCR |= DEMCR_TRCENA;
    DWT_CYCCNT = 0U;
    DWT_CTRL |= DWT_CTRL_CYCCNTENA;

    (void)main();

    while (1) {
        __asm__ volatile("nop");
    }
}
