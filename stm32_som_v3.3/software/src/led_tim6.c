/**
 * @file led_tim6.c
 * @brief Non-blocking TIM6 (150 ms) Status LED controller on PB2 executed from SRAM.
 */

#include "led_tim6.h"
#include "board_v33.h"

static volatile LedState_t g_led_state = LED_STATE_OFF;
static volatile uint8_t    g_panic_blink_count = 0U;

void led_tim6_init(void)
{
    /* Enable GPIOB and configure PB2 as push-pull output, initially LOW. */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    (void)RCC->AHB1ENR;

    STATUS_LED_PORT->BSRR = STATUS_LED_MASK << 16U;
    STATUS_LED_PORT->MODER = (STATUS_LED_PORT->MODER & ~(3UL << (STATUS_LED_PIN_NUM * 2U))) |
                             (1UL << (STATUS_LED_PIN_NUM * 2U));
    STATUS_LED_PORT->OTYPER &= ~STATUS_LED_MASK;
    STATUS_LED_PORT->PUPDR  &= ~(3UL << (STATUS_LED_PIN_NUM * 2U));

    /* Configure TIM6 for 150 ms tick (APB1 timer clk = 84 MHz / 8400 / 1500 = 6.667 Hz). */
    RCC->APB1ENR |= RCC_APB1ENR_TIM6EN;
    (void)RCC->APB1ENR;

    TIM6->CR1  = 0UL;
    TIM6->PSC  = 8399UL;
    TIM6->ARR  = 1499UL;
    TIM6->EGR  = TIM_EGR_UG;
    TIM6->SR   = 0UL;
    TIM6->DIER = TIM_DIER_UIE;

    nvic_set_priority(TIM6_DAC_IRQn, 6U);
    nvic_clear_pending_irq(TIM6_DAC_IRQn);
    nvic_enable_irq(TIM6_DAC_IRQn);

    TIM6->CR1 = TIM_CR1_CEN;
}

void led_tim6_deinit(void)
{
    TIM6->CR1  = 0UL;
    TIM6->DIER = 0UL;
    nvic_disable_irq(TIM6_DAC_IRQn);
    nvic_clear_pending_irq(TIM6_DAC_IRQn);

    RCC->APB1RSTR |= RCC_APB1RSTR_TIM6RST;
    RCC->APB1RSTR &= ~RCC_APB1RSTR_TIM6RST;
    RCC->APB1ENR  &= ~RCC_APB1ENR_TIM6EN;

    STATUS_LED_PORT->BSRR = STATUS_LED_MASK << 16U;
    STATUS_LED_PORT->MODER &= ~(3UL << (STATUS_LED_PIN_NUM * 2U));
}

void led_set_state(LedState_t state)
{
    g_led_state = state;
}

void led_set_panic_code(uint8_t blink_count)
{
    g_panic_blink_count = blink_count;
    g_led_state = LED_STATE_PANIC;
}

/**
 * @brief TIM6 150 ms ISR placed in SRAM (.RamFunc) so Status LED never freezes
 *        during single-bank internal Flash erase or programming operations.
 */
__attribute__((section(".RamFunc")))
void TIM6_DAC_IRQHandler(void)
{
    static uint16_t tick_counter = 0U;

    if ((TIM6->SR & TIM_SR_UIF) != 0UL) {
        TIM6->SR = ~TIM_SR_UIF;
        tick_counter++;

        switch (g_led_state) {
            case LED_STATE_OFF:
                STATUS_LED_PORT->BSRR = STATUS_LED_MASK << 16U;
                tick_counter = 0U;
                break;

            case LED_STATE_PROGRAMMING:
                /* 600 ms ON (4 ticks), 600 ms OFF (4 ticks) = ~0.8 Hz heartbeat. */
                if ((tick_counter % 8U) < 4U) {
                    STATUS_LED_PORT->BSRR = STATUS_LED_MASK;
                } else {
                    STATUS_LED_PORT->BSRR = STATUS_LED_MASK << 16U;
                }
                break;

            case LED_STATE_RECOVERING: {
                /* 150 ms ON, 150 ms OFF, 150 ms ON, 900 ms OFF = 9-tick double-pulse. */
                uint16_t phase = tick_counter % 9U;
                if ((phase == 0U) || (phase == 2U)) {
                    STATUS_LED_PORT->BSRR = STATUS_LED_MASK;
                } else {
                    STATUS_LED_PORT->BSRR = STATUS_LED_MASK << 16U;
                }
                break;
            }

            case LED_STATE_PANIC: {
                uint8_t count = g_panic_blink_count;
                if (count == 0U) {
                    count = 1U;
                }
                uint16_t pulse_ticks = (uint16_t)count * 2U;
                uint16_t total_ticks = pulse_ticks + 10U; /* 1500 ms dark pause */
                uint16_t phase = tick_counter % total_ticks;
                if ((phase < pulse_ticks) && ((phase % 2U) == 0U)) {
                    STATUS_LED_PORT->BSRR = STATUS_LED_MASK;
                } else {
                    STATUS_LED_PORT->BSRR = STATUS_LED_MASK << 16U;
                }
                break;
            }
        }
    }
}
