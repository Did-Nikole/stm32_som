/**
 * @file usb_cdc.c
 * @brief Bare-metal STM32F407 USB OTG_FS Full-Speed CDC ACM virtual COM port.
 */

#include "usb_cdc.h"
#include "clock_test.h"
#include "stm32f407_regs.h"

/* ========================================================================= */
/* USB OTG_FS Bit Definitions                                                */
/* ========================================================================= */

#define GAHBCFG_GINTMSK       (1UL << 0)
#define GUSBCFG_PHYSEL        (1UL << 6)
#define GUSBCFG_TRDT_MASK     (0xFUL << 10)
#define GUSBCFG_TRDT_168MHZ   (6UL << 10)
#define GUSBCFG_FDMOD         (1UL << 30)

#define GRSTCTL_CSRST         (1UL << 0)
#define GRSTCTL_RXFFLSH       (1UL << 4)
#define GRSTCTL_TXFFLSH       (1UL << 5)
#define GRSTCTL_TXFNUM_ALL    (0x10UL << 6)
#define GRSTCTL_AHBIDL        (1UL << 31)

#define GCCFG_PWRDWN          (1UL << 16)
#define GCCFG_NOVBUSSENS      (1UL << 21)

#define GINT_RXFLVL           (1UL << 4)
#define GINT_USBRST           (1UL << 12)
#define GINT_ENUMDNE          (1UL << 13)
#define GINT_IEPINT           (1UL << 18)
#define GINT_OEPINT           (1UL << 19)

#define DCTL_SDIS             (1UL << 1)
#define DCFG_DSPD_FS          (3UL << 0)
#define DCFG_DAD_MASK         (0x7FUL << 4)

#define EPCTL_USBAEP          (1UL << 15)
#define EPCTL_EPTYP_BULK      (2UL << 18)
#define EPCTL_EPTYP_INTR      (3UL << 18)
#define EPCTL_STALL           (1UL << 21)
#define EPCTL_TXFNUM(n)       ((uint32_t)(n) << 22)
#define EPCTL_CNAK            (1UL << 26)
#define EPCTL_SD0PID          (1UL << 28)
#define EPCTL_EPENA           (1UL << 31)

#define EPINT_XFRC            (1UL << 0)
#define EPINT_STUP            (1UL << 3)

#define PKTSTS_OUT_DATA       2U
#define PKTSTS_OUT_DONE       3U
#define PKTSTS_SETUP_DONE     4U
#define PKTSTS_SETUP_DATA     6U

/* ========================================================================= */
/* Ring Buffers & Endpoint State                                             */
/* ========================================================================= */

#define CDC_TX_BUF_SIZE       2048U
#define CDC_RX_BUF_SIZE       256U

static volatile uint8_t  g_tx_buf[CDC_TX_BUF_SIZE];
static volatile uint16_t g_tx_head = 0U;
static volatile uint16_t g_tx_tail = 0U;
static volatile uint8_t  g_ep1_tx_busy = 0U;
static volatile uint8_t  g_ep1_need_zlp = 0U;

static volatile uint8_t  g_rx_buf[CDC_RX_BUF_SIZE];
static volatile uint16_t g_rx_head = 0U;
static volatile uint16_t g_rx_tail = 0U;

static volatile uint8_t  g_usb_configured = 0U;
static volatile uint8_t  g_usb_dtr = 0U;

static uint8_t           g_setup_pkt[8];
static uint8_t           g_ep0_expect_out_data = 0U;
static const uint8_t    *g_ep0_tx_ptr = NULL;
static uint16_t          g_ep0_tx_rem = 0U;
static uint8_t           g_ep0_tx_zlp = 0U;

/** @brief Default CDC line coding: 115200 8N1. */
static uint8_t g_line_coding[7] = {
    0x00U, 0xC2U, 0x01U, 0x00U, /* 115200 baud LE */
    0x00U,                      /* 1 stop bit */
    0x00U,                      /* No parity */
    0x08U                       /* 8 data bits */
};

/* ========================================================================= */
/* USB Standard & CDC ACM Descriptors                                        */
/* ========================================================================= */

