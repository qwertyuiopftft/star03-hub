#!/usr/bin/env python3
"""
Star03 OSU CFW Flasher v0.5.2

Safe, guided flasher for the XP-Pen Star 03 v2 / UGEE M708 V2 family
(PIC32MX230F128H, USB 28BD:0907, firmware UG901_BPU1006_V11).

It uses the bundled NiceAesth xppen-tools binary for the actual DFU
communication. The bootloader and calibration pages are never written.

This tool is intentionally conservative:
  * verifies the target MCU DEVID before flashing
  * verifies the SHA256 of every firmware image
  * verifies the flashed CRC through xppen-tools
  * offers stock/v10 rollback
"""

from __future__ import annotations

import argparse
import hashlib
import json
import platform
import queue
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

APP = "Star03 OSU CFW Flasher"
VERSION = "0.5.2"
ROOT = Path(__file__).resolve().parent
FIRMWARE_DIR = ROOT / "firmware"
BIN_DIR = ROOT / "bin"
BACKUP_DIR = ROOT / "backups"

RUNTIME_PID = "0907"
BOOT_PID = "1227"
TARGET_DEVID = 0x26A02053
TARGET_MCU = "PIC32MX230F128H"
TARGET_FW_PREFIX = "UG901_BPU1006"


# --------------------------------------------------------------------------
# small helpers
# --------------------------------------------------------------------------

def color(text: str, code: str) -> str:
    if not sys.stdout.isatty() or platform.system() == "Windows":
        return text
    return f"\033[{code}m{text}\033[0m"


def info(text: str) -> None:
    print(color("[*] ", "36") + text)


def ok(text: str) -> None:
    print(color("[OK] ", "32") + text)


def warn(text: str) -> None:
    print(color("[!] ", "33") + text)


def fail(text: str) -> None:
    print(color("[ERR] ", "31") + text, file=sys.stderr)


def pause(prompt: str = "Press Enter to continue...") -> None:
    try:
        input(prompt)
    except EOFError:
        pass


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


# --------------------------------------------------------------------------
# platform / binary discovery
# --------------------------------------------------------------------------

def platform_subdir() -> str:
    system = platform.system()
    machine = platform.machine().lower()
    if system == "Windows":
        return "windows-x64"
    if system == "Darwin":
        return "macos-universal"
    if system == "Linux":
        if machine in ("x86_64", "amd64"):
            return "linux-x64"
        raise RuntimeError(f"Unsupported Linux architecture: {machine}")
    raise RuntimeError(f"Unsupported platform: {system} {machine}")


def tool_path() -> Path:
    sub = platform_subdir()
    name = "xppen-tools.exe" if platform.system() == "Windows" else "xppen-tools"
    path = BIN_DIR / sub / name
    if not path.exists():
        raise RuntimeError(
            f"Bundled xppen-tools not found: {path}\n"
            "The release folder looks incomplete."
        )
    if platform.system() != "Windows":
        try:
            path.chmod(path.stat().st_mode | 0o111)
        except OSError:
            pass
    return path


TOOL = None  # initialized in main()


def run_tool(args, input_text=None, timeout=120, check=False):
    cmd = [str(TOOL)] + [str(a) for a in args]
    return subprocess.run(
        cmd,
        input=input_text,
        capture_output=True,
        text=True,
        encoding="utf-8", errors="replace",
        timeout=timeout,
        check=check,
    )


def combined_output(result) -> str:
    return (result.stdout or "") + (result.stderr or "")


