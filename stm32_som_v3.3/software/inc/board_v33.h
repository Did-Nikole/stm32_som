/**
 * @file board_v33.h
 * @brief Hardware pinout and clock constants for stm32_som_v3.3.
 */

#ifndef BOARD_V33_H
#define BOARD_V33_H

#include "stm32f407_regs.h"

/** @brief External crystal frequency (Y1 = ECS-160-12-33-AGN-TR, 16 MHz). */
#define BOARD_HSE_HZ        16000000UL
/** @brief Target SYSCLK frequency (168 MHz via PLLM=8, PLLN=168, PLLP=2). */
#define BOARD_SYSCLK_HZ     168000000UL
/** @brief APB1 peripheral clock (42 MHz; TIM6 clock = 84 MHz). */
#define BOARD_APB1_HZ       42000000UL
/** @brief APB2 peripheral clock (84 MHz). */
#define BOARD_APB2_HZ       84000000UL
/** @brief SDIO / USB 48 MHz PLL48CLK (336 MHz / PLLQ=7). */
#define BOARD_PLL48_HZ      48000000UL

/** @brief Status LED D3 on PB2 (active high via R9 = 420 ohm to GND). */
#define STATUS_LED_PORT     GPIOB
#define STATUS_LED_PIN_NUM  2U
#define STATUS_LED_MASK     (1UL << STATUS_LED_PIN_NUM)

/** @brief Dedicated I2C1 EEPROM bus on PB6 (SCL) and PB7 (SDA), AF4. */
#define EEPROM_I2C_PORT     GPIOB
#define EEPROM_SCL_PIN      6U
#define EEPROM_SDA_PIN      7U
#define EEPROM_I2C_AF       4U

/** @brief Mechanical microSD Card-Detect on PC7 (active low, R4=47k pull-up). */
#define SD_CD_PORT          GPIOC
#define SD_CD_PIN_NUM       7U
#define SD_CD_MASK          (1UL << SD_CD_PIN_NUM)

/** @brief 4-bit SDIO lines on PC8..PC12 and PD2 (AF12). */
#define SDIO_AF             12U

#endif /* BOARD_V33_H */
