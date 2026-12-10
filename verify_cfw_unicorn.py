#!/usr/bin/env python3
"""
Star03-OSU-CFW v0.4.0 — Strict 16 KiB SRAM + MIPS32 Unicorn Verifier & DSP Benchmark
Target: PIC32MX230F128H (rev A2, 128 KiB Flash, 16 KiB SRAM 0xA0000000..0xA0003FFF)
"""
import json, math, random, struct
from pathlib import Path
import capstone
from unicorn import Uc, UC_ARCH_MIPS, UC_MODE_MIPS32, UC_MODE_LITTLE_ENDIAN, UC_HOOK_CODE, UC_HOOK_MEM_READ
from unicorn.mips_const import *

EBASE = 0x9D006000
CAVE_BASE = 0x9D01B800
STOP_ADDR = 0x9D006010
ROOT = Path("/home/teru/osu-coach/tools/star03-cfw")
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


def call_fn(mu, addr, max_insns=80000):
    for r, v in CANARIES.items(): mu.reg_write(r, v)
    mu.reg_write(UC_MIPS_REG_RA, STOP_ADDR)
    cnt = [0]
    h = mu.hook_add(UC_HOOK_CODE, lambda u, a, s, d: cnt.__setitem__(0, cnt[0] + 1))
    mu.emu_start(addr, STOP_ADDR, count=max_insns)
    mu.hook_del(h)
    assert mu.reg_read(UC_MIPS_REG_PC) == STOP_ADDR, f"PC=0x{mu.reg_read(UC_MIPS_REG_PC):08x}"
    for r, exp in CANARIES.items():
        assert mu.reg_read(r) == exp, f"ABI VIOLATION reg {r}"
    return mu.reg_read(UC_MIPS_REG_V0), cnt[0]


def wu32(mu, a, v): mu.mem_write(a & 0x1FFFFFFF, struct.pack("<I", v & 0xFFFFFFFF))
def ru32(mu, a): return struct.unpack("<I", mu.mem_read(a & 0x1FFFFFFF, 4))[0]
def wu8(mu, a, v): mu.mem_write(a & 0x1FFFFFFF, bytes([v & 0xFF]))
def ru8(mu, a): return mu.mem_read(a & 0x1FFFFFFF, 1)[0]


def step_flt(mu, fn, rx, ry):
    wu32(mu, 0xA00005DC, int(round(rx))); wu32(mu, 0xA00004F8, int(round(ry)))
    _, ni = call_fn(mu, fn)
    return ru32(mu, 0xA0000AE4), ru32(mu, 0xA0000AE8), ni


