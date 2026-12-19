# **STM32F407 SD-Card Auto-Updater (firmware.upd) — Architecture & Implementation Guide (v3.3)**

Production Firmware Bootloader with External I2C EEPROM State Preservation, 4-Bit SDIO DMA Ingestion, and Full Peripheral Isolation

# **1\. Storage Subsystem & Bus Interface**

## **Architectural Isolation: SDIO vs. I2C EEPROM**

The firmware bootloader isolates the bulk read path (high-speed SDIO interfacing FAT32 removable media) from the non-volatile state and configuration store. Attempting to multiplex high-density memory cards and persistent telemetry over a shared physical bus exposes boot firmware to critical edge cases:

* **Push-Pull vs. Open-Drain Conflicts:** SDIO operates strictly in push-pull mode during high-speed 4-bit data transfers (up to 24 MHz or 48 MHz). Peripheral configuration EEPROMs or real-time clocks rely on I2C open-drain lines with pull-up resistors.  
* **Lack of Chip Select on SDIO:** Unlike legacy SPI modes, SDIO uses command addressing (CMD lines) and designated relative card addresses (RCA), preventing out-of-band arbitration of secondary microchips on the same traces.  
* **Bus Contention on DAT3:** Removable cards pull DAT3 high to detect card insertion; driving alternate non-volatile logic from shared data pins creates initialization race conditions.  
* **Capacitive Loading at 24 MHz:** Removable card connectors, ESD protection arrays, and board stubs already approach the maximum capacitive threshold (40 pF) on SDIO lines. Adding auxiliary non-volatile ICs directly induces signal skew, reflections, and rise-time violations.

To eliminate flash endurance penalties on internal microcode sectors and provide clean architectural separation, persistent boot state tracking is offloaded to a dedicated external serial EEPROM on the `I2C1` peripheral bus strictly configured on **PB6** (`I2C1_SCL`) and **PB7** (`I2C1_SDA`, also broken out to the `J6` JST-PH 2.0 mm expansion header via `U6` `USBLC6-2SC6` ESD protection on REV 3.3r2+). System diagnostics and progress indication are driven via a dedicated Status LED positioned on **PB2** (`GPIOB`, `GPIO_PIN_2`, active-high with a 330 ohm - 1 kohm series resistor to GND). Card presence detection is handled via a dedicated mechanical Card-Detect (CD) line on **PC7** (`GPIOC`, `GPIO_PIN_7`, active-low switch on Molex **104031-0811** Pin 9 `SW_DETECT_1` with Pin 10 `SW_DETECT_2` tied to GND, pulled up to +3.3V via the internal 47 kohm pull-up `R12` on Pin 1 `WP/CD` of the ST **EMIF06-MSD02N16** EMI/ESD filter array, with Pin 2 `RDAT3` left `NC` per ST datasheet Figure 9). When `PC7 == HIGH`, no card is physically present (`BOOT_OK`), permitting the bootloader to completely bypass `MX_SDIO_SD_Init()` and `f_mount()` for instantaneous execution without false-positive `ERR_SD_MOUNT` fault logging.

## **Physical Layer & Electrical Specification**

* **Bus Interface:** STM32F407 `I2C1` peripheral locked strictly to **PB6** (SCL) and **PB7** (SDA) configured in Fast-Mode at 400 kHz (standard clock timing based on a 42 MHz APB1 peripheral clock).  
* **Pull-Up Sizing:** Dual external 4.7 kΩ pull-up resistors tied between `I2C1_SCL`, `I2C1_SDA`, and the \+3.3V system rail.  
* **Primary Non-Volatile IC:** Microchip **24LC16BT-I/OT**  
  * Capacity: 16 Kbit (2,048 bytes), structured as eight 256-byte blocks mapped dynamically across 7-bit I2C addresses `0x50` through `0x57`.  
  * Page Buffer: 16-byte physical page write buffer.  
  * Write Timing: 5 ms maximum self-timed internal erase/write cycle; monitored via hardware I2C ACK polling.  
  * Endurance & Retention: 1,000,000 erase/write cycles per page with \>200-year retention.  
  * Packaging & Pinout: SOT-23-5 package. Pin 1 (`SCL`), Pin 2 (`GND`), Pin 3 (`SDA`), Pin 4 (`WP`), Pin 5 (`VCC`). Pin 4 (`WP`) is hardwired directly to PCB `GND` to ensure continuous write enablement across the entire memory space.  
  * Supply Operating Limits: 2.5V to 5.5V operation, running natively at \+3.3V logic levels.  
* **Drop-In Alternate Component:** Microchip **24AA02UIDT-I/OT**  
  * Capacity: 2 Kbit (256 bytes) addressed at base address `0x50`.  
  * Page Buffer: 8-byte page buffer.  
  * Special Features: Pre-programmed 32-bit globally unique serial node number accessible in read-only space (`0xE0`–`0xFF`). Bootloader state logic fits natively within Page 0 (`0x00`–`0x0F`), guaranteeing pin-for-pin drop-in fallback on the same PCB pads.

# **2\. Flash Memory Partitioning & Sector Map**

## **Flash Layout Revision (Internal Flash Reclaim)**

By offloading state machine persistence, write counters, and deployment flags to the external 24LC16B EEPROM, internal Flash Sector 3 (`0x0800C000`–`0x0800FFFF`, 16 KB) is fully reclaimed. The bootloader footprint expands cleanly across Sectors 0 through 3 (64 KB total allocation). This grants substantial architectural headroom for the inclusion of full FAT32 long-filename parsing, mutual authentication cryptographic libraries, hardware CRC checks, and fail-safe recovery logic without encroaching on application sector boundaries.

## **STM32F407 1 MB Internal Flash Sector Map**

| Sector | Physical Address Range | Size | Allocation Role | Target Firmware Context |
| :---- | :---- | :---- | :---- | :---- |
| Sector 0 | 0x08000000 – 0x08003FFF | 16 KB | Bootloader Core & Vector Table | Bootloader Executable |
| Sector 1 | 0x08004000 – 0x08007FFF | 16 KB | FatFs Engine & SDIO Drivers | Bootloader Executable |
| Sector 2 | 0x08008000 – 0x0800BFFF | 16 KB | I2C EEPROM Subsystem & State Logic | Bootloader Executable |
| Sector 3 | 0x0800C000 – 0x0800FFFF | 16 KB | Security Parsing & Verification Engine | Bootloader Executable |
| Sector 4 | 0x08010000 – 0x0801FFFF | 64 KB | User App Vector Table & Headers | Main Application Base |
| Sector 5 | 0x08020000 – 0x0803FFFF | 128 KB | User Application Code Segment 1 | Main Application Code |
| Sector 6 | 0x08040000 – 0x0805FFFF | 128 KB | User Application Code Segment 2 | Main Application Code |
| Sector 7 | 0x08060000 – 0x0807FFFF | 128 KB | User Application Code Segment 3 | Main Application Code |
| Sector 8 | 0x08080000 – 0x0809FFFF | 128 KB | User Application Code Segment 4 | Main Application Code |
| Sector 9 | 0x080A0000 – 0x080BFFFF | 128 KB | User Application Code Segment 5 | Main Application Code |
| Sector 10 | 0x080C0000 – 0x080DFFFF | 128 KB | User Application Code Segment 6 | Main Application Code |
| Sector 11 | 0x080E0000 – 0x080FFFFF | 128 KB | User Application Code & Calibration | Main Application Code |

## **External 24LC16B I2C EEPROM Memory Map**

| Block Index | 7-bit Device Address | Offset Range | Allocated Size | Functional Purpose |
| :---- | :---- | :---- | :---- | :---- |
| Block 0 | 0x50 | 0x00 – 0x0F | 16 Bytes (Page 0\) | Bootloader State & Active Version Record (`BootState_t`) |
| Block 0 | 0x50 | 0x10 – 0xFF | 240 Bytes | Extended System Telemetry & Crash Dump Logs |
| Blocks 1–7 | 0x51 – 0x57 | 0x00 – 0xFF | 1,792 Bytes | User Application Persistent Calibration & Network Config |

