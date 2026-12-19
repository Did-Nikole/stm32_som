/**
 * @file stm32f407_regs.h
 * @brief Minimal bare-metal register map for STM32F407ZET6 bring-up tests.
 *
 * Covers Cortex-M4 core registers (SCB, FPU, SysTick, DWT, NVIC) and
 * STM32F407 peripherals (RCC, FLASH, PWR, GPIO, DBGMCU, ADC1, RNG, ETH,
 * DCMI, FSMC, USB_OTG_FS) plus ST System Memory factory calibration addresses.
 */

#ifndef STM32F407_REGS_H
#define STM32F407_REGS_H

#include <stdint.h>

/** @brief Read/write memory-mapped register qualifier. */
#define __IO volatile

/* ========================================================================= */
/* Cortex-M4 Core Registers                                                  */
/* ========================================================================= */

/** @brief System Control Block (SCB) registers at 0xE000ED00. */
typedef struct {
    __IO uint32_t CPUID;    /**< 0x00 CPUID Base Register */
    __IO uint32_t ICSR;     /**< 0x04 Interrupt Control and State */
    __IO uint32_t VTOR;     /**< 0x08 Vector Table Offset */
    __IO uint32_t AIRCR;    /**< 0x0C Application Interrupt and Reset Control */
    __IO uint32_t SCR;      /**< 0x10 System Control */
    __IO uint32_t CCR;      /**< 0x14 Configuration and Control */
    __IO uint32_t SHP[3];   /**< 0x18..0x20 System Handler Priority */
    __IO uint32_t SHCSR;    /**< 0x24 System Handler Control and State */
    __IO uint32_t CFSR;     /**< 0x28 Configurable Fault Status */
    __IO uint32_t HFSR;     /**< 0x2C HardFault Status */
    __IO uint32_t DFSR;     /**< 0x30 Debug Fault Status */
    __IO uint32_t MMFAR;    /**< 0x34 MemManage Fault Address */
    __IO uint32_t BFAR;     /**< 0x38 BusFault Address */
    __IO uint32_t AFSR;     /**< 0x3C Auxiliary Fault Status */
    __IO uint32_t PFR[2];   /**< 0x40..0x44 Processor Feature */
    __IO uint32_t DFR;      /**< 0x48 Debug Feature */
    __IO uint32_t ADR;      /**< 0x4C Auxiliary Feature */
    __IO uint32_t MMFR[4];  /**< 0x50..0x5C Memory Model Feature */
    __IO uint32_t ISAR[5];  /**< 0x60..0x70 Instruction Set Attributes */
    uint32_t RESERVED0[5];  /**< 0x74..0x84 Reserved */
    __IO uint32_t CPACR;    /**< 0x88 Coprocessor Access Control */
} SCB_TypeDef;

#define SCB                 ((SCB_TypeDef *)0xE000ED00UL)
#define FPU_MVFR0           (*(__IO uint32_t *)0xE000EF40UL)
#define FPU_MVFR1           (*(__IO uint32_t *)0xE000EF44UL)

/** @brief SysTick Timer registers at 0xE000E010. */
typedef struct {
    __IO uint32_t CTRL;     /**< 0x00 Control and Status */
    __IO uint32_t LOAD;     /**< 0x04 Reload Value */
    __IO uint32_t VAL;      /**< 0x08 Current Value */
    __IO uint32_t CALIB;    /**< 0x0C Calibration Value */
} SysTick_TypeDef;

#define SYSTICK             ((SysTick_TypeDef *)0xE000E010UL)

/** @brief CoreDebug and DWT cycle counter registers. */
#define COREDEBUG_DEMCR     (*(__IO uint32_t *)0xE000EDFCUL)
#define DEMCR_TRCENA        (1UL << 24)
#define DWT_CTRL            (*(__IO uint32_t *)0xE0001000UL)
#define DWT_CYCCNT          (*(__IO uint32_t *)0xE0001004UL)
#define DWT_CTRL_CYCCNTENA  (1UL << 0)

/** @brief NVIC Interrupt Set-Enable Registers. */
#define NVIC_ISER           ((__IO uint32_t *)0xE000E100UL)
#define NVIC_ICER           ((__IO uint32_t *)0xE000E180UL)

/** @brief Enable a Cortex-M4 external IRQ by number. */
static inline void nvic_enable_irq(uint32_t irqn)
{
    NVIC_ISER[irqn >> 5] = (1UL << (irqn & 31U));
}

