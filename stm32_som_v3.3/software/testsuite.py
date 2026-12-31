#!/usr/bin/env python3
"""
@file testsuite.py
@brief Automated build, flash, reboot, and USB-C CDC / OpenOCD SWD verification
       runner for the STM32 SOM v3.3r3 hardware testsuite.

Copyright (c) 2026 OpenAppt NZ Ltd / OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
Licensed under the MIT License (Attribution Required).
"""

import argparse
import glob
import os
import re
import struct
import subprocess
import sys
import tempfile
import time

try:
    import serial
except ImportError:
    serial = None

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
TESTSUITE_DIR = os.path.join(SCRIPT_DIR, "testsuite")

USB_VID = "0483"
USB_PID = "5740"

BEGIN_MARKER = "=== STM32_SOM_V3.3_TESTSUITE_BEGIN ==="
END_MARKER = "=== STM32_SOM_V3.3_TESTSUITE_END ==="

RESULT_RE = re.compile(r"^\[(PASS|FAIL|SKIP)\]\s+(\S+)(?::\s*(.*))?$")

CLK_FMT = "<IIIIBBBB"            # clock_status_t (20 bytes)
PERIPH_FMT = "<BBBBBBH"          # som_periph_report_t (8 bytes)
REPORT_FMT = "<II B3x III BB2x I HHH B1x II 3I BBBB HHHHH2x Ii B3x III B3x III BBBBB3x II BBBB BB2x"


def run_cmd(cmd, cwd=SCRIPT_DIR, timeout=60):
    """Run an external command and return (returncode, stdout, stderr)."""
    try:
        proc = subprocess.run(
            cmd,
            cwd=cwd,
            capture_output=True,
            text=True,
            timeout=timeout,
        )
        return proc.returncode, proc.stdout or "", proc.stderr or ""
    except FileNotFoundError:
        return 127, "", f"Command not found: {cmd[0]}"
    except subprocess.TimeoutExpired:
        return 124, "", f"Command timed out after {timeout}s: {' '.join(cmd)}"


def detect_target_via_stlink():
    """Auto-detect STM32F407 vs STM32F429 via st-info --chipid."""
    rc, out, err = run_cmd(["st-info", "--chipid"], timeout=10)
    if rc != 0:
        return None, (out + err).strip()
    m = re.search(r"0x([0-9a-fA-F]+)", out)
    if not m:
        return None, out.strip()
    chip_id = int(m.group(1), 16)
    if chip_id == 0x413:
        return "f407zet6", f"0x{chip_id:03X} (STM32F407)"
    if chip_id == 0x419:
        return "f429zgt6", f"0x{chip_id:03X} (STM32F429)"
    return None, f"Unsupported chip_id 0x{chip_id:03X}"


def detect_target_via_openocd():
    """Auto-detect STM32F407 vs STM32F429 via OpenOCD DBGMCU_IDCODE."""
    rc, out, err = run_cmd(
        [
            "openocd",
            "-f", "interface/stlink.cfg",
            "-f", "target/stm32f4x.cfg",
            "-c", 'init; echo [format "IDCODE=0x%08X" [mrw 0xE0042000]]; shutdown',
        ],
        timeout=15,
    )
    combined = out + "\n" + err
    m = re.search(r"IDCODE=0x([0-9a-fA-F]{8})", combined)
    if rc != 0 or not m:
        return None, combined.strip()
    idcode = int(m.group(1), 16)
    dev_id = idcode & 0xFFF
    if dev_id == 0x413:
        return "f407zet6", f"0x{dev_id:03X} (STM32F407, IDCODE=0x{idcode:08X})"
    if dev_id == 0x419:
        return "f429zgt6", f"0x{dev_id:03X} (STM32F429, IDCODE=0x{idcode:08X})"
    return None, f"Unsupported DEV_ID 0x{dev_id:03X}"


def find_som_cdc_port():
    """Find /dev/ttyACM* matching STM32 SOM USB VID:PID (0483:5740)."""
    for tty_path in sorted(glob.glob("/dev/ttyACM*")):
        tty_name = os.path.basename(tty_path)
        sys_dev = f"/sys/class/tty/{tty_name}/device"
        if not os.path.exists(sys_dev):
            continue
        cur = os.path.realpath(sys_dev)
        for _ in range(4):
            vid_file = os.path.join(cur, "idVendor")
            pid_file = os.path.join(cur, "idProduct")
            if os.path.isfile(vid_file) and os.path.isfile(pid_file):
                try:
                    vid = open(vid_file, "r", encoding="ascii").read().strip().lower()
                    pid = open(pid_file, "r", encoding="ascii").read().strip().lower()
                    if vid == USB_VID and pid == USB_PID:
                        return tty_path
                except OSError:
                    pass
                break
            cur = os.path.dirname(cur)
    return None