# **3\. External EEPROM State Layout, Versioning & Upgrade Gating**

## **Backward Compatibility**

Existing update binaries packaging `.app_header` at offset `0x08010200` alongside the standard 12-byte `firmware.upd` trailer (`chip_id = 0x00000413`, packed 4-byte version integer, hardware CRC32) remain 100% structurally identical and cross-compatible with the v3.0 platform.

## **Physical State Data Structure: `BootState_t`**

The system status record occupies Page 0 (`0x00`–`0x0F`) within Block 0 (`0x50`) of the 24LC16B. It is structured to allow single-cycle atomic page writing without crossing internal 16-byte boundaries:

```
typedef enum {
    BOOT_STATE_DONE        = 0x00, /* System stable; normal application execution */
    BOOT_STATE_IN_PROGRESS = 0x01, /* Internal flash erased or programming in-flight */
    BOOT_STATE_PENDING     = 0x02  /* Staged image flashed; awaiting self-test verification */
} BootStateEnum_t;

typedef struct __attribute__((packed)) {
    uint8_t magic;         /* Fixed synchronization token: 0xA5 */
    uint8_t state;         /* Operating state: BootStateEnum_t */
    uint8_t fw_major;      /* Major revision component */
    uint8_t fw_minor;      /* Minor revision component */
    uint8_t fw_patch;      /* Patch revision component */
    uint8_t crc8;          /* CRC-8 integrity checksum computed over bytes 0..4 */
    uint8_t reserved[10];  /* Static pad (0xFF) to align cleanly to 16-byte page size */
} BootState_t;
```

## **Upgrade Gating & Cold Power-Loss Recovery**

The decision engine manages brownout events, fresh uninitialized hardware states, and version progression:

1. **Initial Power-On Validation:** The bootloader interrogates address `0x50` at offset `0x00` across `I2C1`. The payload is verified by checking `magic == 0xA5` and computing the CRC-8 checksum over bytes 0 through 4\. If invalid (e.g., fresh factory EEPROM reading all `0xFF` or bus parity faults), the state defaults to `BOOT_STATE_DONE` with version `0.0.0`. If a valid application is already detected at `0x08010000`, the active firmware version is extracted from internal flash offset `0x08010200` and written to EEPROM to establish baseline tracking.  
2. **Brownout Interruption Recovery:** If `state == BOOT_STATE_IN_PROGRESS` (0x01), an earlier programming attempt was disrupted by sudden power loss, watchdogs, or brownout reset. The standard gate (`trailer.version > installed_version`) is automatically relaxed to `trailer.version >= installed_version`. This allows the exact same update package on the SD card to re-flash the corrupted internal flash partition without requiring a forced version increment.  
3. **Commit Protocol:**  
   * **Pre-Erase Invalidation:** Prior to executing `HAL_FLASHEx_Erase()` on Sectors 4 through 11, the bootloader transmits an atomic 16-byte write setting `state = BOOT_STATE_IN_PROGRESS` and validates write cycle termination via hardware ACK polling (`HAL_I2C_IsDeviceReady`).  
   * **Post-Verification Finalization:** Following whole-image flashing and end-to-end memory readback verification, the bootloader commits `state = BOOT_STATE_DONE` (or `BOOT_STATE_PENDING` if post-boot health checks are mandated) alongside the new `(fw_major, fw_minor, fw_patch)` triple.

# **4\. Execution Flow & Manual Subsystem Teardown**

```
 +-----------------------------------------------------------------------+
 | 1. Reset / Power-On: Core Clocks to 168 MHz (HSE -> PLL), SysTick ON  |
 +----------------------------------+------------------------------------+
                                    |
                                    v
 +-----------------------------------------------------------------------+
 | 2. Peripheral Init: LED & CD GPIOs, CRC Engine, I2C1 (400 kHz Fast)  |
 +----------------------------------+------------------------------------+
                                    |
                                    v
 +-----------------------------------------------------------------------+
 | 3. Query EEPROM: Read 16-byte BootState_t from 0x50:0x00 via I2C1     |
 |    - Validate Magic (0xA5) & CRC-8 checksum                           |
 |    - Extract Active Version: (fw_major, fw_minor, fw_patch)           |
 +----------------------------------+------------------------------------+
                                    |
                                    v
 +-----------------------------------------------------------------------+
 | 4. Check Mechanical Card Detect on PC7 (SD_IsCardInserted())          |
 |    - If PC7 == HIGH (No Card): Log BOOT_OK, bypass directly to Step 7  |
 |    - If PC7 == LOW (Card Seated): Run MX_SDIO_SD_Init(), Mount FatFs  |
 |      * If Mount Fails: Log ERR_SD_MOUNT (0xDEAD0001U) -> Step 7        |
 |      * If firmware.upd Missing / File IO Fails: Bypass -> Step 7       |
 +----------------------------------+------------------------------------+
                                    |
                                    v
 +-----------------------------------------------------------------------+
 | 5. Image Integrity & Gating Checks                                    |
 |    - Read 12-byte Trailer: Verify chip_id == 0x00000413               |
 |    - Run Hardware CRC32 over file body; compare with trailer CRC32    |
 |    - Version Gate: file.version > eeprom.version                     |
 |      (Or >= if eeprom.state == BOOT_STATE_IN_PROGRESS)                |
 +----------------------------------+------------------------------------+
                                    |
                                    v
 +-----------------------------------------------------------------------+
 | 6. Execute Flash Update Pipeline                                      |
 |    - Commit EEPROM: state = BOOT_STATE_IN_PROGRESS (ACK poll ready)   |
 |    - Unlock Internal Flash; Erase Application Sectors (4 to 11)       |
 |    - Stream Payload via SDIO DMA into Internal Flash                  |
 |    - Verify Internal Flash byte-for-byte against SD file              |
 |    - Commit EEPROM: state = BOOT_STATE_DONE, version = file.version   |
 |    - Unmount FAT volume; delete or rename firmware.upd to firmware.bak|
 +----------------------------------+------------------------------------+
                                    |
                                    v
 +-----------------------------------------------------------------------+
 | 7. Validate Internal Application Flash Vector Table at 0x08010000     |
 |    - Check Stack Pointer: (SP & 0x2FFE0000) == 0x20000000             |
 |    - If Corrupt: Enter Panic Trap (ERR_CORRUPT_APP), Blink Status LED |
 +----------------------------------+------------------------------------+
                                    |
                                    v
 +-----------------------------------------------------------------------+
 | 8. Manual Teardown & Transition to Main Application                   |
 |    - Stop TIM6, disable TIM6_DAC_IRQn, de-init I2C1, SDIO (if used)   |
 |    - De-init GPIOB (LED) & GPIOC (CD), DMA2, CRC                      |
 |    - Disable SysTick (CTRL = 0), Clear Pending NVIC Interrupts        |
 |    - Restore VTOR = 0x08010000; Reset Clock Configuration to HSI     |
 |    - Set MSP to Application SP; Jump to Reset_Handler (PC = SP + 4)   |
 +-----------------------------------------------------------------------+
```

## **System Panic Error Codes & Status LED Signals**

Diagnostic and status signaling is unified on a **single Status LED** (`PB2`, `GPIOB`, active high with a 330 Ω–1 kΩ series current-limiting resistor to GND) driven entirely by a non-blocking hardware basic timer (`TIM6`) interrupt configured for a base tick of **150 ms** (APB1 timer clock \= 84 MHz, Prescaler \= 8399, Period \= 1499). To eliminate flash stall visual freezing during single-bank sector erase or write operations on the STM32F407ZET6, the timer interrupt service routine (`TIM6_DAC_IRQHandler`) and LED state machine are placed in SRAM (`__attribute__((section(".RamFunc")))`), and `SCB->VTOR` is dynamically relocated to an SRAM vector table during active Flash modifications.

