#!/usr/bin/env python3
"""
Star03-OSU-CFW v0.4.0 — Reproducible C-to-MIPS32 Firmware Builder
Target: XP-Pen Star 03 (28BD:0907) — PIC32MX230F128H (rev A2, 64-pin, 128K Flash, 16K SRAM, 60 MHz)
"""
import binascii
import hashlib
import json
import os
import subprocess
from pathlib import Path
import capstone
import keystone

EBASE = 0x9D006000
CAVE_BASE = 0x9D01B800
CAVE_MAX_SIZE = 0x2800

ROOT = Path("/home/teru/osu-coach/tools/star03-cfw")
STOCK_BIN = Path(os.environ.get(
    "STAR03_STOCK_BIN",
    "/home/teru/osu-coach/backups/xppen_star03_ug901_stock_IMMUTABLE/ic901-code.bin",
))
XPPEN_TOOLS = Path("/home/teru/osu-coach/tools/xppen-tools/xppen-tools")

cs = capstone.Cs(capstone.CS_ARCH_MIPS, capstone.CS_MODE_MIPS32 + capstone.CS_MODE_LITTLE_ENDIAN)
ks = keystone.Ks(keystone.KS_ARCH_MIPS, keystone.KS_MODE_MIPS32 + keystone.KS_MODE_LITTLE_ENDIAN)