static const uint8_t g_dev_desc[18] = {
    18U, 0x01U,       /* bLength, DEVICE */
    0x00U, 0x02U,     /* bcdUSB 2.00 */
    0x02U, 0x02U, 0x00U, /* CDC / ACM / None */
    64U,              /* bMaxPacketSize0 */
    0x83U, 0x04U,     /* idVendor  0x0483 (STMicroelectronics) */
    0x40U, 0x57U,     /* idProduct 0x5740 (Virtual COM Port) */
    0x00U, 0x02U,     /* bcdDevice 2.00 */
    1U, 2U, 3U,       /* iManufacturer, iProduct, iSerialNumber */
    1U                /* bNumConfigurations */
};

static const uint8_t g_cfg_desc[67] = {
    /* Configuration Descriptor (9 bytes) */
    9U, 0x02U, 67U, 0U, 2U, 1U, 0U, 0x80U, 150U,

    /* Interface 0: CDC Communication (9 bytes) */
    9U, 0x04U, 0U, 0U, 1U, 0x02U, 0x02U, 0x01U, 0U,
    /* CDC Header Functional Descriptor (5 bytes) */
    5U, 0x24U, 0x00U, 0x10U, 0x01U,
    /* CDC Call Management Functional Descriptor (5 bytes) */
    5U, 0x24U, 0x01U, 0x00U, 1U,
    /* CDC ACM Functional Descriptor (4 bytes) */
    4U, 0x24U, 0x02U, 0x02U,
    /* CDC Union Functional Descriptor (5 bytes) */
    5U, 0x24U, 0x06U, 0U, 1U,
    /* Endpoint 2 IN (Interrupt, 16 bytes, 16 ms) (7 bytes) */
    7U, 0x05U, 0x82U, 0x03U, 16U, 0U, 16U,

    /* Interface 1: CDC Data (9 bytes) */
    9U, 0x04U, 1U, 0U, 2U, 0x0AU, 0x00U, 0x00U, 0U,
    /* Endpoint 1 OUT (Bulk, 64 bytes) (7 bytes) */
    7U, 0x05U, 0x01U, 0x02U, 64U, 0U, 0U,
    /* Endpoint 1 IN (Bulk, 64 bytes) (7 bytes) */
    7U, 0x05U, 0x81U, 0x02U, 64U, 0U, 0U
};

static const uint8_t g_str_lang[4] = {
    4U, 0x03U, 0x09U, 0x04U
};

static const uint8_t g_str_mfg[] = {
    16U, 0x03U,
    'T', 0U, 'T', 0U, 'L', 0U, '_', 0U, 'C', 0U, 'P', 0U, 'U', 0U
};

static const uint8_t g_str_prod[] = {
    46U, 0x03U,
    'S', 0U, 'T', 0U, 'M', 0U, '3', 0U, '2', 0U, 'F', 0U, '4', 0U, '0', 0U,
    '7', 0U, 'Z', 0U, 'E', 0U, 'T', 0U, '6', 0U, ' ', 0U, 'S', 0U, 'O', 0U,
    'M', 0U, ' ', 0U, 'T', 0U, 'e', 0U, 's', 0U, 't', 0U
};

static const uint8_t g_str_ser[] = {
    18U, 0x03U,
    'S', 0U, 'O', 0U, 'M', 0U, '-', 0U, '0', 0U, '0', 0U, '0', 0U, '1', 0U
};

/* ========================================================================= */
/* Low-Level FIFO & Endpoint Helpers                                         */
/* ========================================================================= */

/**
 * @brief Write bytes into an IN endpoint TX FIFO (32-bit word aligned).
 *
 * @param ep   Endpoint index (0..3).
 * @param data Source byte pointer (may be NULL if len == 0).
 * @param len  Byte count to write.
 */
static void usb_write_fifo(uint8_t ep, const uint8_t *data, uint16_t len)
{
    uint16_t i;
    for (i = 0U; i < len; i += 4U) {
        uint32_t word = 0U;
        if ((i + 0U) < len) { word |= ((uint32_t)data[i + 0U]) << 0U;  }
        if ((i + 1U) < len) { word |= ((uint32_t)data[i + 1U]) << 8U;  }
        if ((i + 2U) < len) { word |= ((uint32_t)data[i + 2U]) << 16U; }
        if ((i + 3U) < len) { word |= ((uint32_t)data[i + 3U]) << 24U; }
        USB_OTG_FS_FIFO(ep) = word;
    }
}

