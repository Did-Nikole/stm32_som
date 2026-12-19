# STM32 SOM v3.3 (REV 3.3r3) Mezzanine & Connector Pinout

Authoritative pinout reference for `kicad/stm32_som_v3.3` (**REV 3.3r3**), extracted directly from `stm32_som_v3.3.kicad_pcb`.
Supported MCUs (100% pin-compatible LQFP-144):
- `STM32F407ZET6` (512 KB Flash, 192 KB SRAM)
- `STM32F429ZGT6` (1 MB Flash, 256 KB SRAM)

---

## 1. Key Revision 3.3r3 Highlights

- **USB OTG HS (Full-Speed Host/Device) on Mezzanine `J1`:**
  - `PB14` (`OTG_HS_DM`) and `PB15` (`OTG_HS_DP`) moved from `J1.A57` / `J1.B59` to adjacent pads **`J1.B65` (`/OTG_HS_D-`)** and **`J1.B66` (`/OTG_HS_D+`)**, routed as a 90-ohm differential pair on `In2.Cu` (`VCC`) with dedicated `GND` guard pins on **`J1.B64`** and **`J1.B67`**.
  - Legacy pads `J1.A57` and `J1.B59` are now **`NC`** (unconnected).
  - Carrier boards (such as `test_jig` `J9`) MUST NOT tie `B66` to `GND` (it was `GND` on older revisions; it is now `/OTG_HS_D+`).
- **Mechanical microSD Card-Detect (`MCU_SD_DET`) Moved to `PC7`:**
  - `MCU_SD_DET` moved from `PG15` to **`PC7`** (`U1.97`), keeping SD-card routing localized on the right edge of `U1`.
  - **`PG15`** (`U1.132`) is freed and reconnected to mezzanine **`J1.B29`**.
- **Onboard microSD Filter (`U4` `EMIF06-MSD02N16`):**
  - Pin 2 (`RDAT3`) is left **`NC`** per ST datasheet Figure 9 (mechanical card-detect mode).
  - MCU-side SDIO nets are named `/MCU_SD_D0` (`PC8`), `/MCU_SD_D1` (`PC9`), `/MCU_SD_D2` (`PC10`), `/MCU_SD_D3` (`PC11`), `/MCU_SD_CLK` (`PC12`), `/MCU_SD_CMD` (`PD2`), `/MCU_SD_DET` (`PC7`).
- **Onboard I2C1 Expansion (`J6` + `U6`):**
  - Added 4-pin JST-PH 2.0 mm header **`J6`** (`B4B-PH-SM4-TB`) on `I2C1` (`PB6` SCL / `PB7` SDA, shared with `U5` `24LC16B` EEPROM) protected by **`U6`** (`USBLC6-2SC6`) ESD array.
- **Standardized SWD Header (`J4`):**
  - Uses `stm32_swd:1x5_STM32_SWD_P2.54mm` (`1:3V3, 2:CLK, 3:GND, 4:DIO, 5:RST`).

---

## 2. Mezzanine Connector `J1` (144-Pin, Hirose DF40C-144DS-0.4V)

All 144 pads (`A1..A72`, `B1..B72`) as wired on `stm32_som_v3.3` **REV 3.3r3**:

