#!/usr/bin/env python3
"""
Star03-OSU-CFW v0.4-LAB Builder — compiles lab/cfw_lab.c into free flash cave 0x9D01B800
and patches verified stock opcodes in immutable UG901_BPU1006_V11.
"""
import binascii
import hashlib
import json
import subprocess
from pathlib import Path
import capstone
import keystone

EBASE = 0x9D006000
CAVE_BASE = 0x9D01B800
CAVE_MAX_SIZE = 0x2800

ROOT = Path("/home/teru/osu-coach/tools/star03-cfw")
LAB = ROOT / "lab"
STOCK_BIN = Path("/home/teru/osu-coach/backups/xppen_star03_ug901_stock_IMMUTABLE/ic901-code.bin")
XPPEN_TOOLS = Path("/home/teru/osu-coach/tools/xppen-tools/xppen-tools")

cs = capstone.Cs(capstone.CS_ARCH_MIPS, capstone.CS_MODE_MIPS32 + capstone.CS_MODE_LITTLE_ENDIAN)
ks = keystone.Ks(keystone.KS_ARCH_MIPS, keystone.KS_MODE_MIPS32 + keystone.KS_MODE_LITTLE_ENDIAN)


def asm4(addr: int, asm_str: str) -> bytes:
    enc, _ = ks.asm(".set noreorder\n" + asm_str, addr, as_bytes=True)
    if len(enc) != 4:
        raise RuntimeError(f"Expected 4 bytes for '{asm_str}' @ 0x{addr:08x}, got {len(enc)}")
    return bytes(enc)


def patch_word(buf: bytearray, addr: int, expected_mnem: str, expected_ops: str | None, new_asm: str, label: str):
    off = addr - EBASE
    cur = bytes(buf[off:off + 4])
    i_old = list(cs.disasm(cur, addr))[0]
    if i_old.mnemonic != expected_mnem or (expected_ops is not None and i_old.op_str != expected_ops):
        raise RuntimeError(f"MISMATCH at 0x{addr:08x} ({label}): got '{i_old.mnemonic} {i_old.op_str}'")
    buf[off:off + 4] = asm4(addr, new_asm)


def patch_byte(buf: bytearray, addr: int, expected_val: int, new_val: int, label: str):
    off = addr - EBASE
    if buf[off] != expected_val:
        raise RuntimeError(f"BYTE MISMATCH at 0x{addr:08x} ({label}): got 0x{buf[off]:02x}")
    buf[off] = new_val


def compile_lab_cave():
    bdir = LAB / "build"
    bdir.mkdir(parents=True, exist_ok=True)
    obj, elf, raw_cave = bdir / "cfw_lab.o", bdir / "cfw_lab.elf", bdir / "cfw_lab.bin"

    subprocess.run([
        "clang", "--target=mipsel-none-elf", "-march=mips32r2", "-mabi=32", "-msoft-float",
        "-mno-abicalls", "-fno-pic", "-G", "0", "-Os", "-ffreestanding", "-fno-builtin",
        "-fno-exceptions", "-fno-asynchronous-unwind-tables", "-Wall", "-Wextra", "-Werror",
        "-c", str(LAB / "cfw_lab.c"), "-o", str(obj),
    ], check=True)

    undef = subprocess.check_output(["llvm-nm", "-u", str(obj)], text=True).strip()
    if undef:
        raise RuntimeError(f"Undefined symbols in cfw_lab.o:\n{undef}")

    needed = [
        "cfw_lab_settle_and_adc", "cfw_lab_coil_ticks", "cfw_sort_coils",
        "cfw_calc_x", "cfw_calc_y", "cfw_lut_x", "cfw_lut_y",
        "cfw_stage1_filter", "cfw_lab_usb_cmd", "cfw_usb_tx_wrapper",
        "cfw_post_tx_schedule", "cfw_banner",
    ]
    cmd = ["ld.lld", "-T", str(ROOT / "src" / "cfw.ld"), "-e", "cfw_sort_coils", "--gc-sections"]
    for s in needed:
        cmd.append(f"--undefined={s}")
    cmd += [str(obj), "-o", str(elf)]
    subprocess.run(cmd, check=True)
    subprocess.run(["llvm-objcopy", "-O", "binary", str(elf), str(raw_cave)], check=True)

    cave_bytes = raw_cave.read_bytes()
    assert len(cave_bytes) <= CAVE_MAX_SIZE, f"Cave overflow: {len(cave_bytes)} > {CAVE_MAX_SIZE}"

    syms = {}
    for line in subprocess.check_output(["llvm-nm", "--defined-only", str(elf)], text=True).splitlines():
        parts = line.split()
        if len(parts) >= 3:
            syms[parts[2]] = int(parts[0], 16)
    return cave_bytes, syms