/**
 * @brief Read bytes from the shared RX FIFO (32-bit word aligned).
 *
 * @param dst Destination buffer (NULL to discard bytes).
 * @param len Number of bytes to pop from RX FIFO.
 */
static void usb_read_fifo(uint8_t *dst, uint16_t len)
{
    uint16_t i;
    for (i = 0U; i < len; i += 4U) {
        uint32_t word = USB_OTG_FS_FIFO(0);
        if (dst != NULL) {
            if ((i + 0U) < len) { dst[i + 0U] = (uint8_t)(word >> 0U);  }
            if ((i + 1U) < len) { dst[i + 1U] = (uint8_t)(word >> 8U);  }
            if ((i + 2U) < len) { dst[i + 2U] = (uint8_t)(word >> 16U); }
            if ((i + 3U) < len) { dst[i + 3U] = (uint8_t)(word >> 24U); }
        }
    }
}

/** @brief Arm EP0 OUT to accept SETUP or OUT data packets. */
static void usb_ep0_prepare_out(void)
{
    USB_OTG_FS_OUTEP(0)->DOEPTSIZ = (3UL << 29) | (1UL << 19) | 64UL;
    USB_OTG_FS_OUTEP(0)->DOEPCTL |= EPCTL_EPENA | EPCTL_CNAK;
}

/** @brief Arm EP1 OUT to accept up to 64 bytes of bulk serial RX data. */
static void usb_ep1_prepare_out(void)
{
    USB_OTG_FS_OUTEP(1)->DOEPTSIZ = (1UL << 19) | 64UL;
    USB_OTG_FS_OUTEP(1)->DOEPCTL |= EPCTL_EPENA | EPCTL_CNAK;
}

/**
 * @brief Send the next chunk (up to 64 bytes) of an EP0 control IN transfer.
 */
static void usb_ep0_send_next(void)
{
    uint16_t chunk = (g_ep0_tx_rem > 64U) ? 64U : g_ep0_tx_rem;
    USB_OTG_FS_INEP(0)->DIEPTSIZ = (1UL << 19) | (uint32_t)chunk;
    USB_OTG_FS_INEP(0)->DIEPCTL |= EPCTL_EPENA | EPCTL_CNAK;
    if (chunk > 0U) {
        usb_write_fifo(0U, g_ep0_tx_ptr, chunk);
        g_ep0_tx_ptr += chunk;
        g_ep0_tx_rem = (uint16_t)(g_ep0_tx_rem - chunk);
    }
}

/**
 * @brief Begin an EP0 control IN transfer with proper ZLP termination.
 *
 * @param data   Descriptor or status bytes to transmit.
 * @param len    Actual length of data.
 * @param reqlen Host requested wLength.
 */
static void usb_ep0_start_in(const uint8_t *data, uint16_t len, uint16_t reqlen)
{
    if (len > reqlen) {
        len = reqlen;
    }
    g_ep0_tx_ptr = data;
    g_ep0_tx_rem = len;
    g_ep0_tx_zlp = ((len > 0U) && ((len & 63U) == 0U) && (len < reqlen)) ? 1U : 0U;
    usb_ep0_send_next();
}

/** @brief Send a 0-byte Status ZLP on EP0 IN. */
static void usb_ep0_send_zlp(void)
{
    g_ep0_tx_ptr = NULL;
    g_ep0_tx_rem = 0U;
    g_ep0_tx_zlp = 0U;
    USB_OTG_FS_INEP(0)->DIEPTSIZ = (1UL << 19) | 0UL;
    USB_OTG_FS_INEP(0)->DIEPCTL |= EPCTL_EPENA | EPCTL_CNAK;
}