PROFILES = [
    {
        "short": "p1",
        "id": "p1_v04_osu_1000hz_raw_pos1",
        "title": "v0.4 1000.0Hz Ultra-Clean RAW (coil=24, pre=16us, ADCS=4/429ksps, n=6, pos1, Pure-OSU)",
        "scan_n": 5, "interp_mode": 1, "filter_mode": 0, "pure_osu": 1,
        "press_div": 255, "press_div_idle": 255,
        "coil_ticks": 24, "pressure_ticks": 38, "binterval": 1,
        "settle_ticks": 90, "precharge_ticks": 960, "adcs": 4, "samc": 2, "adc_samples": 6,
    },
    {
        "short": "p2",
        "id": "p2_v04_osu_1000hz_raw_avg",
        "title": "v0.4 1000.0Hz Linear RAW (coil=24, pre=16us, ADCS=4/429ksps, n=6, avg LUT-exact, Pure-OSU)",
        "scan_n": 5, "interp_mode": 0, "filter_mode": 0, "pure_osu": 1,
        "press_div": 255, "press_div_idle": 255,
        "coil_ticks": 24, "pressure_ticks": 38, "binterval": 1,
        "settle_ticks": 90, "precharge_ticks": 960, "adcs": 4, "samc": 2, "adc_samples": 6,
    },
    {
        "short": "p3",
        "id": "p3_v04_osu_1000hz_crisp",
        "title": "v0.4 1000.0Hz + Light RadialHyper (Inner=2.8px/Outer=9.2px, coil=24, pre=16us, ADCS=4, OTD RAW!)",
        "scan_n": 5, "interp_mode": 1, "filter_mode": 1, "pure_osu": 1,
        "press_div": 255, "press_div_idle": 255,
        "coil_ticks": 24, "pressure_ticks": 38, "binterval": 1,
        "settle_ticks": 90, "precharge_ticks": 960, "adcs": 4, "samc": 2, "adc_samples": 6,
    },
    {
        "short": "p4",
        "id": "p4_v04_fullpress_985hz_raw",
        "title": "v0.4 ~985Hz Full-Pressure+Buttons RAW (coil=22, pre=14us, ADCS=4/429ksps, n=6, avg, press 1/32)",
        "scan_n": 5, "interp_mode": 0, "filter_mode": 0, "pure_osu": 0,
        "press_div": 32, "press_div_idle": 10,
        "coil_ticks": 22, "pressure_ticks": 38, "binterval": 1,
        "settle_ticks": 90, "precharge_ticks": 840, "adcs": 4, "samc": 2, "adc_samples": 6,
    },
    {
        "short": "p5",
        "id": "p5_v04_osu_1000hz_smooth_avg_rh",
        "title": "v0.4.0 1000Hz SMOOTH (avg interpolator + built-in RadialHyper 2.85/9.25px, OTD RAW!)",
        "scan_n": 5, "interp_mode": 0, "filter_mode": 1, "pure_osu": 1,
        "press_div": 255, "press_div_idle": 255,
        "coil_ticks": 24, "pressure_ticks": 38, "binterval": 1,
        "settle_ticks": 90, "precharge_ticks": 960, "adcs": 4, "samc": 2, "adc_samples": 6,
    },
    {
        "short": "p6",
        "id": "p6_v05_1000hz_pressure_raw",
        "title": "v0.5 1000Hz + Pressure/Buttons RAW (coil=24, pre=16us, ADCS=4, n=6, pos1, press 1/128 move / 1/10 idle)",
        "scan_n": 5, "interp_mode": 1, "filter_mode": 0, "pure_osu": 0,
        "press_div": 128, "press_div_idle": 10,
        "coil_ticks": 24, "pressure_ticks": 38, "binterval": 1,
        "settle_ticks": 90, "precharge_ticks": 960, "adcs": 4, "samc": 2, "adc_samples": 6,
    },
    {
        "short": "p7",
        "id": "p7_v05_1000hz_pressure_fast",
        "title": "v0.5 1000Hz + Pressure/Buttons RAW fast sweep (coil=24, pre=16us, ADCS=4, n=6, pos1, press 1/128 move / 1/10 idle, press_ticks=30)",
        "scan_n": 5, "interp_mode": 1, "filter_mode": 0, "pure_osu": 0,
        "press_div": 128, "press_div_idle": 10,
        "coil_ticks": 24, "pressure_ticks": 30, "binterval": 1,
        "settle_ticks": 90, "precharge_ticks": 960, "adcs": 4, "samc": 2, "adc_samples": 6,
    },
    {
        "short": "p8",
        "id": "p8_v05_1000hz_pressure_fast20",
        "title": "v0.5 1000Hz + Pressure/Buttons RAW fastest sweep (coil=24, pre=16us, ADCS=4, n=6, pos1, press 1/128 move / 1/10 idle, press_ticks=20)",
        "scan_n": 5, "interp_mode": 1, "filter_mode": 0, "pure_osu": 0,
        "press_div": 128, "press_div_idle": 10,
        "coil_ticks": 24, "pressure_ticks": 20, "binterval": 1,
        "settle_ticks": 90, "precharge_ticks": 960, "adcs": 4, "samc": 2, "adc_samples": 6,
    },
    {
        "short": "p9",
        "id": "p9_v05_1000hz_pressure_ondemand",
        "title": "v0.5 1000Hz + Pressure on demand (no sweep while moving, 1/10 idle, press_ticks=20, RAW)",
        "scan_n": 5, "interp_mode": 1, "filter_mode": 0, "pure_osu": 0,
        "press_div": 255, "press_div_idle": 10,
        "coil_ticks": 24, "pressure_ticks": 20, "binterval": 1,
        "settle_ticks": 90, "precharge_ticks": 960, "adcs": 4, "samc": 2, "adc_samples": 6,
    },
    {
        "short": "p10",
        "id": "p10_v05_1000hz_pressure_low_filter",
        "title": "v0.5 1000Hz + Pressure on demand + LOW RadialHyper (2.85/9.25px, jitter target <=0.03mm)",
        "scan_n": 5, "interp_mode": 1, "filter_mode": 1, "pure_osu": 0,
        "press_div": 255, "press_div_idle": 10,
        "coil_ticks": 24, "pressure_ticks": 20, "binterval": 1,
        "settle_ticks": 90, "precharge_ticks": 960, "adcs": 4, "samc": 2, "adc_samples": 6,
    },
    {
        "short": "p11",
        "id": "p11_v05_1000hz_jitter_low_filter",
        "title": "v0.5 1000Hz + LOW RadialHyper, no periodic pressure sweep (move/idle 255, on-demand retune)",
        "scan_n": 5, "interp_mode": 1, "filter_mode": 1, "pure_osu": 0,
        "press_div": 255, "press_div_idle": 255,
        "coil_ticks": 24, "pressure_ticks": 20, "binterval": 1,
        "settle_ticks": 90, "precharge_ticks": 960, "adcs": 4, "samc": 2, "adc_samples": 6,
    },
    {
        "short": "p12",
        "id": "p12_v05_1000hz_jitter_ema32",
        "title": "v0.5 1000Hz + EMA LOW (alpha=32/256, no periodic pressure sweep, on-demand retune)",
        "scan_n": 5, "interp_mode": 1, "filter_mode": 2, "ema_alpha": 32, "pure_osu": 0,
        "press_div": 255, "press_div_idle": 255,
        "coil_ticks": 24, "pressure_ticks": 20, "binterval": 1,
        "settle_ticks": 90, "precharge_ticks": 960, "adcs": 4, "samc": 2, "adc_samples": 6,
    },
    {
        "short": "p13",
        "id": "p13_v05_1000hz_jitter_ema8",
        "title": "v0.5 1000Hz + EMA HIGH review (alpha=8/256, no periodic pressure sweep, on-demand retune)",
        "scan_n": 5, "interp_mode": 1, "filter_mode": 2, "ema_alpha": 8, "pure_osu": 0,
        "press_div": 255, "press_div_idle": 255,
        "coil_ticks": 24, "pressure_ticks": 20, "binterval": 1,
        "settle_ticks": 90, "precharge_ticks": 960, "adcs": 4, "samc": 2, "adc_samples": 6,
    },
    {
        "short": "p14",
        "id": "p14_v05_1000hz_adaptive_ema8",
        "title": "v0.5 1000Hz motion-adaptive EMA (smooth at rest, RAW in motion, alpha=8, pressure on demand)",
        "scan_n": 5, "interp_mode": 1, "filter_mode": 3, "ema_alpha": 8, "pure_osu": 0,
        "press_div": 255, "press_div_idle": 255,
        "coil_ticks": 24, "pressure_ticks": 20, "binterval": 1,
        "settle_ticks": 90, "precharge_ticks": 960, "adcs": 4, "samc": 2, "adc_samples": 6,
    },
]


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