/* ========================================================================= */
/* ST System Memory Factory Information (STM32F407 RM0090 / DS8626)          */
/* ========================================================================= */

#define STM32_SYS_MEM_BASE  0x1FFF0000UL
#define STM32_UID_ADDR      0x1FFF7A10UL /**< 96-bit Unique Device ID (3x u32) */
#define STM32_FLASHSIZE_REG (*(__IO uint16_t *)0x1FFF7A22UL) /**< Flash KB */
#define STM32_VREFINT_CAL   (*(__IO uint16_t *)0x1FFF7A2AUL) /**< VREFINT @ 3.3V */
#define STM32_TS_CAL1       (*(__IO uint16_t *)0x1FFF7A2CUL) /**< Temp @ 30C */
#define STM32_TS_CAL2       (*(__IO uint16_t *)0x1FFF7A2EUL) /**< Temp @ 110C */
#define STM32_BOOT_VER_REG  (*(__IO uint8_t  *)0x1FFF77DEUL) /**< Bootloader ID */

/** @brief DBGMCU IDCODE register at 0xE0042000. */
#define DBGMCU_IDCODE       (*(__IO uint32_t *)0xE0042000UL)

/* ========================================================================= */
/* RCC (Reset and Clock Control) at 0x40023800                               */
/* ========================================================================= */

/** @brief RCC register structure. */
typedef struct {
    __IO uint32_t CR;         /**< 0x00 Clock control */
    __IO uint32_t PLLCFGR;    /**< 0x04 PLL configuration */
    __IO uint32_t CFGR;       /**< 0x08 Clock configuration */
    __IO uint32_t CIR;        /**< 0x0C Clock interrupt */
    __IO uint32_t AHB1RSTR;   /**< 0x10 AHB1 peripheral reset */
    __IO uint32_t AHB2RSTR;   /**< 0x14 AHB2 peripheral reset */
    __IO uint32_t AHB3RSTR;   /**< 0x18 AHB3 peripheral reset */
    uint32_t RESERVED0;       /**< 0x1C Reserved */
    __IO uint32_t APB1RSTR;   /**< 0x20 APB1 peripheral reset */
    __IO uint32_t APB2RSTR;   /**< 0x24 APB2 peripheral reset */
    uint32_t RESERVED1[2];    /**< 0x28..0x2C Reserved */
    __IO uint32_t AHB1ENR;    /**< 0x30 AHB1 peripheral clock enable */
    __IO uint32_t AHB2ENR;    /**< 0x34 AHB2 peripheral clock enable */
    __IO uint32_t AHB3ENR;    /**< 0x38 AHB3 peripheral clock enable */
    uint32_t RESERVED2;       /**< 0x3C Reserved */
    __IO uint32_t APB1ENR;    /**< 0x40 APB1 peripheral clock enable */
    __IO uint32_t APB2ENR;    /**< 0x44 APB2 peripheral clock enable */
    uint32_t RESERVED3[2];    /**< 0x48..0x4C Reserved */
    __IO uint32_t AHB1LPENR;  /**< 0x50 AHB1 low-power clock enable */
    __IO uint32_t AHB2LPENR;  /**< 0x54 AHB2 low-power clock enable */
    __IO uint32_t AHB3LPENR;  /**< 0x58 AHB3 low-power clock enable */
    uint32_t RESERVED4;       /**< 0x5C Reserved */
    __IO uint32_t APB1LPENR;  /**< 0x60 APB1 low-power clock enable */
    __IO uint32_t APB2LPENR;  /**< 0x64 APB2 low-power clock enable */
    uint32_t RESERVED5[2];    /**< 0x68..0x6C Reserved */
    __IO uint32_t BDCR;       /**< 0x70 Backup domain control */
    __IO uint32_t CSR;        /**< 0x74 Clock control & status */
} RCC_TypeDef;

#define RCC                 ((RCC_TypeDef *)0x40023800UL)

#define RCC_CR_HSION        (1UL << 0)
#define RCC_CR_HSIRDY       (1UL << 1)
#define RCC_CR_HSEON        (1UL << 16)
#define RCC_CR_HSERDY       (1UL << 17)
#define RCC_CR_PLLON        (1UL << 24)
#define RCC_CR_PLLRDY       (1UL << 25)

#define RCC_PLLCFGR_PLLSRC_HSE (1UL << 22)