def run_stream(args, timeout=120, input_text=None, echo=True, stop_condition=None):
    """
    Run xppen-tools while streaming its output. Works on Windows too
    (no select() on pipes). Returns (output, returncode, stopped_early).
    """
    cmd = [str(TOOL)] + [str(a) for a in args]
    proc = subprocess.Popen(
        cmd,
        stdin=subprocess.PIPE if input_text is not None else subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        encoding="utf-8", errors="replace",
        bufsize=1,
    )
    q = queue.Queue()

    def reader():
        try:
            for line in iter(proc.stdout.readline, ""):
                q.put(line)
        finally:
            q.put(None)

    threading.Thread(target=reader, daemon=True).start()
    if input_text is not None:
        try:
            proc.stdin.write(input_text)
            proc.stdin.close()
        except Exception:
            pass

    lines = []
    stopped_early = False
    deadline = time.time() + timeout if timeout else None
    while True:
        try:
            line = q.get(timeout=0.2)
        except queue.Empty:
            if proc.poll() is not None and q.empty():
                break
            if deadline and time.time() > deadline:
                warn("Command timed out; stopping it...")
                stopped_early = True
                proc.kill()
                break
            continue
        if line is None:
            break
        lines.append(line)
        if echo:
            print(line, end="")
        if stop_condition and stop_condition(line):
            stopped_early = True
            proc.kill()
            break
    try:
        proc.wait(timeout=5)
    except Exception:
        try:
            proc.kill()
        except Exception:
            pass
    return "".join(lines), proc.returncode, stopped_early


def enter_dfu(timeout=30, wait=15, message="Entering DFU bootloader..."):
    """Send the DFU magic request; tolerate xppen-tools waiting on re-enumeration."""
    info(message)
    try:
        r = run_tool(["dfu", "--runtime-pid", RUNTIME_PID], timeout=timeout)
        out = combined_output(r).strip()
        if out:
            print(out)
    except subprocess.TimeoutExpired:
        warn("dfu command timed out; checking whether the bootloader appeared...")
    return wait_for_state("dfu", wait)


# device detection / read-only info
# --------------------------------------------------------------------------

def device_state():
    """Return ('runtime'|'dfu'|'absent', output)."""
    try:
        r = run_tool(["info"], timeout=20)
    except Exception as exc:
        return "absent", str(exc)
    out = combined_output(r)
    low = out.lower()
    if "28bd:1227" in low or "bootloader:" in low or "boot state:" in low:
        return "dfu", out
    if "28bd:0907" in low or "runtime device:" in low:
        return "runtime", out
    return "absent", out


def parse_runtime_info(out: str) -> dict:
    data = {}
    m = re.search(r"Firmware:\s*(.+?)\s*$", out, re.MULTILINE)
    if m:
        data["firmware"] = m.group(1).strip()
    m = re.search(r"Tablet:\s*(\d+)\s*x\s*(\d+),\s*(\d+)\s*pressure", out)
    if m:
        data["width"] = int(m.group(1))
        data["height"] = int(m.group(2))
        data["pressure"] = int(m.group(3))
    m = re.search(r"EP82 IN:.*?bInterval=(\d+)", out)
    if m:
        data["ep82_interval"] = int(m.group(1))
    return data


def wait_for_state(wanted: str, timeout: float = 12.0) -> bool:
    deadline = time.time() + timeout
    while time.time() < deadline:
        state, _ = device_state()
        if state == wanted:
            return True
        time.sleep(0.5)
    return False


def read_devid() -> int | None:
    """
    Read PIC32 DEVID through the bootloader's own full-dump header.

    xppen-tools prints 'PIC32MX DEVID: 0x...' as soon as it fetches boot
    info, before it starts the slow 128 KiB dump. We stop it right after
    that line; nothing is written to the tablet.
    """
    state, out = device_state()
    if state == "absent":
        raise RuntimeError("Tablet is not connected (28BD:0907 / 28BD:1227 not found).")
    if state == "runtime":
        if not enter_dfu(timeout=30, wait=15, message="Entering DFU bootloader (read-only revision check)..."):
            raise RuntimeError("Tablet did not enter DFU mode.")

    devid = None
    tmp = Path(tempfile.mkdtemp(prefix="star03-rev-"))
    try:
        if platform.system() == "Windows":
            # Read only the four DEVID bytes. A redirected full dump can buffer
            # its header until after our timeout on Windows.
            dest = tmp / "devid.bin"
            result = run_tool(["read", "0xBF80F220", "4", "--pid", BOOT_PID,
                               "--unsafe-memory", "-o", str(dest)], timeout=35)
            if result.returncode or not dest.is_file() or dest.stat().st_size != 4:
                raise RuntimeError("DEVID read failed. " + combined_output(result)[-500:])
            return int.from_bytes(dest.read_bytes(), "little")
        out, _, _ = run_stream(
            ["dump", str(tmp), "--pid", BOOT_PID, "--force"],
            timeout=15,
            echo=False,
            stop_condition=lambda line: "PIC32MX DEVID:" in line,
        )
        m = re.search(r"PIC32MX DEVID:\s*0x([0-9A-Fa-f]+)", out)
        if m:
            devid = int(m.group(1), 16)
        else:
            # Sometimes the dump finishes the short boot-info stage but the
            # DEVID line is in stderr only; do a last scan of both streams.
            m = re.search(r"PIC32MX DEVID:\s*0x([0-9A-Fa-f]+)", out, re.IGNORECASE)
            if m:
                devid = int(m.group(1), 16)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
        # Let the bootloader settle / return to runtime.
        for _ in range(20):
            state, _ = device_state()
            if state == "runtime":
                break
            if state == "dfu":
                try:
                    run_tool(["exit-dfu", "--pid", BOOT_PID], timeout=20)
                except Exception:
                    pass
            time.sleep(0.5)
    return devid


