/**
 * @file clock.h
 * @brief Compatibility shim mapping v3.3 driver SysTick helpers to testsuite clock_test.
 */

#ifndef CLOCK_H
#define CLOCK_H

#include <stdint.h>
#include "clock_test.h"

static inline uint32_t systick_get_ms(void)
{
    return millis();
}

static inline void systick_delay_ms(uint32_t ms)
{
    delay_ms(ms);
}

#endif /* CLOCK_H */
