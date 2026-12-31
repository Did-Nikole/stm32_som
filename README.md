# STM32 SOM (System-on-Module) — REV 3.3r3

A compact, high-density **STM32F407 / STM32F429** System-on-Module (SOM) designed in KiCad 9, originally created as support hardware for a TTL computer project and now maintained as a standalone open-source hardware module.

![STM32 SOM v3.3r3 Isometric Render](stm32_som_v3.3/build/3d_iso.png)

| Top View | Bottom View |
| :---: | :---: |
| ![Top View](stm32_som_v3.3/build/3d_top.png) | ![Bottom View](stm32_som_v3.3/build/3d_bottom.png) |

---

## Hardware Highlights (`stm32_som_v3.3` — REV 3.3r3)

- **Pin-Compatible LQFP-144 MCUs:**
  - `STM32F407ZET6` (168 MHz Cortex-M4F, 512 KB Flash, 192 KB SRAM)
  - `STM32F429ZGT6` (180 MHz Cortex-M4F, 1 MB Flash, 256 KB SRAM)
- **High-Density 144-Pin Mezzanine Interface (`J1`):**
  - Amphenol `10147520-144-SHLF` (Hirose DF40C-144DS-0.4V compatible) exposing GPIO, power (`V5_RAW` input, regulated `V3V3` output), and USB OTG HS.
- **Dual USB Interfaces:**
  - **Onboard USB-C (`J2`, `USB_OTG_FS`):** Full-Speed Device / ROM DFU (`PA11`/`PA12` 90-ohm differential pair + `PA9` VBUS sense + `USBLC6-2P6` ESD protection).
  - **Mezzanine USB (`USB_OTG_HS`):** `PB14`/`PB15` routed as a 90-ohm differential pair to `J1.B65`/`J1.B66` with dedicated `GND` guard pins (`B64`, `B67`).
- **Onboard Storage & Non-Volatile Memory:**
  - **microSD Card Slot (`J5`, Molex `104031-0811`):** 4-bit SDIO (`PC8..PC12`, `PD2`) with mechanical card-detect (`PC7`) and `EMIF06-MSD02N16` EMI/ESD filter (`U4`).
  - **I2C EEPROM (`U5`, `24LC16BT-I/OT`):** 16 Kbit EEPROM on `I2C1` (`PB6`/`PB7`).
- **Expansion & Debug:**
  - **I2C1 Expansion Header (`J6`):** 4-pin JST-PH 2.0 mm (`B4B-PH-SM4-TB`) with `USBLC6-2P6` ESD protection (`U6`).
  - **Standardized SWD Header (`J4`):** 1x5 2.54 mm (`3V3`, `SWCLK`, `GND`, `SWDIO`, `NRST`).
  - **Power & Status:** `AP2112K-3.3` 3.3V LDO regulator, 16 MHz crystal (`Y1`), Reset & Boot tactile switches (`SW1`/`SW2`), and status LED on `PB2`.

---

## Repository Structure

```text
.
├── stm32_som_v3.3/          # Active REV 3.3r3 KiCad 9 project
│   ├── build/               # 3D renders, 2D PCB/schematic SVGs, ERC & DRC reports
│   ├── docs/                # Mezzanine pinout & SD-Card auto-updater architecture docs
│   ├── jig/                 # 3D-printable OpenSCAD & STL test/programming cradle
│   ├── production/          # JLCPCB BOM, CPL, Gerbers, and fabrication ZIP
│   └── software/            # Two-part firmware suite (testsuite + bootloader submodule + blinky)
│       ├── testsuite/       # Bare-metal SOM hardware self-test firmware
│       ├── bootloader/      # Git submodule (Did-Nikole/stm32_sdcard_bootloader)
│       ├── blinky/          # Placeholder main application (@ 0x08010000) + firmware.upd
│       ├── Makefile         # Unified build & flash orchestration
│       └── testsuite.py     # Automated build/flash/reboot/verify runner
├── libraries/               # Self-contained custom KiCad symbols, footprints & 3D models
├── archive/                 # Compressed archives of earlier hardware revisions
│   ├── stm32_som_v1.tar.gz  # Revision 1 archive
│   └── stm32_som_v3.tar.gz  # Revision 3 archive
├── tools/                   # Reusable utilities (e.g. KiCad 9 assembly reference PDF generator)
├── LICENSE                  # MIT License (attribution required)
└── README.md
```

---

## Documentation & Resources

- **Pinout Reference:** [stm32_som_v3.3/docs/MEZZANINE_PINOUT.md](stm32_som_v3.3/docs/MEZZANINE_PINOUT.md)
- **Firmware Auto-Updater Guide:** [STM32F407 SD-Card Auto-Updater v3.0](stm32_som_v3.3/docs/STM32F407%20SD-Card%20Auto-Updater%20(firmware.upd)%20Architecture%20%26%20Implementation%20Guide%20v3.0.md)
- **Test / Programming Jig:** [stm32_som_v3.3/jig/](stm32_som_v3.3/jig/) (OpenSCAD sources, `.stl` files, and assembly preview)
- **Manufacturing Files:** [stm32_som_v3.3/production/](stm32_som_v3.3/production/) (JLCPCB BOM/CPL & Gerbers)
- **Firmware Source:** [stm32_som_v3.3/software/](stm32_som_v3.3/software/)

---

## Cloning & Building Software

Clone with `--recursive` to fetch the `stm32_sdcard_bootloader` submodule:

```bash
git clone --recursive https://github.com/Did-Nikole/stm32_som.git
```

Build everything (`bootloader`, `blinky` + `firmware.upd`, and `testsuite`):

```bash
cd stm32_som_v3.3/software
make                    # Build all for STM32F407ZET6 (or TARGET=f429zgt6)
make all-targets        # Build all for both f407zet6 and f429zgt6
make flash-all          # Flash bootloader (0x08000000) + blinky (0x08010000)
python3 testsuite.py    # Build, flash, reboot, and verify SOM over USB-C CDC
```

---

## Opening in KiCad

All required custom symbols, footprints, and 3D models are bundled in `libraries/` and referenced relative to `${KIPRJMOD}/../libraries/`, so the project opens cleanly in **KiCad 9** out of the box:

```bash
kicad stm32_som_v3.3/stm32_som_v3.3.kicad_pro
```

---

## Archived Revisions

Earlier hardware revisions are preserved in `archive/` as compressed tarballs:
- `archive/stm32_som_v1.tar.gz` — Initial STM32 SOM v1 design
- `archive/stm32_som_v3.tar.gz` — STM32 SOM v3 design

---

## Credits & License

- **Company:** [OpenAppt NZ Ltd (OpenApptNZ.com)](https://OpenApptNZ.com)
- **Author:** Nikole
- **Co-Author:** Gemini

Licensed under the **MIT License (Attribution Required)** — see [LICENSE](LICENSE) for full terms. You must retain the copyright and attribution notice (`OpenAppt NZ Ltd / OpenApptNZ.com — Author: Nikole, Co-Author: Gemini`) in all copies, derivative works, and documentation.