The bootloader delineates diagnostics into two operational severities:

4. **Silent Non-Fatal Error Logging (Codes 1–4):** When SD card mounting fails, the update file is missing, the trailer has an invalid chip ID, or CRC verification fails, the bootloader logs the failure code silently to the persistent backup register `RTC->BKP0R` and immediately bypasses update logic without any delay or blocking blink loops, booting straight into the existing valid user application at `0x08010000`.  
5. **Fatal Halts (Codes 5–8):** Irrecoverable flash erase timeouts, flash write mismatches, I2C EEPROM communication failures, or corrupted application vector tables set the state machine to `LED_STATE_PANIC` and enter a blocking `while (1) { __WFI(); }` low-power trap while TIM6 pulses the diagnostic code continuously.  
6. **Active Programming & Recovery Patterns:** Normal sector erasing and flashing run under `LED_STATE_PROGRAMMING` (steady \~0.8 Hz heartbeat: 600 ms ON / 600 ms OFF). Recovering from an interrupted dirty cycle (`state == BOOT_STATE_IN_PROGRESS`, `0xDEAD0009U`) activates `LED_STATE_RECOVERING` (double-pulse heartbeat: 150 ms ON, 150 ms OFF, 150 ms ON, 900 ms OFF).

| LED Operational State | Numeric Trap Code | TIM6 Cadence & Visual Timing Profile | Operating Condition / Fault Description |
| :---- | :---- | :---- | :---- |
| `LED_STATE_OFF` | `None / Silent` | PB2 held LOW continuously | Idle, non-fatal bypass, or normal app boot |
| `LED_STATE_PROGRAMMING` | `N/A` | Steady \~0.8 Hz heartbeat (600 ms ON / 600 ms OFF: 4 ticks ON, 4 ticks OFF) | Flash erase and programming in progress |
| `LED_STATE_RECOVERING` | `0xDEAD0009U` | Double-pulse heartbeat (150 ms ON, 150 ms OFF, 150 ms ON, 900 ms OFF) | Recovery of brownout / interrupted dirty flash |
| `ERR_FLASH_ERASE (5)` | `0xDEAD0005U` | Fatal Halt: 5 blinks (150 ms ON/OFF), 1,500 ms pause | Internal flash sector erase failure |
| `ERR_FLASH_WRITE (6)` | `0xDEAD0006U` | Fatal Halt: 6 blinks (150 ms ON/OFF), 1,500 ms pause | Flash programming verification mismatch |
| `ERR_EEPROM_IO (7)` | `0xDEAD0007U` | Fatal Halt: 7 blinks (150 ms ON/OFF), 1,500 ms pause | I2C ACK failure or timeout on 24LC16B |
| `ERR_CORRUPT_APP (8)` | `0xDEAD0008U` | Fatal Halt: 8 blinks (150 ms ON/OFF), 1,500 ms pause | Invalid application stack pointer or vector table |
| `Silent Non-Fatal (1–4)` | `0xDEAD0001U–4U` | No LED indication (logged directly to RTC-\>BKP0R) | Mount fail, missing file, chip ID mismatch, CRC fail |

# **5\. Complete Implementation Code**

## **5.1 Bootloader Core (`main.c`)**