| Pin # | Row A Net | Row A Notes | Row B Net | Row B Notes |
| :---: | :--- | :--- | :--- | :--- |
| 1 | `GND` | Ground | `GND` | Ground |
| 2 | `/PE2` | GPIO | `/PE4` | GPIO |
| 3 | `/PE3` | GPIO | `/PE5` | GPIO |
| 4 | `GND` | Ground | `/PC13` | GPIO / Tamper |
| 5 | `/PE6` | GPIO | `/PC15` | GPIO / OSC32_OUT |
| 6 | `/PC14` | GPIO / OSC32_IN | `/PF1` | GPIO / I2C2_SCL |
| 7 | `/PF0` | GPIO / I2C2_SDA | `GND` | Ground |
| 8 | `/PF2` | GPIO | `/PF4` | GPIO |
| 9 | `/PF3` | GPIO | `/PF5` | GPIO |
| 10 | `GND` | Ground | `/PF6` | GPIO |
| 11 | `/PF7` | GPIO | `/PF8` | GPIO |
| 12 | `/PF9` | GPIO | `/PF10` | GPIO |
| 13 | `/NRST` | System Reset (active low) | `GND` | Ground |
| 14 | `/PC2` | GPIO | `/PC3` | GPIO |
| 15 | `/PA1` | GPIO | `/PA2` | GPIO |
| 16 | `GND` | Ground | `/PA0` | GPIO / WKUP |
| 17 | `/PC0` | GPIO | `/PC1` | GPIO |
| 18 | `/PA3` | GPIO | `/PE1` | GPIO |
| 19 | `/PE0` | GPIO | `GND` | Ground |
| 20 | `/PB9` | GPIO | `/PB8` | GPIO |
| 21 | `/PA4` | GPIO | `/PA5` | GPIO |
| 22 | `GND` | Ground | `NC` | Reserved (onboard `PB7` I2C1_SDA) |
| 23 | `/PA6` | GPIO | `NC` | Reserved (onboard `PB6` I2C1_SCL) |
| 24 | `/PA7` | GPIO | `/PB5` | GPIO |
| 25 | `/PC4` | GPIO | `GND` | Ground |
| 26 | `/PC5` | GPIO | `/PB4` | GPIO |
| 27 | `/PB0` | GPIO | `/PB3` | GPIO / SWO |
| 28 | `GND` | Ground | `/PB1` | GPIO |
| 29 | `NC` | Reserved (formerly `PG15` SD_DET) | `/PG15` | GPIO (freed in REV 3.3r2+) |
| 30 | `/PF11` | GPIO | `/PG14` | GPIO |
| 31 | `/PF12` | GPIO | `GND` | Ground |
| 32 | `/PG13` | GPIO | `/PG12` | GPIO |
| 33 | `/PG11` | GPIO | `/PF13` | GPIO |
| 34 | `GND` | Ground | `/PG10` | GPIO |
| 35 | `/PF14` | GPIO | `/PG9` | GPIO |
| 36 | `/PF15` | GPIO | `/PD7` | GPIO |
| 37 | `/PG0` | GPIO | `GND` | Ground |
| 38 | `/PG1` | GPIO | `/PD6` | GPIO |
| 39 | `/PE7` | GPIO | `/PE8` | GPIO |
| 40 | `GND` | Ground | `/PD5` | GPIO |
| 41 | `/PE9` | GPIO | `/PD4` | GPIO |
| 42 | `/PD3` | GPIO | `NC` | Reserved (onboard `PD2` MCU_SD_CMD) |
| 43 | `/PD1` | GPIO | `GND` | Ground |
| 44 | `/PE10` | GPIO | `/PE11` | GPIO |
| 45 | `/PD0` | GPIO | `/PE12` | GPIO |
| 46 | `GND` | Ground | `NC` | Reserved (onboard `PC12` MCU_SD_CLK) |
| 47 | `/PE13` | GPIO | `NC` | Reserved (onboard `PC11` MCU_SD_D3) |
| 48 | `/PE14` | GPIO | `NC` | Reserved (onboard `PC10` MCU_SD_D2) |
| 49 | `/PE15` | GPIO | `GND` | Ground |
| 50 | `/PB10` | GPIO | `/PA15` | GPIO |
| 51 | `/PB11` | GPIO | `NC` | Reserved (onboard `PC8` MCU_SD_D0) |
| 52 | `GND` | Ground | `/PG8` | GPIO |
| 53 | `/PG7` | GPIO | `/PG4` | GPIO |
| 54 | `/PG3` | GPIO | `/PD14` | GPIO |
| 55 | `/PD13` | GPIO | `GND` | Ground |
| 56 | `/PD11` | GPIO | `/PD9` | GPIO |
| 57 | `NC` | Freed in REV 3.3r3 (was `PB14`) | `/PB13` | GPIO |
| 58 | `GND` | Ground | `/PB12` | GPIO |
| 59 | `/PD8` | GPIO | `NC` | Freed in REV 3.3r3 (was `PB15`) |
| 60 | `/PD12` | GPIO | `/PD10` | GPIO |
| 61 | `/PD15` | GPIO | `GND` | Ground |
| 62 | `/PG5` | GPIO | `/PG2` | GPIO |
| 63 | `/PC6` | GPIO | `/PG6` | GPIO |
| 64 | `GND` | Ground | `GND` | USB2 GND Guard (REV 3.3r3) |
| 65 | `/PA8` | GPIO / MCO1 | `/OTG_HS_D-` | `PB14` USB OTG HS D- (90-ohm pair) |
| 66 | `/PA10` | GPIO / OTG_FS_ID | `/OTG_HS_D+` | `PB15` USB OTG HS D+ (90-ohm pair) |
| 67 | `GND` | Ground | `GND` | USB2 GND Guard (REV 3.3r3) |
| 68 | `V3V3` | +3.3V Regulated Output | `GND` | Ground |
| 69 | `V3V3` | +3.3V Regulated Output | `V3V3` | +3.3V Regulated Output |
| 70 | `GND` | Ground | `GND` | Ground |
| 71 | `V5_RAW` | +5V Power Input | `V5_RAW` | +5V Power Input |
| 72 | `V5_RAW` | +5V Power Input | `V5_RAW` | +5V Power Input |