/** @brief Kick off the next bulk IN packet from the TX ring buffer on EP1. */
static void usb_ep1_kick_tx(void)
{
    if ((g_usb_configured == 0U) || (g_ep1_tx_busy != 0U)) {
        return;
    }

    uint16_t head = g_tx_head;
    uint16_t tail = g_tx_tail;
    uint16_t avail = (uint16_t)((head - tail) & (CDC_TX_BUF_SIZE - 1U));

    if (avail == 0U) {
        if (g_ep1_need_zlp != 0U) {
            g_ep1_need_zlp = 0U;
            g_ep1_tx_busy  = 1U;
            USB_OTG_FS_INEP(1)->DIEPTSIZ = (1UL << 19) | 0UL;
            USB_OTG_FS_INEP(1)->DIEPCTL |= EPCTL_EPENA | EPCTL_CNAK;
        }
        return;
    }

    uint8_t pkt[64];
    uint16_t chunk = (avail > 64U) ? 64U : avail;
    uint16_t i;
    for (i = 0U; i < chunk; i++) {
        pkt[i] = g_tx_buf[tail];
        tail = (uint16_t)((tail + 1U) & (CDC_TX_BUF_SIZE - 1U));
    }
    g_tx_tail = tail;

    g_ep1_tx_busy  = 1U;
    g_ep1_need_zlp = (chunk == 64U) ? 1U : 0U;

    USB_OTG_FS_INEP(1)->DIEPTSIZ = (1UL << 19) | (uint32_t)chunk;
    USB_OTG_FS_INEP(1)->DIEPCTL |= EPCTL_EPENA | EPCTL_CNAK;
    usb_write_fifo(1U, pkt, chunk);
}

/** @brief Activate CDC Bulk EP1 IN/OUT and Interrupt EP2 IN upon configuration. */
static void usb_activate_cdc_endpoints(void)
{
    USB_OTG_FS_INEP(1)->DIEPCTL =
        64UL | EPCTL_USBAEP | EPCTL_EPTYP_BULK | EPCTL_TXFNUM(1) | EPCTL_SD0PID;
    USB_OTG_FS_INEP(2)->DIEPCTL =
        16UL | EPCTL_USBAEP | EPCTL_EPTYP_INTR | EPCTL_TXFNUM(2) | EPCTL_SD0PID;
    USB_OTG_FS_OUTEP(1)->DOEPCTL =
        64UL | EPCTL_USBAEP | EPCTL_EPTYP_BULK | EPCTL_SD0PID;

    USB_OTG_FS_DEV->DAINTMSK |= (1UL << 1) | (1UL << 2) | (1UL << 17);
    g_ep1_tx_busy  = 0U;
    g_ep1_need_zlp = 0U;
    usb_ep1_prepare_out();
}

/** @brief Handle an 8-byte USB Control SETUP request on EP0. */
static void usb_handle_setup(void)
{
    uint8_t  bmRequestType = g_setup_pkt[0];
    uint8_t  bRequest      = g_setup_pkt[1];
    uint16_t wValue  = (uint16_t)g_setup_pkt[2] | ((uint16_t)g_setup_pkt[3] << 8);
    uint16_t wLength = (uint16_t)g_setup_pkt[6] | ((uint16_t)g_setup_pkt[7] << 8);
    uint8_t  req_type = (bmRequestType >> 5) & 0x03U;

    if (req_type == 0U) {
        /* Standard Device/Interface Requests */
        switch (bRequest) {
            case 0x05U: /* SET_ADDRESS */
                USB_OTG_FS_DEV->DCFG =
                    (USB_OTG_FS_DEV->DCFG & ~DCFG_DAD_MASK) |
                    (((uint32_t)(wValue & 0x7FU)) << 4);
                usb_ep0_send_zlp();
                return;

            case 0x06U: { /* GET_DESCRIPTOR */
                uint8_t desc_type = (uint8_t)(wValue >> 8);
                uint8_t desc_idx  = (uint8_t)(wValue & 0xFFU);
                if (desc_type == 0x01U) {
                    usb_ep0_start_in(g_dev_desc, (uint16_t)sizeof(g_dev_desc), wLength);
                    return;
                } else if (desc_type == 0x02U) {
                    usb_ep0_start_in(g_cfg_desc, (uint16_t)sizeof(g_cfg_desc), wLength);
                    return;
                } else if (desc_type == 0x03U) {
                    if (desc_idx == 0U) {
                        usb_ep0_start_in(g_str_lang, (uint16_t)sizeof(g_str_lang), wLength);
                        return;
                    } else if (desc_idx == 1U) {
                        usb_ep0_start_in(g_str_mfg, (uint16_t)sizeof(g_str_mfg), wLength);
                        return;
                    } else if (desc_idx == 2U) {
                        usb_ep0_start_in(g_str_prod, (uint16_t)sizeof(g_str_prod), wLength);
                        return;
                    } else if (desc_idx == 3U) {
                        usb_ep0_start_in(g_str_ser, (uint16_t)sizeof(g_str_ser), wLength);
                        return;
                    }
                }
                break;
            }

            case 0x09U: /* SET_CONFIGURATION */
                g_usb_configured = (wValue != 0U) ? 1U : 0U;
                if (g_usb_configured != 0U) {
                    usb_activate_cdc_endpoints();
                }
                usb_ep0_send_zlp();
                return;

            case 0x00U: { /* GET_STATUS */
                static const uint8_t zero_status[2] = { 0U, 0U };
                usb_ep0_start_in(zero_status, 2U, wLength);
                return;
            }

            default:
                break;
        }
    } else if (req_type == 1U) {
        /* CDC ACM Class Requests */
        switch (bRequest) {
            case 0x20U: /* SET_LINE_CODING (7-byte OUT data stage follows) */
                g_ep0_expect_out_data = 1U;
                usb_ep0_prepare_out();
                return;

            case 0x21U: /* GET_LINE_CODING */
                usb_ep0_start_in(g_line_coding, 7U, wLength);
                return;

            case 0x22U: /* SET_CONTROL_LINE_STATE (wValue bit 0 = DTR) */
                g_usb_dtr = (uint8_t)(wValue & 0x01U);
                usb_ep0_send_zlp();
                return;

            default:
                break;
        }
    }

    /* Unsupported request: STALL EP0. */
    USB_OTG_FS_INEP(0)->DIEPCTL |= EPCTL_STALL;
    usb_ep0_prepare_out();
}