```
#include "stm32f4xx_hal.h"
#include "ff.h"
#include <string.h>
#include <stdbool.h>

#define STATUS_LED_PORT          GPIOB
#define STATUS_LED_PIN           GPIO_PIN_2

#define SD_CD_PORT               GPIOC
#define SD_CD_PIN                GPIO_PIN_7

#define BOOT_OK                  0x00000000U
#define ERR_SD_MOUNT             0xDEAD0001U
#define ERR_FILE_IO              0xDEAD0002U
#define ERR_CHIP_ID              0xDEAD0003U
#define ERR_CRC_FAIL             0xDEAD0004U
#define ERR_FLASH_ERASE          0xDEAD0005U
#define ERR_FLASH_WRITE          0xDEAD0006U
#define ERR_EEPROM_IO            0xDEAD0007U
#define ERR_CORRUPT_APP          0xDEAD0008U
#define ERR_RECOVERING           0xDEAD0009U

#define BOOT_EEPROM_ADDR         0x50
#define EEPROM_TIMEOUT_MS        100
#define EEPROM_MAX_POLL_CYCLES   100

#define APPLICATION_ADDRESS      0x08010000U
#define APP_HEADER_ADDRESS       0x08010200U
#define EXPECTED_CHIP_ID         0x00000413U
#define BUFFER_SIZE              4096

typedef enum {
    LED_STATE_OFF = 0,
    LED_STATE_PROGRAMMING,
    LED_STATE_RECOVERING,
    LED_STATE_PANIC
} LedState_t;

typedef enum {
    BOOT_STATE_DONE        = 0x00,
    BOOT_STATE_IN_PROGRESS = 0x01,
    BOOT_STATE_PENDING     = 0x02
} BootStateEnum_t;

typedef struct __attribute__((packed)) {
    uint8_t magic;
    uint8_t state;
    uint8_t fw_major;
    uint8_t fw_minor;
    uint8_t fw_patch;
    uint8_t crc8;
    uint8_t reserved[10];
} BootState_t;

typedef struct __attribute__((packed)) {
    uint32_t chip_id;
    uint32_t version;
    uint32_t crc32;
} UpdateTrailer_t;

CRC_HandleTypeDef   hcrc;
I2C_HandleTypeDef   hi2c1;
SD_HandleTypeDef    hsd;
TIM_HandleTypeDef   htim6;
DMA_HandleTypeDef   hdma_sdio_rx;
FATFS               fs;
FIL                 file;
uint8_t             work_buffer[BUFFER_SIZE];
static bool         g_sd_initialized = false;

volatile LedState_t g_led_state = LED_STATE_OFF;
volatile uint8_t    g_panic_blink_count = 0;
static uint32_t     ram_vector_table[256] __attribute__((aligned(512), section(".ram_vectors")));

void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_CRC_Init(void);
static void MX_I2C1_Init(void);
static void MX_TIM6_Init(void);
static void MX_SDIO_SD_Init(void);
static bool SD_IsCardInserted(void);
static void Jump_To_Application(void);
static void System_Panic(uint32_t err_code);
static void Log_NonFatal_Error(uint32_t err_code);
static void Relocate_Vectors_To_RAM(void);
static void Restore_Vectors_To_Flash(void);

static void Log_NonFatal_Error(uint32_t err_code) {
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_RCC_RTC_ENABLE();
    HAL_PWR_EnableBkUpAccess();
    RTC->BKP0R = err_code;
}

static bool SD_IsCardInserted(void) {
    return (HAL_GPIO_ReadPin(SD_CD_PORT, SD_CD_PIN) == GPIO_PIN_RESET);
}

static void System_Panic(uint32_t err_code) {
    __HAL_RCC_PWR_CLK_ENABLE();
    HAL_PWR_EnableBkUpAccess();
    RTC->BKP0R = err_code;
    g_panic_blink_count = (uint8_t)(err_code & 0xFF);
    g_led_state = LED_STATE_PANIC;
    while (1) {
        __WFI();
    }
}

static void Relocate_Vectors_To_RAM(void) {
    uint32_t *flash_vectors = (uint32_t *)0x08000000;
    for (int i = 0; i < 256; i++) {
        ram_vector_table[i] = flash_vectors[i];
    }
    __disable_irq();
    SCB->VTOR = ((uint32_t)ram_vector_table) & SCB_VTOR_TBLOFF_Msk;
    __DSB();
    __ISB();
    __enable_irq();
}

static void Restore_Vectors_To_Flash(void) {
    __disable_irq();
    SCB->VTOR = 0x08000000;
    __DSB();
    __ISB();
    __enable_irq();
}

static uint8_t CRC8_Compute(const uint8_t *data, size_t len) {
    uint8_t crc = 0x00;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t j = 0; j < 8; j++) {
            if (crc & 0x80) {
                crc = (crc << 1) ^ 0x07;
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

static HAL_StatusTypeDef EEPROM_WritePage_AckPoll(uint8_t block_addr, uint8_t mem_offset, const uint8_t *pData, uint8_t len) {
    HAL_StatusTypeDef status;
    status = HAL_I2C_Mem_Write(&hi2c1, (uint16_t)(block_addr << 1), mem_offset, I2C_MEMADD_SIZE_8BIT, (uint8_t *)pData, len, EEPROM_TIMEOUT_MS);
    if (status != HAL_OK) return status;
    return HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(block_addr << 1), EEPROM_MAX_POLL_CYCLES, EEPROM_TIMEOUT_MS);
}

static bool EEPROM_ReadBootState(BootState_t *state_out) {
    HAL_StatusTypeDef status = HAL_I2C_Mem_Read(&hi2c1, (uint16_t)(BOOT_EEPROM_ADDR << 1), 0x00, I2C_MEMADD_SIZE_8BIT, (uint8_t *)state_out, sizeof(BootState_t), EEPROM_TIMEOUT_MS);
    if (status != HAL_OK) return false;
    if (state_out->magic != 0xA5) return false;
    return (CRC8_Compute((const uint8_t *)state_out, 5) == state_out->crc8);
}

static bool EEPROM_WriteBootState(BootStateEnum_t state, uint8_t major, uint8_t minor, uint8_t patch) {
    BootState_t rec;
    memset(&rec, 0xFF, sizeof(rec));
    rec.magic    = 0xA5;
    rec.state    = (uint8_t)state;
    rec.fw_major = major;
    rec.fw_minor = minor;
    rec.fw_patch = patch;
    rec.crc8     = CRC8_Compute((const uint8_t *)&rec, 5);
    return (EEPROM_WritePage_AckPoll(BOOT_EEPROM_ADDR, 0x00, (uint8_t *)&rec, sizeof(rec)) == HAL_OK);
}

int main(void) {
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_CRC_Init();
    MX_I2C1_Init();
    MX_TIM6_Init();
    HAL_TIM_Base_Start_IT(&htim6);

    BootState_t current_state;
    bool state_valid = EEPROM_ReadBootState(&current_state);
    if (!state_valid) {
        current_state.magic    = 0xA5;
        current_state.state    = BOOT_STATE_DONE;
        current_state.fw_major = 0;
        current_state.fw_minor = 0;
        current_state.fw_patch = 0;
    } else if (current_state.state == BOOT_STATE_IN_PROGRESS) {
        g_led_state = LED_STATE_RECOVERING;
    }

    if (SD_IsCardInserted()) {
        MX_SDIO_SD_Init();
        g_sd_initialized = true;
        if (f_mount(&fs, "", 1) == FR_OK) {
            if (f_open(&file, "firmware.upd", FA_READ) == FR_OK) {
                FSIZE_t file_size = f_size(&file);
                if (file_size > (sizeof(UpdateTrailer_t) + 512)) {
                    UpdateTrailer_t trailer;
                    UINT br;
                    f_lseek(&file, file_size - sizeof(UpdateTrailer_t));
                    f_read(&file, &trailer, sizeof(UpdateTrailer_t), &br);

                    if (trailer.chip_id == EXPECTED_CHIP_ID) {
                        uint32_t payload_size = file_size - sizeof(UpdateTrailer_t);
                        f_lseek(&file, 0);
                        __HAL_CRC_DR_RESET(&hcrc);

                        uint32_t remaining = payload_size;
                        while (remaining > 0) {
                            uint32_t chunk = (remaining > BUFFER_SIZE) ? BUFFER_SIZE : remaining;
                            f_read(&file, work_buffer, chunk, &br);
                            uint32_t words = (chunk + 3) / 4;
                            for (uint32_t i = 0; i < words; i++) {
                                uint32_t word = ((uint32_t *)work_buffer)[i];
                                CRC->DR = word;
                            }
                            remaining -= chunk;
                        }

                        if (CRC->DR == trailer.crc32) {
                            uint8_t req_major = (trailer.version >> 16) & 0xFF;
                            uint8_t req_minor = (trailer.version >> 8) & 0xFF;
                            uint8_t req_patch = trailer.version & 0xFF;

                            uint32_t current_v_packed = ((uint32_t)current_state.fw_major << 16) |
                                                       ((uint32_t)current_state.fw_minor << 8)  |
                                                       ((uint32_t)current_state.fw_patch);

                            bool update_allowed = false;
                            if (current_state.state == BOOT_STATE_IN_PROGRESS) {
                                if (trailer.version >= current_v_packed) update_allowed = true;
                            } else {
                                if (trailer.version > current_v_packed) update_allowed = true;
                            }

                            if (update_allowed) {
                                g_led_state = LED_STATE_PROGRAMMING;
                                if (!EEPROM_WriteBootState(BOOT_STATE_IN_PROGRESS, req_major, req_minor, req_patch)) {
                                    System_Panic(ERR_EEPROM_IO);
                                }

                                Relocate_Vectors_To_RAM();
                                HAL_FLASH_Unlock();
                                FLASH_EraseInitTypeDef erase_init;
                                erase_init.TypeErase    = FLASH_TYPEERASE_SECTORS;
                                erase_init.VoltageRange = FLASH_VOLTAGE_RANGE_3;
                                erase_init.Sector       = FLASH_SECTOR_4;
                                erase_init.NbSectors    = 8;
                                uint32_t sector_error   = 0;

                                if (HAL_FLASHEx_Erase(&erase_init, &sector_error) != HAL_OK) {
                                    HAL_FLASH_Lock();
                                    Restore_Vectors_To_Flash();
                                    System_Panic(ERR_FLASH_ERASE);
                                }

                                f_lseek(&file, 0);
                                remaining = payload_size;
                                uint32_t flash_addr = APPLICATION_ADDRESS;
                                bool flash_ok = true;

                                while (remaining > 0) {
                                    uint32_t chunk = (remaining > BUFFER_SIZE) ? BUFFER_SIZE : remaining;
                                    f_read(&file, work_buffer, chunk, &br);

                                    for (uint32_t i = 0; i < chunk; i += 4) {
                                        uint32_t word = *(uint32_t *)&work_buffer[i];
                                        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, flash_addr + i, word) != HAL_OK) {
                                            flash_ok = false;
                                            break;
                                        }
                                    }
                                    if (!flash_ok) break;
                                    flash_addr += chunk;
                                    remaining -= chunk;
                                }

                                HAL_FLASH_Lock();
                                Restore_Vectors_To_Flash();

                                if (!flash_ok) {
                                    System_Panic(ERR_FLASH_WRITE);
                                }

                                if (!EEPROM_WriteBootState(BOOT_STATE_DONE, req_major, req_minor, req_patch)) {
                                    System_Panic(ERR_EEPROM_IO);
                                }
                                g_led_state = LED_STATE_OFF;
                                f_close(&file);
                                f_unlink("firmware.bak");
                                f_rename("firmware.upd", "firmware.bak");
                                f_mount(NULL, "", 0);
                                Jump_To_Application();
                            }
                        } else {
                            Log_NonFatal_Error(ERR_CRC_FAIL);
                        }
                    } else {
                        Log_NonFatal_Error(ERR_CHIP_ID);
                    }
                } else {
                    Log_NonFatal_Error(ERR_FILE_IO);
                }
                f_close(&file);
            }
            f_mount(NULL, "", 0);
        } else {
            Log_NonFatal_Error(ERR_SD_MOUNT);
        }
    } else {
        Log_NonFatal_Error(BOOT_OK);
    }

    Jump_To_Application();
    return 0;
}

static void Jump_To_Application(void) {
    uint32_t app_stack = *(__IO uint32_t *)APPLICATION_ADDRESS;
    if ((app_stack & 0x2FFE0000U) != 0x20000000U) {
        System_Panic(ERR_CORRUPT_APP);
    }

    HAL_TIM_Base_Stop_IT(&htim6);
    HAL_TIM_Base_DeInit(&htim6);
    NVIC_DisableIRQ(TIM6_DAC_IRQn);
    NVIC_ClearPendingIRQ(TIM6_DAC_IRQn);
    __HAL_RCC_TIM6_CLK_DISABLE();

    HAL_GPIO_WritePin(STATUS_LED_PORT, STATUS_LED_PIN, GPIO_PIN_RESET);
    HAL_GPIO_DeInit(STATUS_LED_PORT, STATUS_LED_PIN);
    HAL_GPIO_DeInit(SD_CD_PORT, SD_CD_PIN);
    HAL_I2C_DeInit(&hi2c1);
    if (g_sd_initialized) {
        HAL_SD_DeInit(&hsd);
    }
    HAL_CRC_DeInit(&hcrc);

    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL  = 0;

    for (uint8_t i = 0; i < 8; i++) {
        NVIC->ICER[i] = 0xFFFFFFFFU;
        NVIC->ICPR[i] = 0xFFFFFFFFU;
    }

    HAL_RCC_DeInit();
    SCB->VTOR = APPLICATION_ADDRESS;
    __set_MSP(app_stack);

    uint32_t app_entry = *(__IO uint32_t *)(APPLICATION_ADDRESS + 4);
    void (*app_reset_handler)(void) = (void (*)(void))app_entry;
    app_reset_handler();
}

void SystemClock_Config(void) {
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState       = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState   = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM       = 8;
    RCC_OscInitStruct.PLL.PLLN       = 336;
    RCC_OscInitStruct.PLL.PLLP       = RCC_PLLP_DIV2;
    RCC_OscInitStruct.PLL.PLLQ       = 7;
    HAL_RCC_OscConfig(&RCC_OscInitStruct);

    RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                       RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;
    HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5);
}

static void MX_GPIO_Init(void) {
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    GPIO_InitStruct.Pin   = STATUS_LED_PIN;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(STATUS_LED_PORT, &GPIO_InitStruct);
    HAL_GPIO_WritePin(STATUS_LED_PORT, STATUS_LED_PIN, GPIO_PIN_RESET);

    GPIO_InitStruct.Pin   = SD_CD_PIN;
    GPIO_InitStruct.Mode  = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull  = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(SD_CD_PORT, &GPIO_InitStruct);
}

static void MX_TIM6_Init(void) {
    __HAL_RCC_TIM6_CLK_ENABLE();
    htim6.Instance         = TIM6;
    htim6.Init.Prescaler   = 8399; /* 84 MHz / 8400 = 10 kHz */
    htim6.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim6.Init.Period      = 1499; /* 10 kHz / 1500 = 6.666 Hz (150 ms) */
    HAL_TIM_Base_Init(&htim6);
}

static void MX_CRC_Init(void) {
    __HAL_RCC_CRC_CLK_ENABLE();
    hcrc.Instance = CRC;
    HAL_CRC_Init(&hcrc);
}

static void MX_I2C1_Init(void) {
    hi2c1.Instance             = I2C1;
    hi2c1.Init.ClockSpeed      = 400000;
    hi2c1.Init.DutyCycle       = I2C_DUTYCYCLE_2;
    hi2c1.Init.OwnAddress1     = 0;
    hi2c1.Init.AddressingMode  = I2C_ADDRESSINGMODE_7BIT;
    hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c1.Init.NoStretchMode   = I2C_NOSTRETCH_DISABLE;
    HAL_I2C_Init(&hi2c1);
}

static void MX_SDIO_SD_Init(void) {
    hsd.Instance                 = SDIO;
    hsd.Init.ClockEdge           = SDIO_CLOCK_EDGE_RISING;
    hsd.Init.ClockBypass         = SDIO_CLOCK_BYPASS_DISABLE;
    hsd.Init.ClockPowerSave      = SDIO_CLOCK_POWER_SAVE_DISABLE;
    hsd.Init.BusWide             = SDIO_BUS_WIDE_1B;
    hsd.Init.HardwareFlowControl = SDIO_HARDWARE_FLOW_CONTROL_DISABLE;
    hsd.Init.ClockDiv            = SDIO_INIT_CLK_DIV;
    HAL_SD_Init(&hsd);
    HAL_SD_ConfigWideBusOperation(&hsd, SDIO_BUS_WIDE_4B);
}
```

