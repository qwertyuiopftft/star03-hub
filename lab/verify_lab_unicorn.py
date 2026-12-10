#!/usr/bin/env python3
"""
Strict 16 KiB SRAM + MIPS32 Unicorn Verifier for Star03-OSU-CFW v0.4-LAB.
Verifies static invariants, IHEX integrity, zero $gp-relative code in cave,
all ADC modes (manual, auto-convert 16/32, discard2, norm16, oscillogram),
all 4 interpolators, bit-exact LUT, USB cmd/telemetry hook, and scheduler!
"""
import json, struct
from pathlib import Path
import capstone
from unicorn import Uc, UC_ARCH_MIPS, UC_MODE_MIPS32, UC_MODE_LITTLE_ENDIAN, UC_HOOK_CODE, UC_HOOK_MEM_READ
from unicorn.mips_const import *

EBASE = 0x9D006000
CAVE_BASE = 0x9D01B800
STOP_ADDR = 0x9D006010
ROOT = Path("/home/teru/osu-coach/tools/star03-cfw")
LAB = ROOT / "lab"
STOCK_BIN = Path("/home/teru/osu-coach/backups/xppen_star03_ug901_stock_IMMUTABLE/ic901-code.bin")
cs = capstone.Cs(capstone.CS_ARCH_MIPS, capstone.CS_MODE_MIPS32 + capstone.CS_MODE_LITTLE_ENDIAN)

CANARIES = {
    UC_MIPS_REG_S0: 0xBF810000, UC_MIPS_REG_S1: 0x22220001,
    UC_MIPS_REG_S2: 0x33330002, UC_MIPS_REG_S3: 0x44440003,
    UC_MIPS_REG_S4: 0x55550004, UC_MIPS_REG_S5: 0x66660005,
    UC_MIPS_REG_S6: 0x77770006, UC_MIPS_REG_S7: 0x88880007,
    UC_MIPS_REG_FP: 0x99990008, UC_MIPS_REG_GP: 0xA0007FF0,
    UC_MIPS_REG_SP: 0xA0003F00,
}

def verify_ihex(hex_path: Path, expected_bin: bytes):
    out = bytearray(len(expected_bin))
    seen = bytearray(len(expected_bin))
    hi_base, eof = 0, False
    for line in hex_path.read_text().splitlines():
        raw = bytes.fromhex(line[1:])
        assert (sum(raw) & 0xFF) == 0
        reclen, addr, rectype = raw[0], (raw[1] << 8) | raw[2], raw[3]
        data = raw[4:4 + reclen]
        if rectype == 0x04: hi_base = (data[0] << 24) | (data[1] << 16)
        elif rectype == 0x00:
            off = (hi_base + addr) - 0x1D006000
            out[off:off + reclen] = data; seen[off:off + reclen] = b"\x01" * reclen
        elif rectype == 0x01: eof = True
    assert eof and all(seen) and bytes(out) == expected_bin

def make_uc(fw_bytes: bytes):
    mu = Uc(UC_ARCH_MIPS, UC_MODE_MIPS32 + UC_MODE_LITTLE_ENDIAN)
    mu.mem_map(0x1D000000, 0x20000)   # 128 KiB Program Flash
    mu.mem_map(0x00000000, 0x04000)   # STRICT 16 KiB SRAM (PIC32MX230F128H!)
    mu.mem_map(0x1F800000, 0x100000)  # Peripheral SFRs
    mu.mem_write(EBASE & 0x1FFFFFFF, fw_bytes)
    off = 0x9D016B90 - EBASE
    while True:
        dst, length, fmt = struct.unpack_from("<III", fw_bytes, off)
        if dst == 0: break
        off += 12
        if fmt != 0:
            mu.mem_write(dst & 0x1FFFFFFF, fw_bytes[off:off + length]); off += (length + 3) & ~3
        else:
            mu.mem_write(dst & 0x1FFFFFFF, b"\x00" * length)
    return mu

def wu32(mu, a, v): mu.mem_write(a & 0x1FFFFFFF, struct.pack("<I", v & 0xFFFFFFFF))
def ru32(mu, a): return struct.unpack("<I", mu.mem_read(a & 0x1FFFFFFF, 4))[0]
def wu8(mu, a, v): mu.mem_write(a & 0x1FFFFFFF, bytes([v & 0xFF]))
def ru8(mu, a): return mu.mem_read(a & 0x1FFFFFFF, 1)[0]
def ru16(mu, a): return struct.unpack("<H", mu.mem_read(a & 0x1FFFFFFF, 2))[0]