/* ========================================================================= */
/* USB OTG_FS Interrupt Service Routine                                      */
/* ========================================================================= */

/** @brief STM32F407 OTG_FS IRQ handler (IRQ #67). */
void OTG_FS_IRQHandler(void)
{
    uint32_t gint = USB_OTG_FS->GINTSTS & USB_OTG_FS->GINTMSK;

    if ((gint & GINT_USBRST) != 0U) {
        USB_OTG_FS->GINTSTS = GINT_USBRST;
        g_usb_configured = 0U;
        g_usb_dtr        = 0U;
        g_ep1_tx_busy    = 0U;
        g_ep1_need_zlp   = 0U;
        USB_OTG_FS_DEV->DCFG &= ~DCFG_DAD_MASK;
        USB_OTG_FS_DEV->DAINTMSK = (1UL << 0) | (1UL << 16);
        USB_OTG_FS_DEV->DIEPMSK  = EPINT_XFRC;
        USB_OTG_FS_DEV->DOEPMSK  = EPINT_XFRC | EPINT_STUP;
        usb_ep0_prepare_out();
    }

    if ((gint & GINT_ENUMDNE) != 0U) {
        USB_OTG_FS->GINTSTS = GINT_ENUMDNE;
        /* EP0 MPS = 64 bytes (encoding 0 in DIEPCTL0[1:0]). */
        USB_OTG_FS_INEP(0)->DIEPCTL &= ~3UL;
        usb_ep0_prepare_out();
    }

    if ((gint & GINT_RXFLVL) != 0U) {
        uint32_t grx = USB_OTG_FS->GRXSTSP;
        uint8_t  ep     = (uint8_t)(grx & 0x0FUL);
        uint16_t bcnt   = (uint16_t)((grx >> 4) & 0x7FFUL);
        uint8_t  pktsts = (uint8_t)((grx >> 17) & 0x0FUL);

        if ((pktsts == PKTSTS_SETUP_DATA) && (ep == 0U) && (bcnt == 8U)) {
            usb_read_fifo(g_setup_pkt, 8U);
        } else if (pktsts == PKTSTS_OUT_DATA) {
            if (ep == 0U) {
                if ((g_ep0_expect_out_data != 0U) && (bcnt == 7U)) {
                    usb_read_fifo(g_line_coding, 7U);
                    g_ep0_expect_out_data = 0U;
                    usb_ep0_send_zlp();
                } else {
                    usb_read_fifo(NULL, bcnt);
                }
            } else if (ep == 1U) {
                uint8_t tmp[64];
                uint16_t n = (bcnt > 64U) ? 64U : bcnt;
                uint16_t i;
                usb_read_fifo(tmp, n);
                if (bcnt > n) {
                    usb_read_fifo(NULL, (uint16_t)(bcnt - n));
                }
                for (i = 0U; i < n; i++) {
                    uint16_t next = (uint16_t)((g_rx_head + 1U) & (CDC_RX_BUF_SIZE - 1U));
                    if (next != g_rx_tail) {
                        g_rx_buf[g_rx_head] = tmp[i];
                        g_rx_head = next;
                    }
                }
            } else {
                usb_read_fifo(NULL, bcnt);
            }
        }
    }

    if ((gint & GINT_IEPINT) != 0U) {
        uint32_t daint = USB_OTG_FS_DEV->DAINT & USB_OTG_FS_DEV->DAINTMSK;
        if ((daint & (1UL << 0)) != 0U) {
            uint32_t epint = USB_OTG_FS_INEP(0)->DIEPINT;
            USB_OTG_FS_INEP(0)->DIEPINT = epint;
            if ((epint & EPINT_XFRC) != 0U) {
                if (g_ep0_tx_rem > 0U) {
                    usb_ep0_send_next();
                } else if (g_ep0_tx_zlp != 0U) {
                    g_ep0_tx_zlp = 0U;
                    usb_ep0_send_zlp();
                } else {
                    usb_ep0_prepare_out();
                }
            }
        }
        if ((daint & (1UL << 1)) != 0U) {
            uint32_t epint = USB_OTG_FS_INEP(1)->DIEPINT;
            USB_OTG_FS_INEP(1)->DIEPINT = epint;
            if ((epint & EPINT_XFRC) != 0U) {
                g_ep1_tx_busy = 0U;
                usb_ep1_kick_tx();
            }
        }
    }

    if ((gint & GINT_OEPINT) != 0U) {
        uint32_t daint = USB_OTG_FS_DEV->DAINT & USB_OTG_FS_DEV->DAINTMSK;
        if ((daint & (1UL << 16)) != 0U) {
            uint32_t epint = USB_OTG_FS_OUTEP(0)->DOEPINT;
            USB_OTG_FS_OUTEP(0)->DOEPINT = epint;
            if ((epint & EPINT_STUP) != 0U) {
                usb_handle_setup();
            } else if ((epint & EPINT_XFRC) != 0U) {
                usb_ep0_prepare_out();
            }
        }
        if ((daint & (1UL << 17)) != 0U) {
            uint32_t epint = USB_OTG_FS_OUTEP(1)->DOEPINT;
            USB_OTG_FS_OUTEP(1)->DOEPINT = epint;
            if ((epint & EPINT_XFRC) != 0U) {
                usb_ep1_prepare_out();
            }
        }
    }
}