#define RCC_CFGR_SW_MASK    (3UL << 0)
#define RCC_CFGR_SW_HSI     (0UL << 0)
#define RCC_CFGR_SW_HSE     (1UL << 0)
#define RCC_CFGR_SW_PLL     (2UL << 0)
#define RCC_CFGR_SWS_MASK   (3UL << 2)
#define RCC_CFGR_SWS_PLL    (2UL << 2)
#define RCC_CFGR_PPRE1_DIV4 (5UL << 10)
#define RCC_CFGR_PPRE2_DIV2 (4UL << 13)
#define RCC_CFGR_MCO1_MASK  (3UL << 21)
#define RCC_CFGR_MCO1_HSE   (2UL << 21)
#define RCC_CFGR_MCO1_PLL   (3UL << 21)
#define RCC_CFGR_MCO1PRE_MASK (7UL << 24)
#define RCC_CFGR_MCO1PRE_DIV4 (6UL << 24)

#define RCC_AHB1ENR_GPIOAEN  (1UL << 0)
#define RCC_AHB1ENR_GPIOBEN  (1UL << 1)
#define RCC_AHB1ENR_GPIOCEN  (1UL << 2)
#define RCC_AHB1ENR_GPIODEN  (1UL << 3)
#define RCC_AHB1ENR_GPIOEEN  (1UL << 4)
#define RCC_AHB1ENR_GPIOFEN  (1UL << 5)
#define RCC_AHB1ENR_GPIOGEN  (1UL << 6)
#define RCC_AHB1ENR_ETHMACEN (1UL << 25)

#define RCC_AHB2ENR_DCMIEN   (1UL << 0)
#define RCC_AHB2ENR_RNGEN    (1UL << 6)
#define RCC_AHB2ENR_OTGFSEN  (1UL << 7)

#define RCC_AHB3ENR_FSMCEN   (1UL << 0)

#define RCC_APB1ENR_PWREN    (1UL << 28)
#define RCC_APB2ENR_ADC1EN   (1UL << 8)

#define RCC_CSR_RMVF         (1UL << 24)

/* ========================================================================= */
/* PWR (Power Control) at 0x40007000                                         */
/* ========================================================================= */

/** @brief PWR register structure. */
typedef struct {
    __IO uint32_t CR;       /**< 0x00 Power control */
    __IO uint32_t CSR;      /**< 0x04 Power control/status */
} PWR_TypeDef;

#define PWR                 ((PWR_TypeDef *)0x40007000UL)
#define PWR_CR_VOS          (1UL << 14)

/* ========================================================================= */
/* FLASH Interface at 0x40023C00                                             */
/* ========================================================================= */

/** @brief FLASH interface register structure. */
typedef struct {
    __IO uint32_t ACR;      /**< 0x00 Access control */
    __IO uint32_t KEYR;     /**< 0x04 Key register */
    __IO uint32_t OPTKEYR;  /**< 0x08 Option key register */
    __IO uint32_t SR;       /**< 0x0C Status register */
    __IO uint32_t CR;       /**< 0x10 Control register */
    __IO uint32_t OPTCR;    /**< 0x14 Option control */
} FLASH_TypeDef;

#define FLASH               ((FLASH_TypeDef *)0x40023C00UL)
#define FLASH_ACR_LATENCY_5WS (5UL << 0)
#define FLASH_ACR_PRFTEN    (1UL << 8)
#define FLASH_ACR_ICEN      (1UL << 9)
#define FLASH_ACR_DCEN      (1UL << 10)
#define FLASH_ACR_ICRST     (1UL << 11)
#define FLASH_ACR_DCRST     (1UL << 12)

#define FLASH_KEY1          0x45670123UL
#define FLASH_KEY2          0xCDEF89ABUL

#define FLASH_SR_EOP        (1UL << 0)
#define FLASH_SR_OPERR      (1UL << 1)
#define FLASH_SR_WRPERR     (1UL << 4)
#define FLASH_SR_PGAERR     (1UL << 5)
#define FLASH_SR_PGPERR     (1UL << 6)
#define FLASH_SR_PGSERR     (1UL << 7)
#define FLASH_SR_BSY        (1UL << 16)
#define FLASH_SR_ERR_MASK   (FLASH_SR_OPERR | FLASH_SR_WRPERR | \
                             FLASH_SR_PGAERR | FLASH_SR_PGPERR | FLASH_SR_PGSERR)