---

## 3. Onboard Connectors & Reserved MCU Pins

### `J2` - USB-C Full-Speed Device / DFU (`USB_OTG_FS`)
- `PA11` (`USB_DM`), `PA12` (`USB_DP`) - 90-ohm differential pair with ESD protection
- `PA9` (`USB_VBUS_SENSE`) - VBUS detection for AN4879 ROM DFU

### `J4` - SWD Debug Header (`stm32_swd:1x5_STM32_SWD_P2.54mm`)
| Pin | Label | Net / MCU Pin |
| :---: | :---: | :--- |
| 1 | `3V3` | `V3V3` (Target VDD reference) |
| 2 | `CLK` | `PA14` (`SWCLK`) |
| 3 | `GND` | `GND` |
| 4 | `DIO` | `PA13` (`SWDIO`) |
| 5 | `RST` | `/NRST` |

### `J5` - microSD Card Slot (Molex `104031-0811`) + `U4` (`EMIF06-MSD02N16`)
- `PC8` (`/MCU_SD_D0`), `PC9` (`/MCU_SD_D1`), `PC10` (`/MCU_SD_D2`), `PC11` (`/MCU_SD_D3`)
- `PC12` (`/MCU_SD_CLK`), `PD2` (`/MCU_SD_CMD`)
- `PC7` (`/MCU_SD_DET`) - Active-low mechanical card-detect switch (pulled up to `V3V3` via internal 47k resistor `R12` inside `U4` `EMIF06-MSD02N16`)
- `U4` Pin 2 (`RDAT3`) is `NC` per ST datasheet Figure 9.

### `J6` - I2C1 Expansion Header (`B4B-PH-SM4-TB`, JST-PH 2.0 mm) + `U6` (`USBLC6-2SC6`)
Shared with onboard `U5` (`24LC16BT-I/OT`, 7-bit addresses `0x50..0x57`; avoid address collisions when attaching OLEDs or external I2C peripherals).

| Pin | Net | Notes |
| :---: | :--- | :--- |
| 1 | `GND` | Ground |
| 2 | `V3V3` | +3.3V rail |
| 3 | `/I2C1_SDA` | `PB7` (4.7k onboard pull-up + `U6` ESD) |
| 4 | `/I2C1_SCL` | `PB6` (4.7k onboard pull-up + `U6` ESD) |

### Onboard Status LED & Boot
- `PB2` (`BOOT1`) - Onboard active-high Status LED (330 ohm series resistor to GND).