## **5.2 Peripheral GPIO & DMA MSP Initialization (`stm32f4xx_hal_msp.c`)**

```
#include "stm32f4xx_hal.h"

extern DMA_HandleTypeDef hdma_sdio_rx;

void HAL_TIM_Base_MspInit(TIM_HandleTypeDef *htim) {
    if (htim->Instance == TIM6) {
        __HAL_RCC_TIM6_CLK_ENABLE();
        HAL_NVIC_SetPriority(TIM6_DAC_IRQn, 6, 0);
        HAL_NVIC_EnableIRQ(TIM6_DAC_IRQn);
    }
}

void HAL_TIM_Base_MspDeInit(TIM_HandleTypeDef *htim) {
    if (htim->Instance == TIM6) {
        __HAL_RCC_TIM6_FORCE_RESET();
        __HAL_RCC_TIM6_RELEASE_RESET();
        __HAL_RCC_TIM6_CLK_DISABLE();
        HAL_NVIC_DisableIRQ(TIM6_DAC_IRQn);
    }
}

void HAL_I2C_MspInit(I2C_HandleTypeDef *hi2c) {
    if (hi2c->Instance == I2C1) {
        __HAL_RCC_GPIOB_CLK_ENABLE();
        __HAL_RCC_I2C1_CLK_ENABLE();

        GPIO_InitTypeDef GPIO_InitStruct = {0};
        GPIO_InitStruct.Pin       = GPIO_PIN_6 | GPIO_PIN_7;
        GPIO_InitStruct.Mode      = GPIO_MODE_AF_OD;
        GPIO_InitStruct.Pull      = GPIO_PULLUP;
        GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
        GPIO_InitStruct.Alternate = GPIO_AF4_I2C1;
        HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
    }
}

void HAL_I2C_MspDeInit(I2C_HandleTypeDef *hi2c) {
    if (hi2c->Instance == I2C1) {
        __HAL_RCC_I2C1_FORCE_RESET();
        __HAL_RCC_I2C1_RELEASE_RESET();
        __HAL_RCC_I2C1_CLK_DISABLE();
        HAL_GPIO_DeInit(GPIOB, GPIO_PIN_6 | GPIO_PIN_7);
    }
}

void HAL_SD_MspInit(SD_HandleTypeDef *hsd) {
    if (hsd->Instance == SDIO) {
        __HAL_RCC_SDIO_CLK_ENABLE();
        __HAL_RCC_DMA2_CLK_ENABLE();
        __HAL_RCC_GPIOC_CLK_ENABLE();
        __HAL_RCC_GPIOD_CLK_ENABLE();

        GPIO_InitTypeDef GPIO_InitStruct = {0};
        GPIO_InitStruct.Pin       = GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12;
        GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
        GPIO_InitStruct.Pull      = GPIO_PULLUP;
        GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
        GPIO_InitStruct.Alternate = GPIO_AF12_SDIO;
        HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

        GPIO_InitStruct.Pin       = GPIO_PIN_2;
        HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

        hdma_sdio_rx.Instance                 = DMA2_Stream3;
        hdma_sdio_rx.Init.Channel             = DMA_CHANNEL_4;
        hdma_sdio_rx.Init.Direction           = DMA_PERIPH_TO_MEMORY;
        hdma_sdio_rx.Init.PeriphInc           = DMA_PINC_DISABLE;
        hdma_sdio_rx.Init.MemInc              = DMA_MINC_ENABLE;
        hdma_sdio_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
        hdma_sdio_rx.Init.MemDataAlignment    = DMA_MDATAALIGN_WORD;
        hdma_sdio_rx.Init.Mode                = DMA_PFCTRL;
        hdma_sdio_rx.Init.Priority            = DMA_PRIORITY_VERY_HIGH;
        hdma_sdio_rx.Init.FIFOMode            = DMA_FIFOMODE_ENABLE;
        hdma_sdio_rx.Init.FIFOThreshold       = DMA_FIFO_THRESHOLD_FULL;
        hdma_sdio_rx.Init.MemBurst            = DMA_MBURST_INC4;
        hdma_sdio_rx.Init.PeriphBurst         = DMA_PBURST_INC4;
        HAL_DMA_Init(&hdma_sdio_rx);

        __HAL_LINKDMA(hsd, hdmarx, hdma_sdio_rx);
        HAL_NVIC_SetPriority(SDIO_IRQn, 5, 0);
        NVIC_EnableIRQ(SDIO_IRQn);
        HAL_NVIC_SetPriority(DMA2_Stream3_IRQn, 5, 0);
        NVIC_EnableIRQ(DMA2_Stream3_IRQn);
    }
}

void HAL_SD_MspDeInit(SD_HandleTypeDef *hsd) {
    if (hsd->Instance == SDIO) {
        __HAL_RCC_SDIO_FORCE_RESET();
        __HAL_RCC_SDIO_RELEASE_RESET();
        __HAL_RCC_SDIO_CLK_DISABLE();

        HAL_DMA_DeInit(hsd->hdmarx);
        NVIC_DisableIRQ(SDIO_IRQn);
        NVIC_DisableIRQ(DMA2_Stream3_IRQn);

        HAL_GPIO_DeInit(GPIOC, GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12);
        HAL_GPIO_DeInit(GPIOD, GPIO_PIN_2);
    }
}
```