def check_device(force: bool = False, want_devid: bool = True) -> dict:
    state, out = device_state()
    if state == "absent":
        raise RuntimeError(
            "Tablet not found.\n"
            "  * Connect the XP-Pen Star 03 v2 / UGEE M708 V2 directly by USB.\n"
            "  * Close XP-Pen drivers / OpenTabletDriver if they hold the device.\n"
            "  * Expected USB IDs: 28BD:0907 (runtime) or 28BD:1227 (DFU)."
        )

    print()
    info(f"Detected state: {state.upper()}")
    if state == "runtime":
        info("Runtime info:")
        for line in out.splitlines():
            if line.startswith("[INFO]"):
                print("    " + line)
        meta = parse_runtime_info(out)
        if meta.get("firmware") and TARGET_FW_PREFIX not in meta["firmware"]:
            warn(f"Unexpected firmware string: {meta['firmware']}")
            warn(f"Expected a {TARGET_FW_PREFIX}_* build.")
            if not force:
                raise RuntimeError("Firmware string does not match. Use --force only if you know this is the right tablet.")
        if meta.get("width") and meta.get("height"):
            if meta["width"] != 50794 or meta["height"] != 30474:
                warn(f"Unexpected active area: {meta['width']} x {meta['height']} (expected 50794 x 30474).")
        if meta.get("ep82_interval") not in (None, 1):
            warn(f"EP82 bInterval={meta['ep82_interval']} (expected 1 for 1000 Hz).")
    else:
        info("Device is already in DFU bootloader.")

    devid = None
    if want_devid:
        info("Reading MCU DEVID (read-only, no flash writes)...")
        try:
            devid = read_devid()
            if devid is None:
                raise RuntimeError("No MCU identifier returned.")
        except Exception as exc:
            warn(f"Could not read DEVID: {exc}")
            if force:
                warn("Continuing without the DEVID check because --force was used.")
            else:
                raise RuntimeError("Revision check failed. Close tablet drivers and retry with a direct USB connection.")
        if devid is not None:
            ok(f"PIC32 DEVID: 0x{devid:08X}")
            if devid != TARGET_DEVID:
                warn(f"Expected DEVID 0x{TARGET_DEVID:08X} ({TARGET_MCU} rev A2).")
                warn("This firmware was built for that exact MCU/revision.")
                if not force:
                    raise RuntimeError(
                        "Unsupported hardware revision. Refusing to flash.\n"
                        "If you have independently verified compatibility, use --force."
                    )
            else:
                ok(f"Hardware revision matches {TARGET_MCU} rev A2.")
    return {"state": state, "devid": devid, "output": out}


# --------------------------------------------------------------------------
# firmware manifest
# --------------------------------------------------------------------------

def load_manifest() -> dict:
    path = FIRMWARE_DIR / "manifest.json"
    if not path.exists():
        raise RuntimeError(f"Missing firmware manifest: {path}")
    data = json.loads(path.read_text(encoding="utf-8"))
    return data