/* ========================================================================= */
/* Public API                                                                */
/* ========================================================================= */

void usb_cdc_init(void)
{
    /* Enable GPIOA and configure PA11 (DM) & PA12 (DP) as AF10 (OTG_FS). */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    (void)RCC->AHB1ENR;

    GPIOA->MODER   = (GPIOA->MODER   & ~((3UL << 22U) | (3UL << 24U))) |
                     ((2UL << 22U) | (2UL << 24U));
    GPIOA->OTYPER &= ~((1UL << 11U) | (1UL << 12U));
    GPIOA->OSPEEDR = (GPIOA->OSPEEDR & ~((3UL << 22U) | (3UL << 24U))) |
                     ((3UL << 22U) | (3UL << 24U));
    GPIOA->PUPDR  &= ~((3UL << 22U) | (3UL << 24U));
    GPIOA->AFR[1]  = (GPIOA->AFR[1]  & ~((0xFUL << 12U) | (0xFUL << 16U))) |
                     ((10UL << 12U) | (10UL << 16U));

    /* Enable OTG_FS clock, select internal FS PHY FIRST (RM0090), then soft reset. */
    RCC->AHB2ENR |= RCC_AHB2ENR_OTGFSEN;
    (void)RCC->AHB2ENR;

    USB_OTG_FS->GUSBCFG |= GUSBCFG_PHYSEL;
    delay_ms(2U);

    uint32_t timeout = 200000UL;
    while (((USB_OTG_FS->GRSTCTL & GRSTCTL_AHBIDL) == 0U) && (timeout > 0U)) {
        timeout--;
    }
    USB_OTG_FS->GRSTCTL |= GRSTCTL_CSRST;
    timeout = 200000UL;
    while (((USB_OTG_FS->GRSTCTL & GRSTCTL_CSRST) != 0U) && (timeout > 0U)) {
        timeout--;
    }
    timeout = 200000UL;
    while (((USB_OTG_FS->GRSTCTL & GRSTCTL_AHBIDL) == 0U) && (timeout > 0U)) {
        timeout--;
    }

    /* Keep internal Full-Speed PHY, Force Device Mode, TRDT=6 for 168 MHz. */
    USB_OTG_FS->GUSBCFG = GUSBCFG_PHYSEL | GUSBCFG_FDMOD | GUSBCFG_TRDT_168MHZ;
    delay_ms(30U);

    /* Power on FS transceiver and disable VBUS sensing (PA9 is GPIO on SOM). */
    USB_OTG_FS->GCCFG = GCCFG_PWRDWN | GCCFG_NOVBUSSENS;
    USB_OTG_FS_PCGCCTL = 0UL;

    /* Full-Speed device configuration and FIFO partitioning (288/320 words). */
    USB_OTG_FS_DEV->DCFG = DCFG_DSPD_FS;
    USB_OTG_FS->GRXFSIZ    = 128UL;
    USB_OTG_FS->DIEPTXF0   = (64UL << 16) | 128UL;
    USB_OTG_FS->DIEPTXF[0] = (64UL << 16) | 192UL;
    USB_OTG_FS->DIEPTXF[1] = (32UL << 16) | 256UL;

    /* Flush all TX and RX FIFOs. */
    USB_OTG_FS->GRSTCTL = GRSTCTL_TXFNUM_ALL | GRSTCTL_TXFFLSH;
    while ((USB_OTG_FS->GRSTCTL & GRSTCTL_TXFFLSH) != 0U) {
        __asm__ volatile("nop");
    }
    USB_OTG_FS->GRSTCTL = GRSTCTL_RXFFLSH;
    while ((USB_OTG_FS->GRSTCTL & GRSTCTL_RXFFLSH) != 0U) {
        __asm__ volatile("nop");
    }

    /* Clear pending flags, unmask device interrupts, and connect D+ pull-up. */
    USB_OTG_FS->GINTSTS = 0xFFFFFFFFUL;
    USB_OTG_FS->GINTMSK = GINT_USBRST | GINT_ENUMDNE | GINT_RXFLVL |
                          GINT_IEPINT | GINT_OEPINT;
    USB_OTG_FS->GAHBCFG = GAHBCFG_GINTMSK;
    nvic_enable_irq(OTG_FS_IRQn);

    USB_OTG_FS_DEV->DCTL &= ~DCTL_SDIS;
}