## **5.3 Minimal Read-Only FatFs Configuration (`ffconf.h`)**

```
#ifndef FFCONF_DEF
#define FFCONF_DEF 86604

#define FF_FS_READONLY     1
#define FF_FS_MINIMIZE     2
#define FF_USE_FIND        0
#define FF_USE_MKFS        0
#define FF_USE_FASTSEEK    0
#define FF_USE_EXPAND      0
#define FF_USE_CHMOD       0
#define FF_USE_LABEL       0
#define FF_USE_FORWARD     0
#define FF_USE_STRFUNC     0
#define FF_PRINT_LLI       0
#define FF_PRINT_FLOAT     0
#define FF_STRF_ENCODE     0

#define FF_CODE_PAGE       437
#define FF_USE_LFN         0
#define FF_MAX_LFN         255
#define FF_LFN_UNICODE     0
#define FF_LFN_BUF         255
#define FF_SFN_BUF         12

#define FF_FS_RPATH        0
#define FF_VOLUMES         1
#define FF_STR_VOLUME_ID   0
#define FF_MULTI_PARTITION 0
#define FF_USE_TRIM        0
#define FF_FS_NOFSINFO     0

#define FF_FS_TINY         0
#define FF_FS_EXFAT        0
#define FF_FS_NORTC        1
#define FF_NORTC_MON       1
#define FF_NORTC_MDAY      1
#define FF_NORTC_YEAR      2025

#define FF_FS_NOCHECKSUM   0
#define FF_FS_LOCK         0
#define FF_FS_REENTRANT    0
#define FF_FS_TIMEOUT      1000
#define FF_SYNC_t          HANDLE

#define FF_MAX_SS          512
#define FF_MIN_SS          512

#endif
```

## **5.4 DMA-Based FatFs Disk I/O Driver (`sd_diskio.c`)**

```
#include "diskio.h"
#include "stm32f4xx_hal.h"

extern SD_HandleTypeDef hsd;
static volatile DSTATUS Stat = STA_NOINIT;

DSTATUS disk_status(BYTE pdrv) {
    if (pdrv != 0) return STA_NOINIT;
    return Stat;
}

DSTATUS disk_initialize(BYTE pdrv) {
    if (pdrv != 0) return STA_NOINIT;
    if (HAL_SD_GetCardState(&hsd) == HAL_SD_CARD_TRANSFER) {
        Stat &= ~STA_NOINIT;
    } else {
        Stat = STA_NOINIT;
    }
    return Stat;
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count) {
    if (pdrv != 0 || !count) return RES_PARERR;
    if (Stat & STA_NOINIT) return RES_NOTRDY;

    if (HAL_SD_ReadBlocks_DMA(&hsd, (uint8_t *)buff, (uint32_t)sector, count) != HAL_OK) {
        return RES_ERROR;
    }

    uint32_t timeout = HAL_GetTick() + 1000;
    while (HAL_SD_GetCardState(&hsd) != HAL_SD_CARD_TRANSFER) {
        if (HAL_GetTick() > timeout) return RES_ERROR;
    }

    SCB_InvalidateDCache_by_Addr((uint32_t *)buff, count * 512);
    return RES_OK;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count) {
    (void)pdrv; (void)buff; (void)sector; (void)count;
    return RES_WRPRT;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff) {
    if (pdrv != 0) return RES_PARERR;
    if (Stat & STA_NOINIT) return RES_NOTRDY;

    DRESULT res = RES_ERROR;
    switch (cmd) {
        case CTRL_SYNC:
            res = RES_OK;
            break;
        case GET_SECTOR_COUNT:
            *(LBA_t *)buff = hsd.SdCard.BlockNbr;
            res = RES_OK;
            break;
        case GET_SECTOR_SIZE:
            *(WORD *)buff = 512;
            res = RES_OK;
            break;
        case GET_BLOCK_SIZE:
            *(DWORD *)buff = hsd.SdCard.LogBlockSize / 512;
            res = RES_OK;
            break;
        default:
            res = RES_PARERR;
            break;
    }
    return res;
}
```

## **5.5 SDIO & DMA Interrupt Handlers (`stm32f4xx_it.c`)**

```
#include "stm32f4xx_hal.h"

#define STATUS_LED_PIN            GPIO_PIN_2

typedef enum {
    LED_STATE_OFF = 0,
    LED_STATE_PROGRAMMING,
    LED_STATE_RECOVERING,
    LED_STATE_PANIC
} LedState_t;

extern SD_HandleTypeDef   hsd;
extern DMA_HandleTypeDef  hdma_sdio_rx;
extern volatile LedState_t g_led_state;
extern volatile uint8_t    g_panic_blink_count;

void SysTick_Handler(void) {
    HAL_IncTick();
}

void SDIO_IRQHandler(void) {
    HAL_SD_IRQHandler(&hsd);
}

void DMA2_Stream3_IRQHandler(void) {
    HAL_DMA_IRQHandler(&hdma_sdio_rx);
}

__attribute__((section(".RamFunc"))) void TIM6_DAC_IRQHandler(void) {
    if (TIM6->SR & TIM_SR_UIF) {
        TIM6->SR = ~TIM_SR_UIF;

        static uint16_t tick_counter = 0;
        tick_counter++;

        switch (g_led_state) {
            case LED_STATE_OFF:
                GPIOB->BSRR = (uint32_t)STATUS_LED_PIN << 16;
                tick_counter = 0;
                break;

            case LED_STATE_PROGRAMMING:
                /* 600 ms ON (4 ticks), 600 ms OFF (4 ticks) = 8 ticks period (~0.8 Hz) */
                if ((tick_counter % 8) < 4) {
                    GPIOB->BSRR = STATUS_LED_PIN;
                } else {
                    GPIOB->BSRR = (uint32_t)STATUS_LED_PIN << 16;
                }
                break;

            case LED_STATE_RECOVERING:
                /* 150 ms ON, 150 ms OFF, 150 ms ON, 900 ms OFF = 9 ticks (1350 ms) cycle */
                {
                    uint16_t phase = tick_counter % 9;
                    if (phase == 0 || phase == 2) {
                        GPIOB->BSRR = STATUS_LED_PIN;
                    } else {
                        GPIOB->BSRR = (uint32_t)STATUS_LED_PIN << 16;
                    }
                }
                break;

            case LED_STATE_PANIC:
                {
                    uint8_t count = g_panic_blink_count;
                    uint16_t pulse_ticks = (uint16_t)count * 2;
                    uint16_t total_ticks = pulse_ticks + 10; /* 10 ticks = 1500 ms dark pause */
                    uint16_t phase = tick_counter % total_ticks;
                    if (phase < pulse_ticks) {
                        if ((phase % 2) == 0) {
                            GPIOB->BSRR = STATUS_LED_PIN;
                        } else {
                            GPIOB->BSRR = (uint32_t)STATUS_LED_PIN << 16;
                        }
                    } else {
                        GPIOB->BSRR = (uint32_t)STATUS_LED_PIN << 16;
                    }
                }
                break;
        }
    }
}
```