def profile_by_key(manifest: dict, key: str) -> dict:
    for p in manifest.get("profiles", []):
        if p.get("key") == key:
            return p
    raise RuntimeError(f"Unknown profile: {key}")


def verify_profile_image(profile: dict) -> Path:
    path = FIRMWARE_DIR / profile["file"]
    if not path.exists():
        raise RuntimeError(f"Firmware file missing: {path}")
    size = path.stat().st_size
    if size != profile.get("size", 281644):
        raise RuntimeError(f"Bad size for {path.name}: {size} != {profile.get('size')}")
    digest = sha256_file(path)
    if digest.lower() != profile["sha256"].lower():
        raise RuntimeError(
            f"SHA256 mismatch for {path.name}.\n"
            f"  expected {profile['sha256']}\n"
            f"  got      {digest}\n"
            "The release folder is corrupted; re-download it."
        )
    return path


def list_profiles() -> None:
    manifest = load_manifest()
    print()
    print(f"{APP} v{VERSION}")
    print(f"Firmware set: {manifest.get('name')} v{manifest.get('version')}")
    print()
    print(f"  {'KEY':<7} {'CRC':<8} DESCRIPTION")
    print("  " + "-" * 78)
    for p in manifest["profiles"]:
        rec = "  <-- recommended" if p["key"] == "p8" else ""
        print(f"  {p['key']:<7} {str(p.get('crc') or '-'):<8} {p['title']}{rec}")
    print()
    print("Recommended for most users: p8 (998 Hz RAW + pressure).")
    print("p9 is Pure-OSU with on-demand pressure; p12 is experimental light EMA.")
    print("v10 / stock are rollback images.")


# --------------------------------------------------------------------------
# OTD handling
# --------------------------------------------------------------------------

def otd_stop_linux() -> bool:
    if platform.system() != "Linux":
        return False
    try:
        r = subprocess.run(
            ["systemctl", "--user", "is-active", "opentabletdriver.service"],
            capture_output=True, text=True, timeout=10,
        )
        if r.stdout.strip() == "active":
            info("Stopping OpenTabletDriver (to free the USB device)...")
            subprocess.run(
                ["systemctl", "--user", "stop", "opentabletdriver.service"],
                capture_output=True, text=True, timeout=30,
            )
            time.sleep(0.7)
            return True
    except Exception:
        pass
    return False


def otd_start_linux(was_running: bool) -> None:
    if platform.system() != "Linux" or not was_running:
        return
    info("Starting OpenTabletDriver again...")
    try:
        subprocess.run(
            ["systemctl", "--user", "start", "opentabletdriver.service"],
            capture_output=True, text=True, timeout=30,
        )
    except Exception as exc:
        warn(f"Could not restart OpenTabletDriver: {exc}")


def warn_other_driver() -> None:
    if platform.system() == "Windows":
        warn("Close OpenTabletDriver / XP-Pen driver windows before flashing if the tablet is busy.")
    elif platform.system() == "Darwin":
        warn("Quit OpenTabletDriver and any XP-Pen driver app before flashing.")


# --------------------------------------------------------------------------
# flash / rollback
# --------------------------------------------------------------------------