def compile_cfw_cave(prof: dict):
    pid = prof["id"]
    bdir = ROOT / "build" / pid
    bdir.mkdir(parents=True, exist_ok=True)
    obj, elf, raw_cave = bdir / "cfw_core.o", bdir / "cfw_core.elf", bdir / "cfw_core.bin"

    subprocess.run([
        "clang", "--target=mipsel-none-elf", "-march=mips32r2", "-mabi=32", "-msoft-float",
        "-mno-abicalls", "-fno-pic", "-G", "0", "-O2", "-ffreestanding", "-fno-builtin",
        "-fno-exceptions", "-fno-asynchronous-unwind-tables", "-Wall", "-Wextra", "-Werror",
        f"-I{ROOT / 'src'}",
        f"-DCFW_INTERP_MODE={prof['interp_mode']}",
        f"-DCFW_FILTER_MODE={prof['filter_mode']}",
        f"-DCFW_EMA_ALPHA={prof.get('ema_alpha', 32)}",
        f"-DCFW_PURE_OSU={prof['pure_osu']}",
        f"-DCFW_PRESS_DIV_MOVE={prof['press_div']}",
        f"-DCFW_PRESS_DIV_IDLE={prof['press_div_idle']}",
        f"-DCFW_SETTLE_TICKS={prof['settle_ticks']}",
        f"-DCFW_PRECHARGE_TICKS={prof['precharge_ticks']}",
        f"-DCFW_ADCS={prof['adcs']}",
        f"-DCFW_SAMC={prof['samc']}",
        f"-DCFW_ADC_N={prof['adc_samples']}",
        f'-DCFW_PROFILE_NAME="{pid}"',
        "-c", str(ROOT / "src" / "cfw_core.c"), "-o", str(obj),
    ], check=True)

    undef = subprocess.check_output(["llvm-nm", "-u", str(obj)], text=True).strip()
    if undef:
        raise RuntimeError(f"Undefined symbols in {pid}:\n{undef}")

    subprocess.run([
        "ld.lld", "-T", str(ROOT / "src" / "cfw.ld"), "-e", "cfw_sort_coils", "--gc-sections",
        "--undefined=cfw_settle_and_adc", "--undefined=cfw_sort_coils",
        "--undefined=cfw_calc_x", "--undefined=cfw_calc_y",
        "--undefined=cfw_lut_x", "--undefined=cfw_lut_y",
        "--undefined=cfw_stage1_filter", "--undefined=cfw_post_tx_schedule",
        "--undefined=cfw_banner",
        str(obj), "-o", str(elf),
    ], check=True)
    subprocess.run(["llvm-objcopy", "-O", "binary", str(elf), str(raw_cave)], check=True)
    cave_bytes = raw_cave.read_bytes()
    assert len(cave_bytes) <= CAVE_MAX_SIZE, f"Cave overflow: {len(cave_bytes)}"

    syms = {}
    for line in subprocess.check_output(["llvm-nm", "--defined-only", str(elf)], text=True).splitlines():
        parts = line.split()
        if len(parts) >= 3:
            syms[parts[2]] = int(parts[0], 16)
    return cave_bytes, syms