## **5.6 Bootloader Linker Script (`STM32F407ZETx_BOOT.ld`)**

```
ENTRY(Reset_Handler)

_estack = ORIGIN(RAM) + LENGTH(RAM);
_Min_Heap_Size = 0x200;
_Min_Stack_Size = 0x400;

MEMORY
{
  RAM   (xrw) : ORIGIN = 0x20000000, LENGTH = 128K
  CCM   (xrw) : ORIGIN = 0x10000000, LENGTH = 64K
  FLASH  (rx) : ORIGIN = 0x08000000, LENGTH = 64K
}

SECTIONS
{
  .isr_vector :
  {
    . = ALIGN(4);
    KEEP(*(.isr_vector))
    . = ALIGN(4);
  } >FLASH

  .text :
  {
    . = ALIGN(4);
    *(.text)
    *(.text*)
    *(.glue_7)
    *(.glue_7t)
    *(.eh_frame)
    KEEP (*(.init))
    KEEP (*(.fini))
    . = ALIGN(4);
    _etext = .;
  } >FLASH

  .rodata :
  {
    . = ALIGN(4);
    *(.rodata)
    *(.rodata*)
    . = ALIGN(4);
  } >FLASH

  .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) } >FLASH
  .ARM : {
    __exidx_start = .;
    *(.ARM.exidx*)
    __exidx_end = .;
  } >FLASH

  _sidata = LOADADDR(.data);

  .data :
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data)
    *(.data*)
    *(.RamFunc)
    *(.RamFunc*)
    . = ALIGN(4);
    _edata = .;
  } >RAM AT> FLASH

  .bss :
  {
    . = ALIGN(4);
    _sbss = .;
    __bss_start__ = _sbss;
    *(.bss)
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
    __bss_end__ = _ebss;
  } >RAM

  ._user_heap_stack :
  {
    . = ALIGN(8);
    PROVIDE ( end = . );
    PROVIDE ( _end = . );
    . = . + _Min_Heap_Size;
    . = . + _Min_Stack_Size;
    . = ALIGN(8);
  } >RAM
}
```

# **6\. Main Application & Build Toolchain Integration**

## **6.1 Application Linker Script (`STM32F407ZETx_FLASH.ld`)**

d  
ENTRY(Reset\_Handler)

\_estack \= ORIGIN(RAM) \+ LENGTH(RAM);  
\_Min\_Heap\_Size \= 0x400;  
\_Min\_Stack\_Size \= 0x800;

MEMORY  
{  
RAM   (xrw) : ORIGIN \= 0x20000000, LENGTH \= 128K  
CCM   (xrw) : ORIGIN \= 0x10000000, LENGTH \= 64K  
FLASH  (rx) : ORIGIN \= 0x08010000, LENGTH \= 960K  
}

SECTIONS  
{  
.isr\_vector :  
{  
. \= ALIGN(4);  
KEEP(\*(.isr\_vector))  
. \= ALIGN(4);  
} \>FLASH

.app\_header 0x08010200 :  
{  
. \= ALIGN(4);  
KEEP(\*(.app\_header))  
. \= ALIGN(4);  
} \>FLASH

.text :  
{  
. \= ALIGN(4);  
\*(.text)  
*(.text*)  
\*(.rodata)  
*(.rodata*)  
. \= ALIGN(4);  
\_etext \= .;  
} \>FLASH

\_sidata \= LOADADDR(.data);

.data :  
{  
. \= ALIGN(4);  
\_sdata \= .;  
\*(.data)  
*(.data*)  
. \= ALIGN(4);  
\_edata \= .;  
} \>RAM AT\> FLASH

.bss :  
{  
. \= ALIGN(4);  
\_sbss \= .;  
\*(.bss)  
*(.bss*)  
\*(COMMON)  
. \= ALIGN(4);  
\_ebss \= .;  
} \>RAM

.\_user\_heap\_stack :  
{  
. \= ALIGN(8);  
. \= . \+ \_Min\_Heap\_Size;  
. \= . \+ \_Min\_Stack\_Size;  
. \= ALIGN(8);  
} \>RAM  
}

````

### 6.2 Application Header (`version.c`)

```c
#include <stdint.h>

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint32_t version;
    uint32_t reserved[2];
} AppHeader_t;

/* Positioned cleanly at 0x08010200 via .app_header linker section */
__attribute__((section(".app_header"), used))
const AppHeader_t g_app_header = {
    .magic    = 0x50554441U, /* 'ADUP' */
    .version  = 0x00030000U, /* v3.0.0 */
    .reserved = {0xFFFFFFFFU, 0xFFFFFFFFU}
};
````

## **6.3 Packaging Script (`pack_firmware.py`)**

```py
#!/usr/bin/env python3
import sys
import struct
import binascii

EXPECTED_CHIP_ID = 0x00000413

def stm32_crc32(data: bytes) -> int:
    crc = 0xFFFFFFFF
    padding = (4 - (len(data) % 4)) % 4
    data_padded = data + (b'\xFF' * padding)
    for i in range(0, len(data_padded), 4):
        word = struct.unpack('<I', data_padded[i:i+4])[0]
        crc ^= word
        for _ in range(32):
            if crc & 0x80000000:
                crc = ((crc << 1) ^ 0x04C11DB7) & 0xFFFFFFFF
            else:
                crc = (crc << 1) & 0xFFFFFFFF
    return crc

def pack_firmware(bin_path: str, out_path: str, version_str: str):
    parts = version_str.split('.')
    major, minor, patch = int(parts[0]), int(parts[1]), int(parts[2])
    version_encoded = (major << 16) | (minor << 8) | patch

    with open(bin_path, 'rb') as f:
        payload = f.read()

    crc_val = stm32_crc32(payload)
    trailer = struct.pack('<III', EXPECTED_CHIP_ID, version_encoded, crc_val)

    with open(out_path, 'wb') as f:
        f.write(payload)
        f.write(trailer)

    print(f"[PACK] Ingested: {len(payload)} bytes")
    print(f"[PACK] Target Version: {major}.{minor}.{patch} (Packed: 0x{version_encoded:08X})")
    print(f"[PACK] Computed CRC32: 0x{crc_val:08X}")
    print(f"[PACK] Output Generated: {out_path} ({len(payload) + 12} bytes)")

if __name__ == '__main__':
    if len(sys.argv) < 4:
        print("Usage: pack_firmware.py <input.bin> <output.upd> <Major.Minor.Patch>")
        sys.exit(1)
    pack_firmware(sys.argv[1], sys.argv[2], sys.argv[3])
