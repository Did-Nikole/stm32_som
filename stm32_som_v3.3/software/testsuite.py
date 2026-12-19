#!/usr/bin/env python3
"""
@file testsuite.py
@brief Automated build, flash, reboot, and USB-C CDC verification runner
       for the STM32 SOM v3.3r3 hardware testsuite.

Copyright (c) 2026 OpenAppt.com (Author: Nikole, Co-Author: Gemini)
Licensed under the MIT License (Attribution Required).
"""

import argparse
import glob
import os
import re
import subprocess
import sys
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


def find_som_cdc_port():
    """Find /dev/ttyACM* matching STM32 SOM USB VID:PID (0483:5740)."""
    for tty_path in sorted(glob.glob("/dev/ttyACM*")):
        tty_name = os.path.basename(tty_path)
        sys_dev = f"/sys/class/tty/{tty_name}/device"
        if not os.path.exists(sys_dev):
            continue
        real = os.path.realpath(sys_dev)
        # Walk up to parent USB device directory containing idVendor/idProduct
        cur = real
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


def wait_for_cdc_port(timeout_s=10.0, explicit_port=None):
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
        # Request report ('t' re-runs tests + prints report; 'r' prints boot report)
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
        help="Target MCU (default: auto via st-info)",
    )
    parser.add_argument(
        "--port",
        default=None,
        help="Explicit serial port (default: auto-detect USB VID 0483:5740)",
    )
    parser.add_argument(
        "--no-build",
        action="store_true",
        help="Skip building testsuite firmware",
    )
    parser.add_argument(
        "--no-flash",
        action="store_true",
        help="Skip flashing/rebooting; query an already-running SOM",
    )
    parser.add_argument(
        "--openocd",
        action="store_true",
        help="Flash via OpenOCD instead of st-flash",
    )
    parser.add_argument(
        "--rerun",
        action="store_true",
        help="Command firmware to re-run all tests instead of reading boot POST cache",
    )
    parser.add_argument(
        "--require-sd",
        action="store_true",
        help="Treat missing microSD card ([SKIP]) as [FAIL]",
    )
    parser.add_argument(
        "--timeout",
        type=float,
        default=12.0,
        help="Timeout in seconds for USB-C CDC enumeration and report capture",
    )
    args = parser.parse_args()

    # 1. Determine target MCU
    target = args.target
    if target == "auto":
        if args.no_flash:
            target = "f407zet6"
        else:
            detected, info = detect_target_via_stlink()
            if not detected:
                print(f"[FAIL] Could not auto-detect MCU via ST-Link: {info}")
                print("       Specify --target f407zet6 or --target f429zgt6 explicitly.")
                return 1
            target = detected
            print(f"[INFO] Detected ST-Link target: {info} -> TARGET={target}")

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
        print(f"[STEP] Flashing {os.path.basename(flash_bin)} and rebooting SOM...")
        if args.openocd:
            cmd = [
                "openocd",
                "-f", "interface/stlink.cfg",
                "-f", "target/stm32f4x.cfg",
                "-c", f"program {flash_elf} verify reset exit",
            ]
        else:
            cmd = ["st-flash", "--reset", "write", flash_bin, "0x08000000"]
        rc, out, err = run_cmd(cmd, timeout=30)
        if rc != 0:
            print("[FAIL] Flashing failed:")
            if out:
                print(out)
            if err:
                print(err)
            return 1
        print("[OK]   Flashed and reset target.")
        # Give USB host stack a moment to disconnect/re-enumerate
        time.sleep(1.0)

    # 4. Wait for USB-C CDC port and capture report
    print("[STEP] Waiting for SOM USB-C CDC console (/dev/ttyACM*)...")
    port = wait_for_cdc_port(timeout_s=args.timeout, explicit_port=args.port)
    if not port:
        print(f"[FAIL] No STM32 SOM USB-C CDC device ({USB_VID}:{USB_PID}) found within {args.timeout}s.")
        return 1
    print(f"[OK]   Connected to {port}. Reading test report...")

    try:
        report_lines = capture_report(port, timeout_s=args.timeout, rerun=args.rerun)
    except Exception as exc:
        print(f"[FAIL] Failed to capture testsuite report: {exc}")
        return 1

    # 5. Parse & print PASS/FAIL verdict
    info_lines, results, overall_ok = parse_report(report_lines, require_sd=args.require_sd)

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