uint8_t usb_cdc_is_configured(void)
{
    return g_usb_configured;
}

uint8_t usb_cdc_is_dtr_active(void)
{
    return g_usb_dtr;
}

void usb_cdc_write(const uint8_t *data, size_t len)
{
    size_t i;
    for (i = 0U; i < len; i++) {
        uint16_t next = (uint16_t)((g_tx_head + 1U) & (CDC_TX_BUF_SIZE - 1U));
        uint32_t wait_start = millis();
        while ((next == g_tx_tail) && (g_usb_configured != 0U)) {
            if ((uint32_t)(millis() - wait_start) > 100U) {
                break;
            }
            __asm__ volatile("nop");
        }
        if (next != g_tx_tail) {
            g_tx_buf[g_tx_head] = data[i];
            g_tx_head = next;
        }
    }

    __asm__ volatile("cpsid i");
    usb_ep1_kick_tx();
    __asm__ volatile("cpsie i");
}

void usb_cdc_puts(const char *str)
{
    size_t len = 0U;
    while (str[len] != '\0') {
        len++;
    }
    if (len > 0U) {
        usb_cdc_write((const uint8_t *)str, len);
    }
}

uint8_t usb_cdc_getc(uint8_t *out_byte)
{
    if (g_rx_head == g_rx_tail) {
        return 0U;
    }
    *out_byte = g_rx_buf[g_rx_tail];
    g_rx_tail = (uint16_t)((g_rx_tail + 1U) & (CDC_RX_BUF_SIZE - 1U));
    return 1U;
}