```

## **6.4 Build Automation (`Makefile`)**

e  
CC \= arm-none-eabi-gcc  
OBJCOPY \= arm-none-eabi-objcopy  
CFLAGS \= \-mcpu=cortex-m4 \-mthumb \-mfpu=fpv4-sp-d16 \-mfloat-abi=hard \-Os \-Wall  
LDFLAGS \= \-TSTM32F407ZETx\_FLASH.ld \-Wl,--gc-sections

APP\_SRCS \= main.c version.c boot\_status.c stm32f4xx\_hal.c  
VERSION \= 3.0.0

all: app.bin firmware.upd

app.elf: \$(APP\_SRCS)  
\$(CC) \$(CFLAGS) \$(LDFLAGS) \-o \$@ \$^

app.bin: app.elf  
\$(OBJCOPY) \-O binary \$\< \$@

firmware.upd: app.bin pack\_firmware.py  
python3 pack\_firmware.py app.bin firmware.upd \$(VERSION)

clean:  
rm \-f \*.elf \*.bin \*.upd

```
#include "stm32f4xx_hal.h"
#include <stdbool.h>
#include <stdint.h>

#define EEPROM_BLOCK0_ADDR   0x50
#define EEPROM_USER_BASE     0x51
#define EEPROM_TIMEOUT       100

extern I2C_HandleTypeDef hi2c1;

typedef enum {
    BOOT_DIAG_OK              = 0x00000000U,
    BOOT_DIAG_SD_MOUNT_ERR    = 0xDEAD0001U,
    BOOT_DIAG_FILE_IO_ERR     = 0xDEAD0002U,
    BOOT_DIAG_CHIP_ID_ERR     = 0xDEAD0003U,
    BOOT_DIAG_CRC_FAIL        = 0xDEAD0004U,
    BOOT_DIAG_FLASH_ERASE_ERR = 0xDEAD0005U,
    BOOT_DIAG_FLASH_WRITE_ERR = 0xDEAD0006U,
    BOOT_DIAG_EEPROM_IO_ERR   = 0xDEAD0007U,
    BOOT_DIAG_CORRUPT_APP_ERR = 0xDEAD0008U,
    BOOT_DIAG_RECOVERING      = 0xDEAD0009U
} BootDiagCode_t;

uint32_t Check_Bootloader_Status(void) {
    __HAL_RCC_PWR_CLK_ENABLE();
    HAL_PWR_EnableBkUpAccess();
    uint32_t last_status = RTC->BKP0R;
    RTC->BKP0R = 0x00000000U; /* Clear diagnostic latch upon read */
    return last_status;
}

static uint8_t App_CRC8(const uint8_t *data, size_t len) {
    uint8_t crc = 0x00;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t j = 0; j < 8; j++) {
            crc = (crc & 0x80) ? ((crc << 1) ^ 0x07) : (crc << 1);
        }
    }
    return crc;
}

bool App_AcknowledgeSuccessfulBoot(void) {
    uint8_t page[16];
    if (HAL_I2C_Mem_Read(&hi2c1, (EEPROM_BLOCK0_ADDR << 1), 0x00, I2C_MEMADD_SIZE_8BIT, page, 16, EEPROM_TIMEOUT) != HAL_OK) {
        return false;
    }

    if (page[0] == 0xA5 && page[1] == 0x02) {
        page[1] = 0x00;
        page[5] = App_CRC8(page, 5);
        if (HAL_I2C_Mem_Write(&hi2c1, (EEPROM_BLOCK0_ADDR << 1), 0x00, I2C_MEMADD_SIZE_8BIT, page, 16, EEPROM_TIMEOUT) != HAL_OK) {
            return false;
        }
        return (HAL_I2C_IsDeviceReady(&hi2c1, (EEPROM_BLOCK0_ADDR << 1), 100, EEPROM_TIMEOUT) == HAL_OK);
    }
    return true;
}

bool App_WriteConfigBlock(uint8_t block_idx, uint8_t offset, const uint8_t *data, uint16_t len) {
    if (block_idx < 1 || block_idx > 7) return false;
    uint16_t dev_addr = (EEPROM_BLOCK0_ADDR + block_idx) << 1;

    while (len > 0) {
        uint8_t bytes_in_page = 16 - (offset % 16);
        uint8_t chunk = (len > bytes_in_page) ? bytes_in_page : len;

        if (HAL_I2C_Mem_Write(&hi2c1, dev_addr, offset, I2C_MEMADD_SIZE_8BIT, (uint8_t *)data, chunk, EEPROM_TIMEOUT) != HAL_OK) {
            return false;
        }
        if (HAL_I2C_IsDeviceReady(&hi2c1, dev_addr, 100, EEPROM_TIMEOUT) != HAL_OK) {
            return false;
        }

        offset += chunk;
        data += chunk;
        len -= chunk;
    }
    return true;
}

bool App_ReadConfigBlock(uint8_t block_idx, uint8_t offset, uint8_t *data_out, uint16_t len) {
    if (block_idx < 1 || block_idx > 7) return false;
    uint16_t dev_addr = (EEPROM_BLOCK0_ADDR + block_idx) << 1;
    return (HAL_I2C_Mem_Read(&hi2c1, dev_addr, offset, I2C_MEMADD_SIZE_8BIT, data_out, len, EEPROM_TIMEOUT) == HAL_OK);
}
```

# **7\. Hardware & Implementation Checklist**

- [ ] **Physical Bus Segregation:** Confirm `I2C1` routing strictly on **PB6 (SCL) and PB7 (SDA)** (shared with `J6` expansion via `U6` `USBLC6-2SC6`), Status LED on **PB2**, and mechanical Card Detect on **PC7 (MCU\_SD\_DET)** are electrically and physically isolated from SDIO high-speed signals (`PC8`-`PC12`, `PD2`).  
- [ ] **BOOT1 / PB2 Hardware Pinning Verification:** Validate that **PB2 (BOOT1)** operates safely as an active-high Status LED output. The STM32F407 only samples BOOT1 at hardware reset when BOOT0 \= 1; under normal boot from Main Flash Memory (BOOT0 \= 0), BOOT1 is ignored. Furthermore, the external 330 Ω–1 kΩ series resistor and LED tied to GND act as a passive pull-down, guaranteeing PB2 remains low during system reset.  
- [ ] **Pull-Up Resistor Verification:** Validate that dual physical 4.7 kΩ pull-up resistors are installed on `I2C1_SCL` and `I2C1_SDA` connected to the 3.3V rail. Do not rely entirely on internal STM32 weak pull-ups (\~40 kΩ).  
- [ ] **Decoupling Topology:** Position a 100 nF ceramic X7R capacitor directly between Pin 5 (`VCC`) and Pin 2 (`GND`) of the 24LC16B within 3 mm of the component casing.  
- [ ] **Hardware Write Protect Pinning:** Verify that Pin 4 (`WP`) of the SOT-23-5 package is soldered directly to PCB ground to permit state byte updating.  
- [ ] **Multi-Block Device Addressing:** Confirm user configuration read/write routines dynamically advance across the physical device IDs (`0x51`–`0x57`) when crossing 256-byte internal boundary allocations.  
- [ ] **ACK Polling Implementation:** Verify that all EEPROM write transitions utilize hardware ACK polling (`HAL_I2C_IsDeviceReady`) to accommodate the 5 ms internal programming delay.  
- [ ] **Vector Table Relocation:** Confirm the main user application executes `SCB->VTOR = 0x08010000;` within its startup sequence prior to unmasking global interrupts.  
- [ ] **DMA Alignment Bounds:** Verify that buffers allocated to `HAL_SD_ReadBlocks_DMA` are 32-bit aligned to avoid BusFault errors during DMA transfers.  
- [ ] **Card-Detect (CD) Topology & Filter Array:** Verify **PC7 (MCU\_SD\_DET)** is routed to Pin 9 (`SW_DETECT_1`) of the Molex **104031-0811** microSD connector with Pin 10 (`SW_DETECT_2`) tied to GND, pulled up to +3.3V via the internal 47 kohm pull-up (`R12`) on Pin 1 (`WP/CD`) of the ST **EMIF06-MSD02N16** integrated EMI/ESD filter (no external pull-up required), with Pin 2 (`RDAT3`) left `NC` per ST datasheet Figure 9.