#define FLASH_CR_PG         (1UL << 0)
#define FLASH_CR_SER        (1UL << 1)
#define FLASH_CR_SNB_SHIFT  3U
#define FLASH_CR_PSIZE_32   (2UL << 8)
#define FLASH_CR_STRT       (1UL << 16)
#define FLASH_CR_LOCK       (1UL << 31)

/* ========================================================================= */
/* GPIO at 0x40020000..0x40021800                                            */
/* ========================================================================= */

/** @brief GPIO port register structure. */
typedef struct {
    __IO uint32_t MODER;    /**< 0x00 Mode */
    __IO uint32_t OTYPER;   /**< 0x04 Output type */
    __IO uint32_t OSPEEDR;  /**< 0x08 Output speed */
    __IO uint32_t PUPDR;    /**< 0x0C Pull-up/pull-down */
    __IO uint32_t IDR;      /**< 0x10 Input data */
    __IO uint32_t ODR;      /**< 0x14 Output data */
    __IO uint32_t BSRR;     /**< 0x18 Bit set/reset */
    __IO uint32_t LCKR;     /**< 0x1C Configuration lock */
    __IO uint32_t AFR[2];   /**< 0x20..0x24 Alternate function */
} GPIO_TypeDef;

#define GPIOA               ((GPIO_TypeDef *)0x40020000UL)
#define GPIOB               ((GPIO_TypeDef *)0x40020400UL)
#define GPIOC               ((GPIO_TypeDef *)0x40020800UL)
#define GPIOD               ((GPIO_TypeDef *)0x40020C00UL)
#define GPIOE               ((GPIO_TypeDef *)0x40021000UL)
#define GPIOF               ((GPIO_TypeDef *)0x40021400UL)
#define GPIOG               ((GPIO_TypeDef *)0x40021800UL)

/* ========================================================================= */
/* ADC1 + ADC Common at 0x40012000 / 0x40012300                              */
/* ========================================================================= */

/** @brief ADC register structure. */
typedef struct {
    __IO uint32_t SR;       /**< 0x00 Status */
    __IO uint32_t CR1;      /**< 0x04 Control 1 */
    __IO uint32_t CR2;      /**< 0x08 Control 2 */
    __IO uint32_t SMPR1;    /**< 0x0C Sample time 1 */
    __IO uint32_t SMPR2;    /**< 0x10 Sample time 2 */
    __IO uint32_t JOFR[4];  /**< 0x14..0x20 Injected offsets */
    __IO uint32_t HTR;      /**< 0x24 Watchdog high threshold */
    __IO uint32_t LTR;      /**< 0x28 Watchdog low threshold */
    __IO uint32_t SQR1;     /**< 0x2C Regular sequence 1 */
    __IO uint32_t SQR2;     /**< 0x30 Regular sequence 2 */
    __IO uint32_t SQR3;     /**< 0x34 Regular sequence 3 */
    __IO uint32_t JSQR;     /**< 0x38 Injected sequence */
    __IO uint32_t JDR[4];   /**< 0x3C..0x48 Injected data */
    __IO uint32_t DR;       /**< 0x4C Regular data */
} ADC_TypeDef;

/** @brief ADC common registers at 0x40012300. */
typedef struct {
    __IO uint32_t CSR;      /**< 0x00 Common status */
    __IO uint32_t CCR;      /**< 0x04 Common control */
    __IO uint32_t CDR;      /**< 0x08 Common regular data */
} ADC_Common_TypeDef;

#define ADC1                ((ADC_TypeDef *)0x40012000UL)
#define ADC_COMMON          ((ADC_Common_TypeDef *)0x40012300UL)
#define ADC_SR_EOC          (1UL << 1)
#define ADC_CR2_ADON        (1UL << 0)
#define ADC_CR2_SWSTART     (1UL << 30)
#define ADC_CCR_ADCPRE_DIV4 (1UL << 16)
#define ADC_CCR_TSVREFE     (1UL << 23)

/* ========================================================================= */
/* STM32F407-Exclusive Peripherals (RNG, ETH, DCMI, FSMC)                    */
/* ========================================================================= */

/** @brief Hardware True Random Number Generator at 0x50060800. */
typedef struct {
    __IO uint32_t CR;       /**< 0x00 Control */
    __IO uint32_t SR;       /**< 0x04 Status */
    __IO uint32_t DR;       /**< 0x08 Random data */
} RNG_TypeDef;