def wait_for_cdc_port(timeout_s=5.0, explicit_port=None):
    """Wait until the SOM USB-C CDC ACM port enumerates."""
    deadline = time.monotonic() + timeout_s
    while time.monotonic() < deadline:
        if explicit_port:
            if os.path.exists(explicit_port):
                return explicit_port
        else:
            port = find_som_cdc_port()
            if port:
                return port
        time.sleep(0.2)
    return None


def capture_report(port, timeout_s=8.0, rerun=False):
    """Open USB-C CDC port, request test report, and capture BEGIN..END block."""
    if serial is None:
        raise RuntimeError("pyserial is required (pip install pyserial)")

    lines = []
    in_report = False
    deadline = time.monotonic() + timeout_s

    with serial.Serial(port, baudrate=115200, timeout=0.25) as ser:
        time.sleep(0.2)
        ser.reset_input_buffer()
        ser.write(b"t" if rerun else b"r")
        ser.flush()

        last_prompt = time.monotonic()
        while time.monotonic() < deadline:
            raw = ser.readline()
            if not raw:
                if not in_report and (time.monotonic() - last_prompt) >= 1.5:
                    ser.write(b"r")
                    ser.flush()
                    last_prompt = time.monotonic()
                continue
            line = raw.decode("utf-8", errors="replace").strip()
            if not line:
                continue
            if BEGIN_MARKER in line:
                in_report = True
                lines = []
                continue
            if END_MARKER in line:
                return lines
            if in_report:
                lines.append(line)

    raise TimeoutError(f"Timed out waiting for testsuite report on {port}")


def get_elf_symbols(elf_path):
    """Extract global symbol addresses from ELF using arm-none-eabi-nm."""
    rc, out, err = run_cmd(["arm-none-eabi-nm", elf_path], timeout=10)
    if rc != 0:
        raise RuntimeError(f"arm-none-eabi-nm failed: {err}")
    syms = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) >= 3:
            try:
                syms[parts[2]] = int(parts[0], 16)
            except ValueError:
                pass
    return syms


