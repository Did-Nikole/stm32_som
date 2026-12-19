/**
 * @file usb_cdc.h
 * @brief Bare-metal STM32F407 USB OTG_FS Full-Speed CDC ACM serial driver.
 *
 * Uses PA11 (DM) and PA12 (DP) on J2 USB-C with NOVBUSSENS enabled because
 * PA9 is routed to J1 on stm32_som rather than tied to VBUS.
 */

#ifndef USB_CDC_H
#define USB_CDC_H

#include <stddef.h>
#include <stdint.h>

/**
 * @brief Initialize USB OTG_FS peripheral in Device mode as a CDC ACM port.
 *
 * Requires an active 48 MHz PLL48CLK (from 16 MHz HSE crystal).
 */
void usb_cdc_init(void);

/**
 * @brief Check whether the USB host has configured the CDC device.
 * @return 1 if enumerated and configured, 0 otherwise.
 */
uint8_t usb_cdc_is_configured(void);

/**
 * @brief Check whether a host serial terminal has asserted DTR.
 * @return 1 if DTR is high, 0 otherwise.
 */
uint8_t usb_cdc_is_dtr_active(void);

/**
 * @brief Queue raw bytes for transmission over USB CDC bulk IN endpoint.
 *
 * Blocks briefly if the 2 KB TX ring buffer is full and the host is connected,
 * preventing dropped report lines during long telemetry dumps.
 *
 * @param data Pointer to byte buffer.
 * @param len  Number of bytes to send.
 */
void usb_cdc_write(const uint8_t *data, size_t len);

/**
 * @brief Transmit a NUL-terminated ASCII string over USB CDC.
 * @param str NUL-terminated string.
 */
void usb_cdc_puts(const char *str);

/**
 * @brief Read one received byte from the USB CDC RX ring buffer.
 *
 * @param out_byte Pointer to receive the byte if available.
 * @return 1 if a byte was read, 0 if RX buffer is empty.
 */
uint8_t usb_cdc_getc(uint8_t *out_byte);

#endif /* USB_CDC_H */