#define RNG                 ((RNG_TypeDef *)0x50060800UL)
#define RNG_CR_RNGEN        (1UL << 2)
#define RNG_SR_DRDY         (1UL << 0)
#define RNG_SR_CECS         (1UL << 1)
#define RNG_SR_SECS         (1UL << 2)

/** @brief Ethernet MAC presence probe registers (F407-only vs F405). */
#define ETH_MACCR           (*(__IO uint32_t *)0x40028000UL)
#define ETH_MACA0HR         (*(__IO uint32_t *)0x40028040UL)

/** @brief Digital Camera Interface (DCMI) presence probe (F407-only vs F405). */
#define DCMI_CR             (*(__IO uint32_t *)0x50050000UL)
#define DCMI_IER            (*(__IO uint32_t *)0x5005000CUL)

/** @brief FSMC Bank 1 Control Register (present on 100/144-pin F407ZET6). */
#define FSMC_BCR1           (*(__IO uint32_t *)0xA0000000UL)

/* ========================================================================= */
/* USB OTG_FS at 0x50000000                                                  */
/* ========================================================================= */

/** @brief USB OTG_FS Global Registers at 0x50000000. */
typedef struct {
    __IO uint32_t GOTGCTL;    /**< 0x000 Control and status */
    __IO uint32_t GOTGINT;    /**< 0x004 Interrupt */
    __IO uint32_t GAHBCFG;    /**< 0x008 AHB configuration */
    __IO uint32_t GUSBCFG;    /**< 0x00C USB configuration */
    __IO uint32_t GRSTCTL;    /**< 0x010 Reset */
    __IO uint32_t GINTSTS;    /**< 0x014 Core interrupt */
    __IO uint32_t GINTMSK;    /**< 0x018 Interrupt mask */
    __IO uint32_t GRXSTSR;    /**< 0x01C Receive status debug read */
    __IO uint32_t GRXSTSP;    /**< 0x020 Receive status read & pop */
    __IO uint32_t GRXFSIZ;    /**< 0x024 Receive FIFO size */
    __IO uint32_t DIEPTXF0;   /**< 0x028 EP0 TX FIFO size */
    __IO uint32_t HNPTXSTS;   /**< 0x02C Non-periodic TX FIFO status */
    uint32_t RESERVED0[2];    /**< 0x030..0x034 Reserved */
    __IO uint32_t GCCFG;      /**< 0x038 General core configuration */
    __IO uint32_t CID;        /**< 0x03C Core ID */
    uint32_t RESERVED1[48];   /**< 0x040..0x0FC Reserved */
    __IO uint32_t HPTXFSIZ;   /**< 0x100 Host periodic TX FIFO size */
    __IO uint32_t DIEPTXF[3]; /**< 0x104..0x10C Device IN EP TX FIFO sizes */
} USB_OTG_GlobalTypeDef;

/** @brief USB OTG_FS Device Registers at 0x50000800. */
typedef struct {
    __IO uint32_t DCFG;       /**< 0x800 Device configuration */
    __IO uint32_t DCTL;       /**< 0x804 Device control */
    __IO uint32_t DSTS;       /**< 0x808 Device status */
    uint32_t RESERVED0;       /**< 0x80C Reserved */
    __IO uint32_t DIEPMSK;    /**< 0x810 Device IN EP common mask */
    __IO uint32_t DOEPMSK;    /**< 0x814 Device OUT EP common mask */
    __IO uint32_t DAINT;      /**< 0x818 Device all endpoints interrupt */
    __IO uint32_t DAINTMSK;   /**< 0x81C Device all endpoints mask */
} USB_OTG_DeviceTypeDef;

/** @brief USB OTG_FS Device IN Endpoint registers at 0x50000900 + n*0x20. */
typedef struct {
    __IO uint32_t DIEPCTL;    /**< 0x00 Control */
    uint32_t RESERVED0;       /**< 0x04 Reserved */
    __IO uint32_t DIEPINT;    /**< 0x08 Interrupt */
    uint32_t RESERVED1;       /**< 0x0C Reserved */
    __IO uint32_t DIEPTSIZ;   /**< 0x10 Transfer size */
    uint32_t RESERVED2;       /**< 0x14 Reserved */
    __IO uint32_t DTXFSTS;    /**< 0x18 TX FIFO status */
    uint32_t RESERVED3;       /**< 0x1C Reserved */
} USB_OTG_INEndpointTypeDef;