def verify_profile(entry: dict, stock_bytes: bytes):
    pid, cfg = entry["id"], entry["config"]
    syms = {k: int(v, 16) for k, v in entry["symbols"].items()}
    fw = Path(entry["bin"]).read_bytes()
    print(f"\n==================== VERIFYING [{entry['short']}] {pid} ====================")
    assert len(fw) == 102400 and Path(entry["hex"]).stat().st_size == 281644
    verify_ihex(Path(entry["hex"]), fw)
    assert fw[:0x1490] == stock_bytes[:0x1490]
    assert fw[0x9D01E000 - EBASE:] == stock_bytes[0x9D01E000 - EBASE:]
    assert f"STAR03-OSU-CFW-v0.4.0:{pid}".encode() in fw

    mu = make_uc(fw)
    mu_stk = make_uc(stock_bytes)

    # 1. LUT bit-exact check
    for rv in (0, 1802, 12345, 25600, 53597, 60000):
        wu32(mu_stk, 0xA00008F4, rv); wu32(mu, 0xA00008F4, rv)
        call_fn(mu_stk, 0x9D01A13C); call_fn(mu, syms["cfw_lut_x"])
        assert ru32(mu_stk, 0xA00005DC) == ru32(mu, 0xA00005DC)

    # 2. Verify cfw_settle_and_adc (both discovery manual 16-sample and tracking hardware ADCS=4 6-sample plateau burst!)
    sim = {"tmr4": 0}
    def mem_read_hook(uc, access, address, size, value, user_data):
        pa = address & 0x1FFFFFFF
        if pa == 0x1F800C10:
            sim["tmr4"] += 200
            uc.mem_write(pa, struct.pack("<I", sim["tmr4"]))
        elif pa == 0x1F809000:
            cur = struct.unpack("<I", uc.mem_read(pa, 4))[0]
            uc.mem_write(pa, struct.pack("<I", cur | 1))
        elif pa == 0x1F881030:
            uc.mem_write(pa, struct.pack("<I", 1 << 28))

    mu.hook_add(UC_HOOK_MEM_READ, mem_read_hook, begin=0x1F800000, end=0x1F8FFFFF)
    mu.mem_write(0xA0001C00 & 0x1FFFFFFF, b"\x55" * 0x100)

    # Discovery (pen_found < 4) -> manual 16 samples
    wu32(mu, 0xA000051C, 0)
    wu32(mu, 0xBF809070, 100)
    call_fn(mu, syms["cfw_settle_and_adc"])
    assert ru32(mu, 0xA000043C) == 1600, f"Discovery sum mismatch: {ru32(mu, 0xA000043C)}"

    # Tracking (pen_found = 4) -> auto-convert ADCS=4, SAMC=2, N=6 plateau burst normalized to 16-sample scale!
    wu32(mu, 0xA000051C, 4)
    wu32(mu, 0xA000028C, 0)
    for i in range(6):
        wu32(mu, 0xBF809070 + i * 0x10, 240 + i * 4)
    _, ni_adc = call_fn(mu, syms["cfw_settle_and_adc"])
    assert ru32(mu, 0xBF809020) == ((cfg["samc"] << 8) | cfg["adcs"]), "AD1CON3 mismatch!"
    assert ru32(mu, 0xBF809010) == ((cfg["adc_samples"] - 1) << 2), "AD1CON2 SMPI mismatch!"
    exp_raw = sum(240 + i * 4 for i in range(6))
    exp_norm = (exp_raw * 683) >> 8
    assert ru32(mu, 0xA000043C) == exp_norm, f"Normalized sum mismatch: {ru32(mu, 0xA000043C)} != {exp_norm}"
    assert ru32(mu, 0xA00004D4) == 260
    print(f"  [PASS] Integrator Plateau + Auto-ADC (ADCS={cfg['adcs']}, SAMC={cfg['samc']}, N={cfg['adc_samples']}, {ni_adc} insns, norm_sum={exp_norm})")

    # 3. Verify Direct State-6 Crop & USB TX Buffer Pack (mode 4 OTD + mode 2 compatibility!)
    wu8(mu, 0xA0000245, 4)  # VAR_USB_MODE = 4 (OTD)
    wu32(mu, 0xA0000AF0, 0)
    ox, oy, _ = step_flt(mu, syms["cfw_stage1_filter"], 25000, 15000)
    assert (ox, oy) == (25000, 15000)
    pkt_x = struct.unpack("<H", mu.mem_read(0xA000087B & 0x1FFFFFFF, 2))[0]
    pkt_y = struct.unpack("<H", mu.mem_read(0xA000087D & 0x1FFFFFFF, 2))[0]
    assert pkt_x == 25000 - 3233 and pkt_y == 15000 - 3122, f"Bad USB crop: {(pkt_x, pkt_y)}"
    assert ru8(mu, 0xA00002E7) == 2 and ru8(mu, 0xA00005E0) == 0 and ru8(mu, 0xA0000605) == 0

    # 4. Verify Scheduler (Pure-OSU 1000 Hz + initial sweep + rolling peak-drop auto-retune vs Full-Pressure!)
    mu.mem_write(0xA0001C00 & 0x1FFFFFFF, b"\x55" * 0x100)
    wu32(mu, 0xA000051C, 4)
    mu.mem_write((0xA0000B88 + 0x54) & 0x1FFFFFFF, struct.pack("<BBHII", 2, 20, 0, 3400, 260))
    mu.mem_write((0xA0000C80 + 0x54) & 0x1FFFFFFF, struct.pack("<BBHII", 2, 13, 0, 3400, 260))
    wu8(mu, 0xA00002E7, 2); wu8(mu, 0xA0000605, 0); wu8(mu, 0xA00006B3, 9)
    phase0, _ = call_fn(mu, syms["cfw_post_tx_schedule"])
    assert phase0 == 0 and ru8(mu, 0xA00006B3) == 0
    if cfg["pure_osu"]:
        # Frame 1 triggers 1 initial sweep to lock PR2
        assert ru8(mu, 0xA00002E7) == 0, "Expected 1 initial sweep on pen-enter!"
        # Next 100 healthy frames MUST stay in mode=1 (1000.0 Hz, ZERO sweeps!)
        sweeps = 0
        for _ in range(100):
            wu8(mu, 0xA00002E7, 2); wu8(mu, 0xA0000605, 0)
            p, _ = call_fn(mu, syms["cfw_post_tx_schedule"])
            assert p == 0
            if ru8(mu, 0xA00002E7) == 0: sweeps += 1
        assert sweeps == 0, f"Pure-OSU had unexpected sweeps: {sweeps}"
        # Sudden spinner LC detuning (peak drops 3400 -> 1500 < 5/8 rolling peak!) MUST trigger instant retune!
        mu.mem_write((0xA0000B88 + 0x54) & 0x1FFFFFFF, struct.pack("<BBHII", 2, 20, 0, 1500, 110))
        wu8(mu, 0xA00002E7, 2); wu8(mu, 0xA0000605, 0)
        call_fn(mu, syms["cfw_post_tx_schedule"])
        assert ru8(mu, 0xA00002E7) == 0, "Rolling peak-drop auto-retune did NOT fire!"
        print("  [PASS] Pure-OSU 1000.0 Hz Scheduler (1 init sweep, 0 mid-play sweeps, instant peak-drop auto-retune, mode2 skipped)")
    else:
        sweeps = 0
        for _ in range(cfg["press_div_idle"] * 2):
            wu8(mu, 0xA00002E7, 2); wu8(mu, 0xA0000605, 0)
            call_fn(mu, syms["cfw_post_tx_schedule"])
            if ru8(mu, 0xA00002E7) == 0: sweeps += 1
        assert sweeps == 2, f"Expected 2 idle sweeps, got {sweeps}"
        print(f"  [PASS] Full-Pressure Scheduler (idle 1/{cfg['press_div_idle']} / move 1/{cfg['press_div']}, sweep-hold + mode2 skipped)")

    # 5. Verify Sweep-Hold + 1-Frame Teleport Guard (on ALL profiles!)
    fn_f = syms["cfw_stage1_filter"]
    wu32(mu, 0xA0000AF0, 0)
    step_flt(mu, fn_f, 25000, 15000)
    gx, _, _ = step_flt(mu, fn_f, 30000, 15000)  # +5000 cnt single-frame glitch!
    assert gx == 25000, f"1-frame teleport NOT blocked: {gx}"
    gx2, _, _ = step_flt(mu, fn_f, 25002, 15000)
    assert abs(gx2 - 25002) <= 2

    if cfg["filter_mode"] == 0:
        print(f"  [PASS] Pure RAW + Fast Crop/Pack + Teleport Guard (0.00ms lag)")
        return

    # 6. Verify RadialHyper v0.4 CRISP DSP metrics on p3
    rng = random.Random(2026)
    wu32(mu, 0xA0000AF0, 0)
    raw_e, out_e = [], []
    for _ in range(180):
        rx, ry = 25000 + rng.gauss(0, 11), 15000 + rng.gauss(0, 11)
        ox, oy, _ = step_flt(mu, fn_f, rx, ry)
        raw_e.append((rx, ry)); out_e.append((ox, oy))
    emr_raw = math.sqrt(sum((x-25000)**2 + (y-15000)**2 for x,y in raw_e[20:]) / 160)
    emr_out = math.sqrt(sum((x-25000)**2 + (y-15000)**2 for x,y in out_e[20:]) / 160)

    # Fast jump + instant stop (0 overshoot)
    wu32(mu, 0xA0000AF0, 0)
    step_flt(mu, fn_f, 20000, 15000)
    for k in range(1, 9):
        ox, _, _ = step_flt(mu, fn_f, 20000 + k * 180, 15000)
    j_lag = (20000 + 8 * 180) - ox
    max_ov = 0
    for _ in range(10):
        ox, _, _ = step_flt(mu, fn_f, 21440, 15000)
        max_ov = max(max_ov, ox - 21440)
    assert max_ov <= 1 and emr_out < emr_raw * 0.4
    print(f"  [PASS] RadialHyper v0.4 CRISP (Inner=2.85px/Outer=9.25px): static {emr_raw:.1f}->{emr_out:.1f} cnts (~{emr_out/5.62:.2f}px), jump_lag={j_lag}, overshoot=+{max_ov}")


def main():
    stock = STOCK_BIN.read_bytes()
    manifest = json.loads((ROOT / "profiles" / "manifest.json").read_text())
    for e in manifest:
        verify_profile(e, stock)
    print("\n===========================================================================")
    print("ALL 4 Star03-OSU-CFW v0.4.0 PROFILES PASSED 100% 16KiB-SRAM UNICORN TESTS!")
    print("===========================================================================")


if __name__ == "__main__":
    main()