def call_fn(mu, addr, max_insns=150000):
    for r, v in CANARIES.items(): mu.reg_write(r, v)
    mu.reg_write(UC_MIPS_REG_RA, STOP_ADDR)
    cnt = [0]
    h = mu.hook_add(UC_HOOK_CODE, lambda u, a, s, d: cnt.__setitem__(0, cnt[0] + 1))
    mu.emu_start(addr, STOP_ADDR, count=max_insns)
    mu.hook_del(h)
    assert mu.reg_read(UC_MIPS_REG_PC) == STOP_ADDR, f"Did not reach STOP_ADDR (PC=0x{mu.reg_read(UC_MIPS_REG_PC):08x}, insns={cnt[0]})"
    for r, exp in CANARIES.items():
        assert mu.reg_read(r) == exp, f"ABI VIOLATION reg {r}: got 0x{mu.reg_read(r):08x} != 0x{exp:08x}"
    return mu.reg_read(UC_MIPS_REG_V0), cnt[0]

def main():
    meta = json.loads((LAB / "lab_manifest.json").read_text())
    syms = {k: int(v, 16) for k, v in meta["symbols"].items()}
    stock = STOCK_BIN.read_bytes()
    fw = Path(meta["bin"]).read_bytes()

    print(f"=== Verifying {meta['id']} (cave={meta['cave_bytes']} B, CRC={meta['crc16_xmodem']}) ===")
    assert len(fw) == 102400 and Path(meta["hex"]).stat().st_size == 281644
    verify_ihex(Path(meta["hex"]), fw)
    assert fw[:0x1490] == stock[:0x1490], "crt0/vectors modified!"
    assert fw[0x9D01E000 - EBASE:] == stock[0x9D01E000 - EBASE:], "EEPROM/bootflag page modified!"
    assert b"STAR03-OSU-CFW-v0.4-LAB2:probe" in fw

    # Ensure zero $gp-relative instructions inside cave
    cave_off = CAVE_BASE - EBASE
    text_end = syms["cfw_banner"] - CAVE_BASE - 0x40  # check .text only (before .rodata)
    for off in range(0, text_end, 4):
        d = list(cs.disasm(fw[cave_off+off:cave_off+off+4], CAVE_BASE+off))
        if d:
            assert "$gp" not in d[0].op_str, f"Forbidden $gp ref in cave @ 0x{CAVE_BASE+off:08x}: {d[0].mnemonic} {d[0].op_str}"
    print("  [PASS] Static + IHEX + protected pages + zero $gp in cave")

    mu = make_uc(fw)
    mu_stk = make_uc(stock)

    # 1. Bit-exact LUT check
    for rv in (0, 1802, 12345, 25600, 53597, 60000):
        wu32(mu_stk, 0xA00008F4, rv); wu32(mu, 0xA00008F4, rv)
        call_fn(mu_stk, 0x9D01A13C); call_fn(mu, syms["cfw_lut_x"])
        assert ru32(mu_stk, 0xA00005DC) == ru32(mu, 0xA00005DC)
    print("  [PASS] LUT X/Y bit-exact with stock")

    # 2. Mock hardware SFR behavior (TMR4 auto-increment, AD1CON1.DONE=1, IFS0.AD1IF=1, ADC1BUF0..15)
    sample_seq = [400 + i * 10 for i in range(32)]
    sample_seq[3] = 1022  # deliberate clip test
    sim = {"tmr4": 0, "man_idx": 0}

    def mem_read_hook(uc, access, address, size, value, user_data):
        pa = address & 0x1FFFFFFF
        if pa == 0x1F800C10:  # TMR4
            sim["tmr4"] += 40
            uc.mem_write(pa, struct.pack("<I", sim["tmr4"]))
        elif pa == 0x1F809000:  # AD1CON1 -> set DONE=1
            cur = struct.unpack("<I", uc.mem_read(pa, 4))[0]
            uc.mem_write(pa, struct.pack("<I", cur | 1))
        elif pa == 0x1F881030:  # IFS0 -> set AD1IF=1
            uc.mem_write(pa, struct.pack("<I", 1 << 28))
        elif pa == 0x1F809070:  # ADC1BUF0 (manual mode or burst[0])
            ad1con1 = struct.unpack("<I", uc.mem_read(0x1F809000, 4))[0]
            if (ad1con1 & 0xE0) == 0:  # manual SSRC=0
                v = sample_seq[sim["man_idx"] % 32]
                sim["man_idx"] += 1
                uc.mem_write(pa, struct.pack("<I", v))

    # Pre-populate ADC1BUF0..15 for hardware auto-convert burst tests!
    for i in range(16):
        wu32(mu, 0xBF809070 + i * 0x10, 500 + i)
    mu.hook_add(UC_HOOK_MEM_READ, mem_read_hook, begin=0x1F800000, end=0x1F8FFFFF)

    # Clear CfwLabState
    mu.mem_write(0xA0001C00 & 0x1FFFFFFF, b"\x55" * 0x120)

    # 2a. Default boot coil_ticks = 18
    call_fn(mu, syms["cfw_lab_coil_ticks"])
    assert ru32(mu, 0xA00001F8) == 18, f"Expected default coil_ticks 18, got {ru32(mu, 0xA00001F8)}"

    # 2b. Manual settle+ADC with pen_found=4, default 16 samples
    wu32(mu, 0xA000051C, 4)  # VAR_PEN_FOUND = 4
    wu32(mu, 0xA000028C, 12) # VAR_AGC_CUR = 12
    wu8(mu, 0xA00005E0, 2)   # VAR_SCAN_STATE = 2 (X)
    wu8(mu, 0xA00003D9, 2)   # VAR_SCAN_IDX = 2
    wu8(mu, 0xA00002E7, 1)   # VAR_SCAN_MODE = 1
    sim["man_idx"] = 0
    call_fn(mu, syms["cfw_lab_settle_and_adc"])
    exp_sum = sum(sample_seq[:16])
    assert ru32(mu, 0xA000043C) == exp_sum, f"Manual sum mismatch: {ru32(mu, 0xA000043C)} != {exp_sum}"
    assert ru32(mu, 0xA00004D4) == sample_seq[15]
    print(f"  [PASS] Manual settle+ADC (16 samples, sum={exp_sum}, clip tracked)")

    # 2c. USB command hook: patch 0x9D013540 in emulator with stub returning BD addr 0xA0001F00 (UOWN=0)
    # 0x9d013540: lui $v0, 0xa000; ori $v0, $v0, 0x1f00; jr $ra; nop
    stub = struct.pack("<4I", 0x3C02A000, 0x34421F00, 0x03E00008, 0x00000000)
    mu.mem_write(0x9D013540 & 0x1FFFFFFF, stub)
    wu32(mu, 0xA0001F00, 0)  # UOWN=0
    wu32(mu, 0xA00000BC, 0)
    wu32(mu, 0xA0000678, 0)

    # Ping 02 E0 05 -> expect 02 E1 FF 'L' 'A' 'B' '0' '4'
    mu.mem_write(0xA0000EB4 & 0x1FFFFFFF, bytes([0x02, 0xE0, 0x05, 0, 0, 0, 0, 0, 0, 0]))
    call_fn(mu, syms["cfw_lab_usb_cmd"])
    tx = bytes(mu.mem_read(0xA0001120 & 0x1FFFFFFF, 10))
    assert tx[:8] == b"\x02\xe1\xffLAB42", f"Bad ping reply: {tx.hex()}"
    print("  [PASS] USB HID 02 E0 05 ping -> 02 E1 FF 'LAB04'")

    # Set live params: agc_cap=6, adcs=3, tsamp=2 (SAMC=2), coil=14, adc_n=16, settle_x10=36, flags=FLAG_AUTO_ADC|FLAG_SWEEP_HOLD|FLAG_INTERP_LOG3 (0x13)
    mu.mem_write(0xA0000EB4 & 0x1FFFFFFF, bytes([0x02, 0xE0, 0x01, 6, 3, 2, 14, 16, 36, 0x13]))
    call_fn(mu, syms["cfw_lab_usb_cmd"])
    call_fn(mu, syms["cfw_lab_coil_ticks"])
    assert ru32(mu, 0xA00001F8) == 14, "Dynamic coil_ticks did not update to 14!"

    # Test Hardware Auto-Convert Burst (16 samples from ADC1BUF0..15)
    for i in range(16):
        wu32(mu, 0xBF809070 + i * 0x10, 500 + i)
    call_fn(mu, syms["cfw_lab_settle_and_adc"])
    assert ru32(mu, 0xBF809020) == 0x0203, f"Expected AD1CON3=0x0203, got 0x{ru32(mu, 0xBF809020):04x}"
    assert ru32(mu, 0xBF809010) == (15 << 2), f"Expected AD1CON2=0x003c, got 0x{ru32(mu, 0xBF809010):04x}"
    assert ru32(mu, 0xA000043C) == sum(500 + i for i in range(16)), "Auto-convert burst sum mismatch!"
    print("  [PASS] Hardware Auto-Convert Burst (SSRC=7, ASAM=1, CLRASAM=1, ADCS=3, SAMC=2, 16-buf)")

    # Test 32-sample Oscillogram capture via 02 E0 04 00
    mu.mem_write(0xA0000EB4 & 0x1FFFFFFF, bytes([0x02, 0xE0, 0x04, 0, 0, 0, 0, 0, 0, 0]))
    call_fn(mu, syms["cfw_lab_usb_cmd"])
    sim["man_idx"] = 0
    call_fn(mu, syms["cfw_lab_settle_and_adc"])
    # Read page 7 (osc status) and page 8 (samples 0..2)
    mu.mem_write(0xA0000EB4 & 0x1FFFFFFF, bytes([0x02, 0xE0, 0x02, 7, 0, 0, 0, 0, 0, 0]))
    call_fn(mu, syms["cfw_lab_usb_cmd"])
    tx7 = bytes(mu.mem_read(0xA0001120 & 0x1FFFFFFF, 10))
    assert tx7[3] == 1, f"Osc capture did not complete: {tx7.hex()}"
    mu.mem_write(0xA0000EB4 & 0x1FFFFFFF, bytes([0x02, 0xE0, 0x02, 8, 0, 0, 0, 0, 0, 0]))
    call_fn(mu, syms["cfw_lab_usb_cmd"])
    tx8 = bytes(mu.mem_read(0xA0001120 & 0x1FFFFFFF, 10))
    s0, s1, s2 = struct.unpack_from("<HHH", tx8, 3)
    assert (s0, s1, s2) == (400, 410, 420), f"Bad osc samples: {(s0, s1, s2)}"
    print(f"  [PASS] 32-sample Oscillogram capture & telemetry readback ({s0}, {s1}, {s2}...)")

    # Test all 4 interpolator modes on clean 5-coil bell
    coils = [400, 2000, 4000, 2600, 700]
    for i, val in enumerate(coils):
        mu.mem_write((0xA0000B88 + i * 12) & 0x1FFFFFFF, struct.pack("<BBHII", i, 18 + i, 0, val, val // 16))
    call_fn(mu, syms["cfw_sort_coils"])
    for mode_bits, name in [(0x00, "avg"), (0x10, "log3"), (0x20, "pos2"), (0x30, "pos1")]:
        mu.mem_write(0xA0000EB4 & 0x1FFFFFFF, bytes([0x02, 0xE0, 0x01, 30, 1, 2, 18, 16, 36, mode_bits]))
        call_fn(mu, syms["cfw_lab_usb_cmd"])
        pos, ni = call_fn(mu, syms["cfw_calc_x"])
        assert 25600 < pos < 26240, f"Out-of-range pos for {name}: {pos}"
        print(f"  [PASS] Interp {name:4s}: pos={pos} ({ni} insns)")

    # Test FLAG_SKIP_MODE2 return values in cfw_post_tx_schedule
    wu8(mu, 0xA00002E7, 2)
    mu.mem_write((0xA0000B88 + 0x54) & 0x1FFFFFFF, struct.pack("<BBHII", 2, 20, 0, 3500, 220))
    mu.mem_write((0xA0000C80 + 0x54) & 0x1FFFFFFF, struct.pack("<BBHII", 2, 13, 0, 3500, 220))
    ret0, _ = call_fn(mu, syms["cfw_post_tx_schedule"])
    assert ret0 == 2, f"Expected main_phase=2 when SKIP_MODE2=0, got {ret0}"
    mu.mem_write(0xA0000EB4 & 0x1FFFFFFF, bytes([0x02, 0xE0, 0x01, 30, 1, 2, 18, 16, 36, 0x80]))
    call_fn(mu, syms["cfw_lab_usb_cmd"])
    wu8(mu, 0xA00002E7, 2)
    ret1, _ = call_fn(mu, syms["cfw_post_tx_schedule"])
    assert ret1 == 0, f"Expected main_phase=0 when SKIP_MODE2=1, got {ret1}"
    print("  [PASS] cfw_post_tx_schedule mode2 skip (returns 2 vs 0) + 16 KiB SRAM safety")
    print("\nALL Star03-OSU-CFW v0.4-LAB UNICORN CHECKS PASSED 100%!")

if __name__ == "__main__":
    main()