def flash_profile(key: str, yes: bool = False, force: bool = False, dry_run: bool = False) -> int:
    manifest = load_manifest()
    profile = profile_by_key(manifest, key)
    image = verify_profile_image(profile)

    print()
    print("=" * 72)
    print(f"  {APP} v{VERSION}")
    print(f"  Profile: {profile['key']}  |  {profile['title']}")
    if profile.get("crc"):
        print(f"  CRC:     {profile['crc']}")
    print(f"  File:    {image.name}")
    print(f"  SHA256:  {profile['sha256'][:32]}...")
    print("=" * 72)
    print()
    warn("This writes the application firmware only.")
    warn("Bootloader 0x9D000000..0x9D005FFF and the separate calibration page are NOT touched.")
    print()

    check_device(force=force, want_devid=True)

    if dry_run:
        print()
        ok("Dry run complete: compatibility checked, no flash writes performed.")
        return 0

    if not yes:
        print()
        warn("Lift the pen at least 5 cm away from the tablet.")
        warn("Do not disconnect USB during the update.")
        try:
            input("Press Enter when the pen is away, or Ctrl+C to cancel... ")
        except KeyboardInterrupt:
            print("\nCancelled.")
            return 1

    otd_was_running = otd_stop_linux()
    if not otd_was_running:
        warn_other_driver()

    state, _ = device_state()
    try:
        if state == "runtime":
            if not enter_dfu():
                raise RuntimeError("Tablet did not enter DFU mode.")
        elif state != "dfu":
            raise RuntimeError("Tablet disappeared before flashing.")

        info("Flashing... this can take a little while.")
        print()
        out, rc, stopped = run_stream(
            ["update", str(image)],
            timeout=600,
            input_text=f"UPDATE 28BD:{BOOT_PID}\n",
            echo=True,
        )
        if stopped:
            warn("Update timed out; checking device state...")
        print()

        verified = ("Firmware CRC verified" in out) or ("CRC verified" in out and "FINALIZE" in out)
        if stopped or rc != 0 or not verified:
            warn("Could not confirm 'Firmware CRC verified' in the output.")
            warn("Do NOT unplug the tablet. Re-run the flasher or use xppen-tools update manually.")
            return 2

        info("Waiting for the tablet to reboot and calibrate ADC baseline...")
        time.sleep(3.0)
        if not wait_for_state("runtime", 15):
            warn("Tablet did not re-appear in runtime mode; trying exit-dfu...")
            try:
                run_tool(["exit-dfu", "--pid", BOOT_PID], timeout=20)
            except Exception:
                pass
            if not wait_for_state("runtime", 15):
                raise RuntimeError("Tablet is still in DFU. Do not unplug; retry the flash or exit-dfu manually.")

        ok(f"Flashed {profile['key']} successfully.")
        if profile.get("otd"):
            print()
            info(f"OTD recommendation: {profile['otd']}")
        print()
        info("Next: run the flasher's 'check' option to confirm the live device info.")
        return 0
    finally:
        otd_start_linux(otd_was_running)


def backup_stock() -> int:
    check_device(want_devid=True)
    state, _ = device_state()
    otd_was_running = otd_stop_linux()
    try:
        if state == "runtime":
            if not enter_dfu():
                raise RuntimeError("Tablet did not enter DFU mode.")
        stamp = time.strftime("%Y%m%d_%H%M%S")
        outdir = BACKUP_DIR / f"stock_{stamp}"
        outdir.mkdir(parents=True, exist_ok=True)
        warn("Full stock backup reads 128 KiB through the slow bootloader and can take ~20-40 minutes.")
        warn("Do not unplug the tablet.")
        if not sys.stdin.isatty():
            warn("Non-interactive run: continuing without confirmation.")
        else:
            try:
                input("Press Enter to start the backup, or Ctrl+C to cancel... ")
            except KeyboardInterrupt:
                print("\nCancelled.")
                return 1
        info(f"Backup directory: {outdir}")
        _, rc, stopped = run_stream(
            ["dump", str(outdir), "--pid", BOOT_PID, "--force"],
            timeout=3600,
            echo=True,
        )
        if stopped or rc != 0:
            warn("Backup command returned a non-zero code; inspect the output above.")
        else:
            ok(f"Backup written to {outdir}")
        try:
            run_tool(["exit-dfu", "--pid", BOOT_PID], timeout=20)
        except Exception:
            pass
        wait_for_state("runtime", 15)
        return 0
    finally:
        otd_start_linux(otd_was_running)


def rollback(key: str, yes: bool, dry_run: bool = False) -> int:
    return flash_profile(key, yes=yes, force=False, dry_run=dry_run)


# --------------------------------------------------------------------------
# interactive menu
# --------------------------------------------------------------------------