/** @brief USB OTG_FS Device OUT Endpoint registers at 0x50000B00 + n*0x20. */
typedef struct {
    __IO uint32_t DOEPCTL;    /**< 0x00 Control */
    uint32_t RESERVED0;       /**< 0x04 Reserved */
    __IO uint32_t DOEPINT;    /**< 0x08 Interrupt */
    uint32_t RESERVED1;       /**< 0x0C Reserved */
    __IO uint32_t DOEPTSIZ;   /**< 0x10 Transfer size */
    uint32_t RESERVED2[3];    /**< 0x14..0x1C Reserved */
} USB_OTG_OUTEndpointTypeDef;

#define USB_OTG_FS_BASE     0x50000000UL
#define USB_OTG_FS          ((USB_OTG_GlobalTypeDef *)USB_OTG_FS_BASE)
#define USB_OTG_FS_DEV      ((USB_OTG_DeviceTypeDef *)(USB_OTG_FS_BASE + 0x800UL))
#define USB_OTG_FS_INEP(n)  ((USB_OTG_INEndpointTypeDef *)(USB_OTG_FS_BASE + 0x900UL + ((n) * 0x20UL)))
#define USB_OTG_FS_OUTEP(n) ((USB_OTG_OUTEndpointTypeDef *)(USB_OTG_FS_BASE + 0xB00UL + ((n) * 0x20UL)))
#define USB_OTG_FS_PCGCCTL  (*(__IO uint32_t *)(USB_OTG_FS_BASE + 0xE00UL))
#define USB_OTG_FS_FIFO(n)  (*(__IO uint32_t *)(USB_OTG_FS_BASE + 0x1000UL + ((n) * 0x1000UL)))

#define OTG_FS_IRQn         67U

/* ========================================================================= */
/* v3.3r3 Peripheral Extensions: RCC bits, I2C1, SDIO, DMA2                  */
/* ========================================================================= */

#ifndef RCC_AHB1ENR_GPIOBEN
#define RCC_AHB1ENR_GPIOBEN     (1UL << 1)
#endif
#ifndef RCC_AHB1ENR_GPIOCEN
#define RCC_AHB1ENR_GPIOCEN     (1UL << 2)
#endif
#ifndef RCC_AHB1ENR_GPIODEN
#define RCC_AHB1ENR_GPIODEN     (1UL << 3)
#endif
#ifndef RCC_AHB1ENR_DMA2EN
#define RCC_AHB1ENR_DMA2EN      (1UL << 22)
#endif
#ifndef RCC_APB1ENR_I2C1EN
#define RCC_APB1ENR_I2C1EN      (1UL << 21)
#endif
#ifndef RCC_APB1RSTR_I2C1RST
#define RCC_APB1RSTR_I2C1RST    (1UL << 21)
#endif
#ifndef RCC_APB2ENR_SDIOEN
#define RCC_APB2ENR_SDIOEN      (1UL << 11)
#endif
#ifndef RCC_APB2RSTR_SDIORST
#define RCC_APB2RSTR_SDIORST    (1UL << 11)
#endif

typedef struct {
    __IO uint32_t CR1;
    __IO uint32_t CR2;
    __IO uint32_t OAR1;
    __IO uint32_t OAR2;
    __IO uint32_t DR;
    __IO uint32_t SR1;
    __IO uint32_t SR2;
    __IO uint32_t CCR;
    __IO uint32_t TRISE;
    __IO uint32_t FLTR;
} I2C_TypeDef;

#define I2C1 ((I2C_TypeDef *)0x40005400UL)

#define I2C_CR1_PE       (1UL << 0)
#define I2C_CR1_START    (1UL << 8)
#define I2C_CR1_STOP     (1UL << 9)
#define I2C_CR1_ACK      (1UL << 10)
#define I2C_CR1_SWRST    (1UL << 15)

#define I2C_SR1_SB       (1UL << 0)
#define I2C_SR1_ADDR     (1UL << 1)
#define I2C_SR1_BTF      (1UL << 2)
#define I2C_SR1_RXNE     (1UL << 6)
#define I2C_SR1_TXE      (1UL << 7)
#define I2C_SR1_BERR     (1UL << 8)
#define I2C_SR1_ARLO     (1UL << 9)
#define I2C_SR1_AF       (1UL << 10)

#define I2C_SR2_BUSY     (1UL << 1)
#define I2C_CCR_FS       (1UL << 15)