def read_report_via_openocd(elf_path, require_sd=False):
    """Read g_testsuite_done, g_clk, g_som_report, and g_periph directly over OpenOCD SWD."""
    syms = get_elf_symbols(elf_path)
    for name in ("g_testsuite_done", "g_clk", "g_som_report", "g_periph"):
        if name not in syms:
            raise RuntimeError(f"Symbol {name} not found in {elf_path}")

    with tempfile.TemporaryDirectory(prefix="som_swd_") as tmp:
        done_bin = os.path.join(tmp, "done.bin")
        clk_bin = os.path.join(tmp, "clk.bin")
        rep_bin = os.path.join(tmp, "rep.bin")
        per_bin = os.path.join(tmp, "per.bin")

        cmds = (
            "init; "
            f"dump_image {done_bin} 0x{syms['g_testsuite_done']:08X} 4; "
            f"dump_image {clk_bin} 0x{syms['g_clk']:08X} {struct.calcsize(CLK_FMT)}; "
            f"dump_image {rep_bin} 0x{syms['g_som_report']:08X} {struct.calcsize(REPORT_FMT)}; "
            f"dump_image {per_bin} 0x{syms['g_periph']:08X} {struct.calcsize(PERIPH_FMT)}; "
            "shutdown"
        )
        rc, out, err = run_cmd(
            ["openocd", "-f", "interface/stlink.cfg", "-f", "target/stm32f4x.cfg", "-c", cmds],
            timeout=15,
        )
        if rc != 0:
            raise RuntimeError(f"OpenOCD dump_image failed:\n{out}\n{err}")

        done_val = struct.unpack("<I", open(done_bin, "rb").read())[0]
        clk = struct.unpack(CLK_FMT, open(clk_bin, "rb").read())
        rep = struct.unpack(REPORT_FMT, open(rep_bin, "rb").read())
        per = struct.unpack(PERIPH_FMT, open(per_bin, "rb").read())

    if done_val != 0x50415353:
        raise RuntimeError(f"Testsuite POST not finished yet (g_testsuite_done=0x{done_val:08X})")

    sysclk_hz, _, _, _, hse_ok, pll_ok, usb_clk_ok, _ = clk
    led_ok, eeprom_ok, sd_present, sd_init_ok, sd_read_ok, ws2812_swept, sd_mbr_sig = per

    # Unpack key fields from som_genuine_report_t
    dev_id = rep[9]
    rev_id = rep[10]
    flash_kb = rep[11]
    uid0, uid1, uid2 = rep[15], rep[16], rep[17]
    vdda_mv = rep[27]
    temp_c_x10 = rep[28]
    passed_checks = rep[-2]
    total_checks = rep[-1]

    info_lines = [
        f"MCU_DEV_ID=0x{dev_id:03X} REV_ID=0x{rev_id:04X} FLASH_KB={flash_kb} "
        f"UID=0x{uid2:08X}-0x{uid1:08X}-0x{uid0:08X} VDDA={vdda_mv}mV TEMP={temp_c_x10 / 10.0:.1f}C"
    ]
    results = []
    results.append(("PASS" if hse_ok else "FAIL", "CLOCK_HSE_16MHZ",
                    "16 MHz crystal Y1 oscillating" if hse_ok else "HSE failed (HSI fallback)"))
    results.append(("PASS" if (pll_ok and usb_clk_ok) else "FAIL", "CLOCK_PLL_168MHZ",
                    f"SYSCLK={sysclk_hz // 1000000}MHz PLL48=48MHz" if (pll_ok and usb_clk_ok) else "PLL lock failed"))
    sil_ok = total_checks > 0 and passed_checks == total_checks
    results.append(("PASS" if sil_ok else "FAIL", "SILICON_POST",
                    f"{passed_checks}/{total_checks} genuine STM32F4 core/memory/periph checks passed"))
    results.append(("SKIP", "USB_C_CDC", "Read via OpenOCD SWD (USB-C not attached)"))
    results.append(("PASS" if (led_ok and ws2812_swept) else "FAIL", "WS2812B_PB2",
                    "PB2 I/O OK + WS2812B R->G->B sweep complete" if (led_ok and ws2812_swept) else "PB2 readback mismatch"))
    results.append(("PASS" if eeprom_ok else "FAIL", "I2C1_EEPROM_24LC16B",
                    "PB6/PB7 scratch R/W/restore OK" if eeprom_ok else "No ACK or readback mismatch on 24LC16B"))
    if not sd_present:
        sd_status = "FAIL" if require_sd else "SKIP"
        sd_detail = "No card inserted (PC7 HIGH)" + (" (--require-sd enabled)" if require_sd else "")
        results.append((sd_status, "MICROSD_SDIO", sd_detail))
    elif sd_init_ok and sd_read_ok:
        results.append(("PASS", "MICROSD_SDIO", f"PC7 LOW, 4-bit SDIO Sector 0 read OK (sig=0x{sd_mbr_sig:04X})"))
    else:
        results.append(("FAIL", "MICROSD_SDIO", "4-bit SDIO Sector 0 read failed" if sd_init_ok else "4-bit SDIO init failed"))

    overall_ok = not any(s == "FAIL" for s, _, _ in results)
    return info_lines, results, overall_ok


def parse_report(lines, require_sd=False):
    """Parse structured report lines into (info_lines, results, passed_bool)."""
    info_lines = []
    results = []
    firmware_summary = None

    for line in lines:
        if line.startswith("INFO "):
            info_lines.append(line[5:])
            continue
        if line.startswith("SUMMARY:"):
            firmware_summary = line.split(":", 1)[1].strip().upper()
            continue
        m = RESULT_RE.match(line)
        if m:
            status, name, detail = m.group(1), m.group(2), (m.group(3) or "").strip()
            if require_sd and name == "MICROSD_SDIO" and status == "SKIP":
                status = "FAIL"
                detail = f"{detail} (--require-sd enabled)"
            results.append((status, name, detail))

    if not results:
        return info_lines, results, False

    any_fail = any(status == "FAIL" for status, _, _ in results)
    overall_ok = (not any_fail) and (firmware_summary == "PASS")
    return info_lines, results, overall_ok