def menu() -> int:
    while True:
        print()
        print("=" * 72)
        print(f"  {APP} v{VERSION}")
        print("=" * 72)
        print("  1) Check tablet / hardware revision (read-only)")
        print("  2) Flash recommended p8 (998 Hz RAW + pressure)")
        print("  3) Flash p9 (1000 Hz Pure-OSU, pressure on demand)")
        print("  4) Flash p12 (light EMA, experimental)")
        print("  5) Rollback to v10 (380 Hz, safe)")
        print("  6) Restore factory stock")
        print("  7) Backup current stock firmware (slow, ~20-40 min)")
        print("  8) List firmware profiles")
        print("  0) Exit")
        print()
        try:
            choice = input("Select: ").strip()
        except (EOFError, KeyboardInterrupt):
            print()
            return 0
        try:
            if choice == "1":
                check_device()
                pause()
            elif choice == "2":
                rc = flash_profile("p8")
                if rc == 0:
                    pause()
            elif choice == "3":
                rc = flash_profile("p9")
                if rc == 0:
                    pause()
            elif choice == "4":
                rc = flash_profile("p12")
                if rc == 0:
                    pause()
            elif choice == "5":
                rc = rollback("v10", yes=False)
                if rc == 0:
                    pause()
            elif choice == "6":
                rc = rollback("stock", yes=False)
                if rc == 0:
                    pause()
            elif choice == "7":
                backup_stock()
                pause()
            elif choice == "8":
                list_profiles()
                pause()
            elif choice in ("0", "q", "quit", "exit"):
                return 0
            else:
                warn("Unknown choice.")
        except KeyboardInterrupt:
            print("\nCancelled.")
        except Exception as exc:
            fail(str(exc))
            pause()


# --------------------------------------------------------------------------
# CLI
# --------------------------------------------------------------------------

def main(argv=None) -> int:
    global TOOL
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
        sys.stderr.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    parser = argparse.ArgumentParser(
        prog="star03_flasher.py",
        description=f"{APP} v{VERSION} — safe XP-Pen Star 03 v2 / UGEE M708 V2 CFW flasher",
    )
    parser.add_argument("--version", action="version", version=f"{APP} {VERSION}")
    sub = parser.add_subparsers(dest="cmd")

    sub.add_parser("menu", help="Interactive menu (default)")
    sub.add_parser("list", help="List firmware profiles")
    sub.add_parser("check", help="Detect tablet and check MCU revision (read-only)")

    p_flash = sub.add_parser("flash", help="Flash a profile: g6speed, p8, p9, p12, v10, stock")
    p_flash.add_argument("profile", choices=["g6speed", "p8", "p9", "p12", "v10", "stock"])
    p_flash.add_argument("--yes", action="store_true", help="Skip the 'pen is away' confirmation")
    p_flash.add_argument("--force", action="store_true", help="Allow an unsupported DEVID / firmware string")
    p_flash.add_argument("--dry-run", action="store_true", help="Check compatibility only; do not write")

    p_rb = sub.add_parser("rollback", help="Flash the v10 safe rollback")
    p_rb.add_argument("--yes", action="store_true")
    p_rb.add_argument("--dry-run", action="store_true")

    p_st = sub.add_parser("stock", help="Restore factory stock firmware")
    p_st.add_argument("--yes", action="store_true")
    p_st.add_argument("--dry-run", action="store_true")

    sub.add_parser("backup", help="Back up the current stock firmware (slow)")

    args = parser.parse_args(argv)

    try:
        TOOL = tool_path()
    except Exception as exc:
        fail(str(exc))
        return 1

    if args.cmd in (None, "menu"):
        return menu()
    if args.cmd == "list":
        list_profiles()
        return 0
    if args.cmd == "check":
        try:
            check_device()
            return 0
        except Exception as exc:
            fail(str(exc))
            return 1
    if args.cmd == "flash":
        try:
            return flash_profile(args.profile, yes=args.yes, force=args.force, dry_run=args.dry_run)
        except Exception as exc:
            fail(str(exc))
            return 1
    if args.cmd == "rollback":
        try:
            return flash_profile("v10", yes=args.yes, force=False, dry_run=args.dry_run)
        except Exception as exc:
            fail(str(exc))
            return 1
    if args.cmd == "stock":
        try:
            return flash_profile("stock", yes=args.yes, force=False, dry_run=args.dry_run)
        except Exception as exc:
            fail(str(exc))
            return 1
    if args.cmd == "backup":
        try:
            return backup_stock()
        except Exception as exc:
            fail(str(exc))
            return 1
    parser.print_help()
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