typedef struct {
    __IO uint32_t POWER;
    __IO uint32_t CLKCR;
    __IO uint32_t ARG;
    __IO uint32_t CMD;
    __IO uint32_t RESPCMD;
    __IO uint32_t RESP1;
    __IO uint32_t RESP2;
    __IO uint32_t RESP3;
    __IO uint32_t RESP4;
    __IO uint32_t DTIMER;
    __IO uint32_t DLEN;
    __IO uint32_t DCTRL;
    __IO uint32_t DCOUNT;
    __IO uint32_t STA;
    __IO uint32_t ICR;
    __IO uint32_t MASK;
    uint32_t      RESERVED0[2];
    __IO uint32_t FIFOCNT;
    uint32_t      RESERVED1[13];
    __IO uint32_t FIFO;
} SDIO_TypeDef;

#define SDIO ((SDIO_TypeDef *)0x40012C00UL)

#define SDIO_POWER_PWRCTRL_ON     (3UL << 0)
#define SDIO_CLKCR_CLKEN          (1UL << 8)
#define SDIO_CLKCR_WIDBUS_4B      (1UL << 11)
#define SDIO_CMD_WAITRESP_SHORT   (1UL << 6)
#define SDIO_CMD_WAITRESP_LONG    (3UL << 6)
#define SDIO_CMD_CPSMEN           (1UL << 10)

#define SDIO_DCTRL_DTEN           (1UL << 0)
#define SDIO_DCTRL_DTDIR_READ     (1UL << 1)
#define SDIO_DCTRL_DMAEN          (1UL << 3)
#define SDIO_DCTRL_DBLOCKSIZE_512 (9UL << 4)

#define SDIO_STA_CCRCFAIL         (1UL << 0)
#define SDIO_STA_DCRCFAIL         (1UL << 1)
#define SDIO_STA_CTIMEOUT         (1UL << 2)
#define SDIO_STA_DTIMEOUT         (1UL << 3)
#define SDIO_STA_TXUNDERR         (1UL << 4)
#define SDIO_STA_RXOVERR          (1UL << 5)
#define SDIO_STA_CMDREND          (1UL << 6)
#define SDIO_STA_CMDSENT          (1UL << 7)
#define SDIO_STA_DATAEND          (1UL << 8)
#define SDIO_STA_STBITERR         (1UL << 9)
#define SDIO_STA_DBCKEND          (1UL << 10)
#define SDIO_STA_CMDACT           (1UL << 11)
#define SDIO_STA_RXDAVL           (1UL << 21)
#define SDIO_STA_TXFIFOHE         (1UL << 14)

#define SDIO_ICR_STATIC_FLAGS     0x00C007FFUL

typedef struct {
    __IO uint32_t LISR;
    __IO uint32_t HISR;
    __IO uint32_t LIFCR;
    __IO uint32_t HIFCR;
} DMA_TypeDef;

typedef struct {
    __IO uint32_t CR;
    __IO uint32_t NDTR;
    __IO uint32_t PAR;
    __IO uint32_t M0AR;
    __IO uint32_t M1AR;
    __IO uint32_t FCR;
} DMA_Stream_TypeDef;

#define DMA2                  ((DMA_TypeDef *)0x40026400UL)
#define DMA2_Stream3          ((DMA_Stream_TypeDef *)0x40026458UL)

#define DMA_SxCR_EN           (1UL << 0)
#define DMA_SxCR_PFCTRL       (1UL << 5)
#define DMA_SxCR_DIR_P2M      (0UL << 6)
#define DMA_SxCR_MINC         (1UL << 10)
#define DMA_SxCR_PSIZE_WORD   (2UL << 11)
#define DMA_SxCR_MSIZE_WORD   (2UL << 13)
#define DMA_SxCR_PL_VHIGH     (3UL << 16)
#define DMA_SxCR_PBURST_INCR4 (1UL << 21)
#define DMA_SxCR_MBURST_INCR4 (1UL << 23)
#define DMA_SxCR_CHSEL_4      (4UL << 25)

#define DMA_SxFCR_FTH_FULL    (3UL << 0)
#define DMA_SxFCR_DMDIS       (1UL << 2)

#define DMA_LIFCR_STREAM3_ALL (0x3DUL << 22)
#define DMA_LISR_TCIF3        (1UL << 27)
#define DMA_LISR_TEIF3        (1UL << 25)

#endif /* STM32F407_REGS_H */