def main():
    cave_bytes, syms = compile_lab_cave()
    print(f"Compiled cfw_lab.c -> MIPS32r2 cave: {len(cave_bytes)} B ({len(cave_bytes)/CAVE_MAX_SIZE*100:.1f}% of 10 KiB)")

    raw = bytearray(STOCK_BIN.read_bytes())
    assert len(raw) == 102400
    cave_off = CAVE_BASE - EBASE
    assert all(b == 0xFF for b in raw[cave_off:cave_off + CAVE_MAX_SIZE])
    raw[cave_off:cave_off + len(cave_bytes)] = cave_bytes

    # 1. USB EP82/EP83 bInterval = 1ms (1000 Hz)
    patch_byte(raw, 0x9D01837A, 0x03, 0x01, "EP82 bInterval")
    patch_byte(raw, 0x9D018393, 0x03, 0x01, "EP83 bInterval")

    # 2. Baseline ADC calibration count = 16 (keeps startup baseline aligned with 16-sample norm)
    adc_base = 16
    patch_word(raw, 0x9D007BF4, "addiu", "$a2, $zero, 0x32", f"addiu $a2, $zero, {adc_base}", "ADC base1")
    patch_word(raw, 0x9D007C54, "sltiu", "$t4, $v0, 0x32",   f"sltiu $t4, $v0, {adc_base}",   "ADC base2")

    # 3. Signal thresholds scaled for 16 samples (0.55x safety margin from v0.3.2)
    t400 = max(0x80, int(round(0x400 * (adc_base / 50.0) * 0.55)))
    t800 = max(0x100, int(round(0x800 * (adc_base / 50.0) * 0.55)))
    patch_word(raw, 0x9D00BDD4, "addiu", "$v1, $zero, 0x400", f"addiu $v1, $zero, 0x{t400:x}", "init thresh")
    patch_word(raw, 0x9D0119AC, "addiu", "$v0, $v0, 0x400",   f"addiu $v0, $v0, 0x{t400:x}",   "thresh X")
    patch_word(raw, 0x9D011CA4, "addiu", "$v0, $v0, 0x400",   f"addiu $v0, $v0, 0x{t400:x}",   "thresh Y")
    for addr in (0x9D0122A0, 0x9D0122C0, 0x9D012348, 0x9D012368):
        patch_word(raw, addr, "sltiu", "$a0, $a0, 0x800", f"sltiu $a0, $a0, 0x{t800:x}", "peak <0x800")

    # 4. Timer2ISR settle+AGC+ADC hook (replaces 0x9D01AACC + ADC loop + 0x9D01AB5C)
    patch_word(raw, 0x9D007AD8, "jal",   "0x9d01aacc",        f"jal 0x{syms['cfw_lab_settle_and_adc']:x}", "T2 settle+adc")
    patch_word(raw, 0x9D007ADC, "sw",    "$v0, -0x7000($s0)", "nop",                                       "T2 no SAMP pre-set")
    patch_word(raw, 0x9D007AE0, "lw",    "$v0, -0x7d64($gp)", "j 0x9d007b98",                              "T2 skip stock adc")
    patch_word(raw, 0x9D007AE4, "addiu", "$a2, $zero, 0x32",  "nop",                                       "T2 skip delay slot")

    # 5. Dynamic coil_ticks hooks (X & Y) + pressure_ticks=40
    patch_word(raw, 0x9D011888, "addiu", "$v0, $zero, 0x1c",  f"jal 0x{syms['cfw_lab_coil_ticks']:x}", "coilX dyn")
    patch_word(raw, 0x9D01188C, "sw",    "$v0, -0x7df8($gp)", "nop",                                   "coilX delay")
    patch_word(raw, 0x9D011B44, "addiu", "$v0, $zero, 0x1c",  f"jal 0x{syms['cfw_lab_coil_ticks']:x}", "coilY dyn")
    patch_word(raw, 0x9D011B48, "sw",    "$v0, -0x7df8($gp)", "nop",                                   "coilY delay")
    patch_word(raw, 0x9D015848, "addiu", "$v0, $zero, 0x32",  "addiu $v0, $zero, 40",                  "pressTicks")

    # 6. 5x5 coil scan window
    patch_word(raw, 0x9D007938, "bnez",  "$v0, 0x9d007950", "j 0x9d007950",      "X 5x5")
    patch_word(raw, 0x9D00793C, "nop",   "",                "addiu $v0, $v0, 1", "X +1")
    patch_word(raw, 0x9D007A08, "bnez",  "$v0, 0x9d007a20", "j 0x9d007a20",      "Y 5x5")
    patch_word(raw, 0x9D007A0C, "nop",   "",                "addiu $v0, $v0, 1", "Y +1")
    patch_word(raw, 0x9D011974, "sltiu", "$v1, $v1, 7",     "sltiu $v1, $v1, 5", "X<5")
    patch_word(raw, 0x9D011C6C, "sltiu", "$a0, $a0, 7",     "sltiu $a0, $a0, 5", "Y<5")

    # 7. Bypass Stage2 deadzone & dead soft-float tilt
    patch_word(raw, 0x9D00FEE0, "beqz", "$v1, 0x9d00ff0c", "j 0x9d00ff0c", "Stg2X")
    patch_word(raw, 0x9D00FF18, "beqz", "$v1, 0x9d00ff4c", "j 0x9d00ff4c", "Stg2Y")
    patch_word(raw, 0x9D012ADC, "jal",  "0x9d010cb4",      "nop",          "TiltOFF")

    # 8. Core math, LUT, Stage1 hooks
    patch_word(raw, 0x9D011D08, "jal", "0x9d00fc78", f"jal 0x{syms['cfw_sort_coils']:x}",    "sort")
    patch_word(raw, 0x9D011D64, "jal", "0x9d010470", f"jal 0x{syms['cfw_calc_x']:x}",        "calcX")
    patch_word(raw, 0x9D011DC8, "jal", "0x9d01088c", f"jal 0x{syms['cfw_calc_y']:x}",        "calcY")
    patch_word(raw, 0x9D011E18, "jal", "0x9d01a13c", f"jal 0x{syms['cfw_lut_x']:x}",         "lutX")
    patch_word(raw, 0x9D011E20, "jal", "0x9d01a204", f"jal 0x{syms['cfw_lut_y']:x}",         "lutY")
    patch_word(raw, 0x9D011E28, "jal", "0x9d01010c", f"jal 0x{syms['cfw_stage1_filter']:x}", "stg1")

    # 9. USB command + TX telemetry wrapper + post-TX scheduler (with optional mode2 skip)
    patch_word(raw, 0x9D00A91C, "jal",   "0x9d00a300",               f"jal 0x{syms['cfw_lab_usb_cmd']:x}",      "usb_cmd")
    patch_word(raw, 0x9D00B60C, "jal",   "0x9d00a8dc",               f"jal 0x{syms['cfw_usb_tx_wrapper']:x}",   "usb_tx_wrap")
    patch_word(raw, 0x9D00B614, "lbu",   "$v0, -0x7d09($gp)",        f"jal 0x{syms['cfw_post_tx_schedule']:x}", "sched")
    patch_word(raw, 0x9D00B618, "bnel",  "$v0, $zero, 0x9d00b620",   "nop",                                     "sched_d1")
    patch_word(raw, 0x9D00B61C, "sb",    "$zero, -0x7d09($gp)",      "nop",                                     "sched_d2")
    patch_word(raw, 0x9D00B624, "addiu", "$v0, $zero, 2",            "nop",                                     "sched_ret_phase")

    out_bin = LAB / "star03_v04_lab.bin"
    out_hex = LAB / "star03_v04_lab.hex"
    out_bin.write_bytes(raw)
    subprocess.run([str(XPPEN_TOOLS), "ihex", str(out_bin), "--ic", "901", "-o", str(out_hex)], check=True)

    crc = binascii.crc_hqx(raw, 0)
    meta = {
        "id": "star03_v04_lab",
        "cave_bytes": len(cave_bytes),
        "crc16_xmodem": f"0x{crc:04X}",
        "sha256_bin": hashlib.sha256(raw).hexdigest(),
        "sha256_hex": hashlib.sha256(out_hex.read_bytes()).hexdigest(),
        "symbols": {k: f"0x{v:08x}" for k, v in sorted(syms.items()) if k.startswith("cfw_")},
        "bin": str(out_bin),
        "hex": str(out_hex),
    }
    (LAB / "lab_manifest.json").write_text(json.dumps(meta, indent=2) + "\n")
    print(f"[OK] Built {out_hex.name}: {out_hex.stat().st_size} B, CRC=0x{crc:04X}, sha256={meta['sha256_hex'][:16]}")


if __name__ == "__main__":
    main()