def main():
    parser = argparse.ArgumentParser(
        description="Build, flash, reboot, and verify STM32 SOM v3.3r3 hardware testsuite."
    )
    parser.add_argument(
        "--target",
        choices=["auto", "f407zet6", "f429zgt6"],
        default="auto",
        help="Target MCU (default: auto via st-info / openocd)",
    )
    parser.add_argument(
        "--port",
        default=None,
        help="Explicit serial port (default: auto-detect USB VID 0483:5740)",
    )
    parser.add_argument("--no-build", action="store_true", help="Skip building testsuite firmware")
    parser.add_argument("--no-flash", action="store_true", help="Skip flashing/rebooting; query running SOM")
    parser.add_argument("--openocd", action="store_true", help="Force OpenOCD instead of st-flash")
    parser.add_argument("--swd-only", action="store_true", help="Read results over OpenOCD SWD without waiting for USB-C")
    parser.add_argument("--rerun", action="store_true", help="Command firmware to re-run all tests over USB-C")
    parser.add_argument("--require-sd", action="store_true", help="Treat missing microSD card ([SKIP]) as [FAIL]")
    parser.add_argument("--timeout", type=float, default=6.0, help="Timeout (s) for USB-C CDC before SWD fallback")
    args = parser.parse_args()

    use_openocd = args.openocd

    # 1. Determine target MCU
    target = args.target
    if target == "auto":
        if args.no_flash:
            target = "f429zgt6"
        else:
            detected, info = (None, "")
            if not use_openocd:
                detected, info = detect_target_via_stlink()
            if not detected:
                detected, info = detect_target_via_openocd()
                if detected:
                    use_openocd = True
            if not detected:
                print(f"[FAIL] Could not auto-detect MCU via ST-Link or OpenOCD: {info}")
                return 1
            target = detected
            print(f"[INFO] Detected target: {info} -> TARGET={target} ({'OpenOCD' if use_openocd else 'st-flash'})")

    flash_bin = os.path.join(TESTSUITE_DIR, "build", target, "testsuite_flash.bin")
    flash_elf = os.path.join(TESTSUITE_DIR, "build", target, "testsuite_flash.elf")

    # 2. Build testsuite firmware
    if not args.no_build:
        print(f"[STEP] Building testsuite for TARGET={target}...")
        rc, out, err = run_cmd(["make", "-C", TESTSUITE_DIR, f"TARGET={target}", "all"])
        if rc != 0:
            print("[FAIL] Build failed:")
            if out:
                print(out)
            if err:
                print(err)
            return 1
        print("[OK]   Build succeeded.")

    # 3. Flash and reboot SOM
    if not args.no_flash:
        print(f"[STEP] Flashing {os.path.basename(flash_elf if use_openocd else flash_bin)} and rebooting SOM...")
        if not use_openocd:
            rc, out, err = run_cmd(["st-flash", "--reset", "write", flash_bin, "0x08000000"], timeout=30)
            if rc != 0:
                print("[INFO] st-flash failed; falling back to OpenOCD...")
                use_openocd = True
        if use_openocd:
            cmd = [
                "openocd",
                "-f", "interface/stlink.cfg",
                "-f", "target/stm32f4x.cfg",
                "-c", f"program {flash_elf} verify reset exit",
            ]
            rc, out, err = run_cmd(cmd, timeout=30)
            if rc != 0:
                print("[FAIL] OpenOCD flashing failed:")
                if out:
                    print(out)
                if err:
                    print(err)
                return 1
        print("[OK]   Flashed and reset target.")
        # Allow boot POST + WS2812B 750ms R->G->B sweep to complete
        time.sleep(1.5)

    # 4. Capture report via USB-C CDC or fallback to OpenOCD SWD
    info_lines, results, overall_ok = [], [], False
    port = None if args.swd_only else wait_for_cdc_port(timeout_s=args.timeout, explicit_port=args.port)

    if port:
        print(f"[OK]   Connected to USB-C CDC {port}. Reading test report...")
        try:
            report_lines = capture_report(port, timeout_s=8.0, rerun=args.rerun)
            info_lines, results, overall_ok = parse_report(report_lines, require_sd=args.require_sd)
        except Exception as exc:
            print(f"[FAIL] Failed to capture USB-C CDC report: {exc}")
            return 1
    else:
        print("[INFO] No USB-C CDC port detected; reading live results via OpenOCD SWD...")
        try:
            info_lines, results, overall_ok = read_report_via_openocd(flash_elf, require_sd=args.require_sd)
        except Exception as exc:
            print(f"[FAIL] Failed to read SWD report via OpenOCD: {exc}")
            return 1

    # 5. Print PASS/FAIL verdict
    print("\n================ STM32 SOM v3.3r3 TESTSUITE REPORT ================")
    for info in info_lines:
        print(f"  {info}")
    print("-------------------------------------------------------------------")
    for status, name, detail in results:
        print(f"  [{status:4s}] {name:22s} {detail}")
    print("===================================================================")
    print(f"OVERALL VERDICT: {'PASS' if overall_ok else 'FAIL'}")

    return 0 if overall_ok else 1


if __name__ == "__main__":
    sys.exit(main())