def build_profile(prof: dict):
    pid = prof["id"]
    print(f"\n==================== BUILDING [{prof['short']}] {pid} ====================")
    cave_bytes, syms = compile_cfw_cave(prof)
    print(f"  Compiled C -> MIPS32r2 cave: {len(cave_bytes)} bytes ({len(cave_bytes)/CAVE_MAX_SIZE*100:.1f}% of 10 KiB cave)")

    raw = bytearray(STOCK_BIN.read_bytes())
    assert len(raw) == 102400
    cave_off = CAVE_BASE - EBASE
    assert all(b == 0xFF for b in raw[cave_off:cave_off + CAVE_MAX_SIZE])
    raw[cave_off:cave_off + len(cave_bytes)] = cave_bytes

    # 1. USB EP82 / EP83 bInterval = 1ms (1000 Hz)
    patch_byte(raw, 0x9D01837A, 0x03, prof["binterval"], "EP82 bInterval")
    patch_byte(raw, 0x9D018393, 0x03, prof["binterval"], "EP83 bInterval")

    # 2. Startup ADC baseline calibration = 16 samples (matches normalized 16-sample scale)
    adc_base = 16
    patch_word(raw, 0x9D007BF4, "addiu", "$a2, $zero, 0x32", f"addiu $a2, $zero, {adc_base}", "ADC base1")
    patch_word(raw, 0x9D007C54, "sltiu", "$t4, $v0, 0x32",   f"sltiu $t4, $v0, {adc_base}",   "ADC base2")

    # 3. Signal thresholds scaled for 16-sample norm (0.55x safety margin)
    t400 = max(0x80, int(round(0x400 * (adc_base / 50.0) * 0.55)))
    t800 = max(0x100, int(round(0x800 * (adc_base / 50.0) * 0.55)))
    patch_word(raw, 0x9D00BDD4, "addiu", "$v1, $zero, 0x400", f"addiu $v1, $zero, 0x{t400:x}", "init thresh")
    patch_word(raw, 0x9D0119AC, "addiu", "$v0, $v0, 0x400",   f"addiu $v0, $v0, 0x{t400:x}",   "thresh X")
    patch_word(raw, 0x9D011CA4, "addiu", "$v0, $v0, 0x400",   f"addiu $v0, $v0, 0x{t400:x}",   "thresh Y")
    for addr in (0x9D0122A0, 0x9D0122C0, 0x9D012348, 0x9D012368):
        patch_word(raw, addr, "sltiu", "$a0, $a0, 0x800", f"sltiu $a0, $a0, 0x{t800:x}", "peak <0x800")

    # 4. High-threshold Safety AGC (177->848, 136->768, cap 30->8): 0 AGC overhead in normal play + instant 1ms lift!
    patch_word(raw, 0x9D0117F4, "sltiu", "$a0, $v1, 0xb1",   "sltiu $a0, $v1, 0x350", "AGC X inc thresh")
    patch_word(raw, 0x9D011818, "sltiu", "$v0, $v0, 0x1f",   "sltiu $v0, $v0, 9",     "AGC X cap cmp")
    patch_word(raw, 0x9D011824, "addiu", "$v0, $zero, 0x1e", "addiu $v0, $zero, 8",   "AGC X cap val")
    patch_word(raw, 0x9D011830, "sltiu", "$v1, $v1, 0x88",   "sltiu $v1, $v1, 0x300", "AGC X dec thresh")

    patch_word(raw, 0x9D011AB0, "sltiu", "$a0, $v1, 0xb1",   "sltiu $a0, $v1, 0x350", "AGC Y inc thresh")
    patch_word(raw, 0x9D011AD4, "sltiu", "$v0, $v0, 0x1f",   "sltiu $v0, $v0, 9",     "AGC Y cap cmp")
    patch_word(raw, 0x9D011AE0, "addiu", "$v0, $zero, 0x1e", "addiu $v0, $zero, 8",   "AGC Y cap val")
    patch_word(raw, 0x9D011AEC, "sltiu", "$v1, $v1, 0x88",   "sltiu $v1, $v1, 0x300", "AGC Y dec thresh")

    # 5. Timer2ISR Integrator Peak-Plateau + Errata-Safe Auto-Convert ADC hook
    patch_word(raw, 0x9D007AD8, "jal",   "0x9d01aacc",        f"jal 0x{syms['cfw_settle_and_adc']:x}", "T2 plateau+adc")
    patch_word(raw, 0x9D007ADC, "sw",    "$v0, -0x7000($s0)", "nop",                                   "T2 no SAMP pre")
    patch_word(raw, 0x9D007AE0, "lw",    "$v0, -0x7d64($gp)", "j 0x9d007b98",                          "T2 skip stock adc")
    patch_word(raw, 0x9D007AE4, "addiu", "$a2, $zero, 0x32",  "nop",                                   "T2 delay slot")

    # 6. High-power coil excitation + pressure sweep ticks
    ct, pt = prof["coil_ticks"], prof["pressure_ticks"]
    patch_word(raw, 0x9D011888, "addiu", "$v0, $zero, 0x1c", f"addiu $v0, $zero, {ct}", "coilX")
    patch_word(raw, 0x9D011B44, "addiu", "$v0, $zero, 0x1c", f"addiu $v0, $zero, {ct}", "coilY")
    patch_word(raw, 0x9D015848, "addiu", "$v0, $zero, 0x32", f"addiu $v0, $zero, {pt}", "pressTicks")

    # 7. 5x5 coil scan window
    patch_word(raw, 0x9D007938, "bnez",  "$v0, 0x9d007950", "j 0x9d007950",      "X 5x5")
    patch_word(raw, 0x9D00793C, "nop",   "",                "addiu $v0, $v0, 1", "X +1")
    patch_word(raw, 0x9D007A08, "bnez",  "$v0, 0x9d007a20", "j 0x9d007a20",      "Y 5x5")
    patch_word(raw, 0x9D007A0C, "nop",   "",                "addiu $v0, $v0, 1", "Y +1")
    patch_word(raw, 0x9D011974, "sltiu", "$v1, $v1, 7",     "sltiu $v1, $v1, 5", "X<5")
    patch_word(raw, 0x9D011C6C, "sltiu", "$a0, $a0, 7",     "sltiu $a0, $a0, 5", "Y<5")

    # 8. Core math, LUT, Stage1 + Direct State-6 Fast Exit (skips ~1,200 dead Stage2/3/border insns + State 7!)
    patch_word(raw, 0x9D011D08, "jal", "0x9d00fc78", f"jal 0x{syms['cfw_sort_coils']:x}",    "sort")
    patch_word(raw, 0x9D011D64, "jal", "0x9d010470", f"jal 0x{syms['cfw_calc_x']:x}",        "calcX")
    patch_word(raw, 0x9D011DC8, "jal", "0x9d01088c", f"jal 0x{syms['cfw_calc_y']:x}",        "calcY")
    patch_word(raw, 0x9D011E18, "jal", "0x9d01a13c", f"jal 0x{syms['cfw_lut_x']:x}",         "lutX")
    patch_word(raw, 0x9D011E20, "jal", "0x9d01a204", f"jal 0x{syms['cfw_lut_y']:x}",         "lutY")
    patch_word(raw, 0x9D011E28, "jal", "0x9d01010c", f"jal 0x{syms['cfw_stage1_filter']:x}", "stg1+pack")
    patch_word(raw, 0x9D011E30, "lui", "$v1, 0xa000",     "j 0x9d013134", "fast_exit_state6")
    patch_word(raw, 0x9D011E34, "lw",  "$v0, 0xae4($v1)", "nop",          "fast_exit_delay")

    # 9. Zero-stall post-TX scheduler + mode 2 skip while pen tracked
    patch_word(raw, 0x9D00B614, "lbu",   "$v0, -0x7d09($gp)",      f"jal 0x{syms['cfw_post_tx_schedule']:x}", "sched")
    patch_word(raw, 0x9D00B618, "bnel",  "$v0, $zero, 0x9d00b620", "nop",                                     "sched_d1")
    patch_word(raw, 0x9D00B61C, "sb",    "$zero, -0x7d09($gp)",    "nop",                                     "sched_d2")
    patch_word(raw, 0x9D00B624, "addiu", "$v0, $zero, 2",          "nop",                                     "sched_ret_phase")

    out_bin = ROOT / "profiles" / f"{pid}.bin"
    out_hex = ROOT / "profiles" / f"{pid}.hex"
    out_bin.write_bytes(raw)
    subprocess.run([str(XPPEN_TOOLS), "ihex", str(out_bin), "--ic", "901", "-o", str(out_hex)], check=True)
    crc = binascii.crc_hqx(raw, 0)
    print(f"  [OK] {out_hex.name} ({out_hex.stat().st_size} B, CRC=0x{crc:04X}, sha256={hashlib.sha256(out_hex.read_bytes()).hexdigest()[:16]})")

    return {
        "short": prof["short"], "id": pid, "title": prof["title"], "config": prof,
        "cave_bytes": len(cave_bytes),
        "crc16_xmodem": f"0x{crc:04X}",
        "symbols": {k: f"0x{v:08x}" for k, v in sorted(syms.items()) if k.startswith("cfw_")},
        "bin": str(out_bin), "hex": str(out_hex),
        "sha256_bin": hashlib.sha256(raw).hexdigest(),
        "sha256_hex": hashlib.sha256(out_hex.read_bytes()).hexdigest(),
    }


def main():
    manifest = [build_profile(p) for p in PROFILES]
    (ROOT / "profiles" / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(f"\nALL {len(manifest)} Star03-OSU-CFW v0.4.0 PROFILES BUILT!")


if __name__ == "__main__":
    main()
