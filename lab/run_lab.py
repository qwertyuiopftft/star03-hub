#!/usr/bin/env python3
"""
Star03-OSU-CFW v0.4-LAB Live Hardware Test Bench
Flashes lab probe firmware and runs automated oscillogram + A/B matrix sweep over USB HID.
"""
import argparse, glob, json, math, os, select, struct, subprocess, sys, time
from pathlib import Path

ROOT = Path("/home/teru/osu-coach/tools/star03-cfw")
LAB = ROOT / "lab"
XPPEN_TOOLS = Path("/home/teru/osu-coach/tools/xppen-tools/xppen-tools")
LAB_HEX = LAB / "star03_v04_lab.hex"

FLAG_AUTO_ADC    = 1 << 0
FLAG_SWEEP_HOLD  = 1 << 1
FLAG_DISCARD_2   = 1 << 2
FLAG_NORM_16     = 1 << 3
FLAG_INTERP_LOG3 = 1 << 4
FLAG_INTERP_POS2 = 1 << 5
FLAG_NO_PRESSURE = 1 << 6
FLAG_SKIP_MODE2  = 1 << 7


def otd_active():
    return subprocess.run(["systemctl", "--user", "is-active", "opentabletdriver.service"],
                          capture_output=True, text=True).stdout.strip() == "active"

def otd_stop():
    if otd_active():
        subprocess.run(["systemctl", "--user", "stop", "opentabletdriver.service"], check=False)
        time.sleep(0.6)
        return True
    return False

def otd_start():
    subprocess.run(["systemctl", "--user", "start", "opentabletdriver.service"], check=False)
    time.sleep(1.0)

def find_star03_hidraws():
    nodes = {}
    for sysfs in sorted(glob.glob("/sys/class/hidraw/hidraw*")):
        uev = Path(sysfs) / "device" / "uevent"
        if uev.exists() and "28BD:00000907" in uev.read_text(errors="ignore").upper():
            iface = "?"
            for rel in ("device/../bInterfaceNumber", "device/../../bInterfaceNumber"):
                p = Path(sysfs) / rel
                if p.exists():
                    iface = p.read_text().strip(); break
            nodes[iface] = "/dev/" + Path(sysfs).name
    return nodes


class LabLink:
    def __init__(self):
        self.nodes = find_star03_hidraws()
        if "02" not in self.nodes:
            raise RuntimeError(f"Star 03 interface 02 not found: {self.nodes}")
        self.fds = {}
        for iface, dev in sorted(self.nodes.items()):
            try:
                self.fds[iface] = os.open(dev, os.O_RDWR | os.O_NONBLOCK)
            except OSError:
                pass
        self.fd = self.fds["02"]
        # Drain any stale packets on EP81/EP82/EP83 before switching mode
        self.drain()
        # Activate OTD mode 4 (02 B0 04)
        self._write([0x02, 0xB0, 0x04, 0, 0, 0, 0, 0, 0, 0])
        time.sleep(0.05)
        self.drain()

    def close(self):
        for fd in self.fds.values():
            try: os.close(fd)
            except OSError: pass

    def _write(self, arr):
        os.write(self.fd, bytes(arr[:10] + [0] * (10 - len(arr))))

    def drain(self):
        # Strictly non-blocking drain of ONLY currently queued kernel packets (never blocks on 1000 Hz stream!)
        for fd in self.fds.values():
            for _ in range(512):
                try:
                    pkt = os.read(fd, 64)
                    if not pkt:
                        break
                except BlockingIOError:
                    break

    def query(self, cmd_bytes, expect_page=None, timeout=0.4, retries=5):
        for _ in range(retries):
            self.drain()
            self._write(cmd_bytes)
            deadline = time.monotonic() + timeout
            while time.monotonic() < deadline:
                r, _, _ = select.select(list(self.fds.values()), [], [], 0.01)
                if not r:
                    continue
                for fd in r:
                    for _ in range(64):
                        try:
                            pkt = os.read(fd, 64)
                        except BlockingIOError:
                            break
                        if fd == self.fd and len(pkt) >= 10 and pkt[0] == 0x02 and pkt[1] == 0xE1:
                            if expect_page is None or pkt[2] == expect_page:
                                return pkt[:10]
        raise TimeoutError(f"No 02 E1 reply for cmd={cmd_bytes} expect_page={expect_page}")

    def ping(self):
        pkt = self.query([0x02, 0xE0, 0x05], expect_page=0xFF)
        return pkt[3:8].decode("ascii", errors="replace")

    def set_cfg(self, agc_cap=30, adcs=1, tsamp=2, coil=18, adc_n=16, settle_x10=36, flags=0, press_div=28, precharge_q=0):
        self.query([0x02, 0xE0, 0x06, press_div], expect_page=1)
        self.query([0x02, 0xE0, 0x07, precharge_q], expect_page=6)
        return self.query([0x02, 0xE0, 0x01, agc_cap, adcs, tsamp, coil, adc_n, settle_x10, flags], expect_page=6)

    def reset_stats(self):
        self.query([0x02, 0xE0, 0x03], expect_page=0)

    def read_telem(self):
        p0 = self.query([0x02, 0xE0, 0x02, 0], expect_page=0)
        p1 = self.query([0x02, 0xE0, 0x02, 1], expect_page=1)
        p2 = self.query([0x02, 0xE0, 0x02, 2], expect_page=2)
        p3 = self.query([0x02, 0xE0, 0x02, 3], expect_page=3)
        p4 = self.query([0x02, 0xE0, 0x02, 4], expect_page=4)
        p5 = self.query([0x02, 0xE0, 0x02, 5], expect_page=5)
        p6 = self.query([0x02, 0xE0, 0x02, 6], expect_page=6)
        mx, my = struct.unpack_from("<HH", p0, 3)
        clips, fus, sus = struct.unpack_from("<HHH", p1, 3)
        psx, psy, fmax = struct.unpack_from("<HHH", p2, 3)
        x0, x1, x2 = struct.unpack_from("<HHH", p3, 3)
        x3, x4, y2 = struct.unpack_from("<HHH", p4, 3)
        y0, y1, y3 = struct.unpack_from("<HHH", p5, 3)
        y4, = struct.unpack_from("<H", p6, 3)
        return {
            "max_x": mx, "max_y": my, "agc_x": p0[7], "agc_y": p0[8], "pr2": p0[9],
            "clips": clips, "frame_us": fus, "scan_us": sus, "sweeps_mod": p1[9],
            "peak_sum_x": psx, "peak_sum_y": psy, "frame_us_max": fmax, "pen_found": p2[9],
            "coils_x": [x0, x1, x2, x3, x4], "peak_idx_x": p3[9],
            "coils_y": [y0, y1, y2, y3, y4], "peak_idx_y": p4[9],
            "coil_ticks": p5[9], "adcs": p6[5], "tsamp": p6[6],
            "agc_cap": p6[7], "adc_n": p6[8], "flags": p6[9],
        }

    def capture_osc(self, axis=0, wait_s=1.0):
        self.query([0x02, 0xE0, 0x04, axis], expect_page=7)
        deadline = time.monotonic() + wait_s
        meta = None
        while time.monotonic() < deadline:
            time.sleep(0.02)
            p7 = self.query([0x02, 0xE0, 0x02, 7], expect_page=7)
            if p7[3] == 1:
                meta = {
                    "axis": axis, "agc": p7[4], "pr2": p7[5], "coil_id": p7[6],
                    "settle_us": p7[7] * 10.0 / 60.0, "adcs": p7[8], "tsamp": p7[9],
                }
                break
        if meta is None:
            return None
        samples = []
        for pg in range(8, 19):
            pk = self.query([0x02, 0xE0, 0x02, pg], expect_page=pg)
            a, b, c = struct.unpack_from("<HHH", pk, 3)
            samples.extend([a, b, c])
        meta["samples"] = samples[:32]
        return meta

    def measure_stream(self, duration=1.8, wait_pen=10.0):
        self.reset_stats()
        self.drain()
        t_first = None
        t_last = None
        dts, xs, ys, ps = [], [], [], []
        deadline = time.monotonic() + wait_pen
        while True:
            now = time.monotonic()
            if t_first is not None and (now - t_first) >= duration:
                break
            if t_first is None and now >= deadline:
                return None
            r, _, _ = select.select([self.fd], [], [], 0.02)
            if not r: continue
            while True:
                try: pkt = os.read(self.fd, 64)
                except BlockingIOError: break
                if len(pkt) >= 8 and pkt[0] == 0x02 and (pkt[1] & 0xE0) == 0xA0:
                    ts = time.monotonic()
                    x, y, pr = struct.unpack_from("<HHH", pkt, 2)
                    if t_first is None:
                        t_first = ts
                    else:
                        dts.append((ts - t_last) * 1000.0)
                    t_last = ts
                    xs.append(x); ys.append(y); ps.append(pr)
                    if (ts - t_first) >= duration:
                        break
        if len(dts) < 30:
            return None
        telem = self.read_telem()
        act = [d for d in dts if d < 20.0]
        rps = (len(act) / (sum(act) / 1000.0)) if act else 0.0
        s_dts = sorted(act if act else dts)
        def pct(a, p): return a[min(len(a) - 1, int(len(a) * p))]
        b1 = sum(1 for d in act if d <= 1.45)
        b2 = sum(1 for d in act if 1.45 < d <= 2.45)
        b3 = sum(1 for d in act if d > 2.45)
        na = max(1, len(act))
        mx, my = sum(xs)/len(xs), sum(ys)/len(ys)
        rms_cnt = math.sqrt(sum((x-mx)**2 + (y-my)**2 for x, y in zip(xs, ys)) / len(xs))
        steps = [math.hypot(xs[i]-xs[i-1], ys[i]-ys[i-1]) for i in range(1, len(xs))]
        step_rms = math.sqrt(sum(s*s for s in steps) / max(1, len(steps)))
        W = min(100, max(10, len(xs)//6))
        sx = sy = 0
        hf2 = cnt = 0
        for i in range(len(xs)):
            sx += xs[i]; sy += ys[i]
            if i >= W: sx -= xs[i-W]; sy -= ys[i-W]
            if i >= W - 1:
                mid = i - W//2
                hf2 += (xs[mid] - sx/W)**2 + (ys[mid] - sy/W)**2
                cnt += 1
        hf_rms = math.sqrt(hf2 / max(1, cnt))
        return {
            "n": len(xs), "rps": round(rps, 1),
            "p50": round(pct(s_dts, 0.50), 2), "p95": round(pct(s_dts, 0.95), 2), "p99": round(pct(s_dts, 0.99), 2),
            "b1_pct": round(b1/na*100, 1), "b2_pct": round(b2/na*100, 1), "b3_pct": round(b3/na*100, 1),
            "rms_cnt": round(rms_cnt, 2), "rms_px54": round(rms_cnt / 5.62, 2),
            "hf_rms_cnt": round(hf_rms, 2), "hf_px54": round(hf_rms / 5.62, 2),
            "step_rms": round(step_rms, 2),
            "span_x": max(xs)-min(xs), "span_y": max(ys)-min(ys),
            "p_min": min(ps), "p_max": max(ps),
            "telem": telem,
        }


MATRIX = [
    # (name, agc_cap, adcs, tsamp, coil, adc_n, settle_x10, flags, press_div)
    ("01_base_p1_stk",     30,      1,  2, 18, 16, 36, 0,                                                       28),
    ("02_agc_cap12",       12,      1,  2, 18, 16, 36, 0,                                                       28),
    ("03_agc_cap4",         4,      1,  2, 18, 16, 36, 0,                                                       28),
    ("04_agc_off",          0,      1,  2, 18, 16, 36, 0,                                                       28),
    ("05_agc0_adcs2_t8",    0,      2,  8, 18, 16, 36, 0,                                                       28),
    ("06_agc0_adcs3_t16",   0,      3, 16, 18, 16, 36, 0,                                                       28),
    ("07_agc0_auto_adcs3",  0,      3,  2, 18, 16, 36, FLAG_AUTO_ADC,                                           28),
    ("08_agc0_auto_adcs2",  0,      2,  2, 18, 16, 36, FLAG_AUTO_ADC,                                           28),
    ("09_agc0_auto_adcs1",  0,      1,  2, 18, 16, 36, FLAG_AUTO_ADC,                                           28),
    ("10_agc0_auto_adcs0",  0,      0,  2, 18, 16, 36, FLAG_AUTO_ADC,                                           28),
    ("11_c14_agc4_auto3",   4,      3,  2, 14, 16, 36, FLAG_AUTO_ADC,                                           28),
    ("12_c14_agc0_a2_n24",  0,      2,  2, 14, 24, 36, FLAG_AUTO_ADC | FLAG_NORM_16,                            28),
    ("13_c14_agc0_a1_n32",  0,      1,  2, 14, 32, 36, FLAG_AUTO_ADC | FLAG_NORM_16,                            28),
    ("14_agc0_a2_disc2",    0,      2,  2, 18, 16, 36, FLAG_AUTO_ADC | FLAG_DISCARD_2 | FLAG_NORM_16,           28),
    ("15_nopress_hold_s2",  0,      2,  2, 16, 16, 36, FLAG_AUTO_ADC | FLAG_SWEEP_HOLD | FLAG_NO_PRESSURE | FLAG_SKIP_MODE2, 255),
    ("16_interp_log3",      0,      2,  2, 16, 16, 36, FLAG_AUTO_ADC | FLAG_SWEEP_HOLD | FLAG_NO_PRESSURE | FLAG_INTERP_LOG3, 255),
    ("17_interp_pos2",      0,      2,  2, 16, 16, 36, FLAG_AUTO_ADC | FLAG_SWEEP_HOLD | FLAG_NO_PRESSURE | FLAG_INTERP_POS2, 255),
    ("18_interp_pos1",      0,      2,  2, 16, 16, 36, FLAG_AUTO_ADC | FLAG_SWEEP_HOLD | FLAG_NO_PRESSURE | FLAG_INTERP_LOG3 | FLAG_INTERP_POS2, 255),
]



BASE_FAST = FLAG_AUTO_ADC | FLAG_SWEEP_HOLD | FLAG_NO_PRESSURE | FLAG_SKIP_MODE2
BASE_POS1 = BASE_FAST | FLAG_INTERP_LOG3 | FLAG_INTERP_POS2
BASE_NORM = BASE_FAST | FLAG_NORM_16
BASE_P1N  = BASE_POS1 | FLAG_NORM_16

MATRIX2 = [
    # (name, agc_cap, adcs, tsamp, coil, adc_n, settle_x10, flags, press_div, precharge_q [0.25us/unit])
    # Baseline reference from Round 1 (row 15 & row 18)
    ("01_r1_avg_a2_s6",      0, 2, 2, 16, 16, 36, BASE_FAST,  255,   0),
    ("02_r1_pos1_a2_s6",     0, 2, 2, 16, 16, 36, BASE_POS1,  255,   0),
    # Settle reduction 6us -> 2us -> 1us (RB4->RF1 deadtime)
    ("03_s2_avg_a3_n12",     0, 3, 2, 18, 12, 12, BASE_NORM,  255,   0),
    ("04_s2_pos1_a3_n12",    0, 3, 2, 18, 12, 12, BASE_P1N,   255,   0),
    ("05_s2_pos1_a3_n16",    0, 3, 2, 18, 16, 12, BASE_P1N,   255,   0),
    # INTEGRATOR PEAK-PLATEAU PRE-CHARGE SWEEP (charge 10..28us AFTER RF1=0, then clean ADCS=3 burst!)
    ("06_pre12_a3_n8_avg",   0, 3, 2, 18,  8, 12, BASE_NORM,  255,  48),
    ("07_pre12_a3_n8_pos1",  0, 3, 2, 18,  8, 12, BASE_P1N,   255,  48),
    ("08_pre16_a3_n8_avg",   0, 3, 2, 18,  8, 12, BASE_NORM,  255,  64),
    ("09_pre16_a3_n8_pos1",  0, 3, 2, 18,  8, 12, BASE_P1N,   255,  64),
    ("10_pre20_a3_n8_pos1",  0, 3, 2, 18,  8, 12, BASE_P1N,   255,  80),
    ("11_pre24_a3_n6_pos1",  0, 3, 2, 18,  6, 12, BASE_P1N,   255,  96),
    ("12_pre28_a3_n4_pos1",  0, 3, 2, 18,  4, 12, BASE_P1N,   255, 112),
    ("13_pre16_a3_n10_p1",   0, 3, 2, 18, 10, 12, BASE_P1N,   255,  64),
    # HIGH-POWER COIL EXCITATION (coil=22/24/26!) + INTEGRATOR PLATEAU + ADCS=3!
    ("14_c22_pre14_a3_n8p1", 0, 3, 2, 22,  8, 12, BASE_P1N,   255,  56),
    ("15_c24_pre14_a3_n6p1", 0, 3, 2, 24,  6, 12, BASE_P1N,   255,  56),
    ("16_c26_pre12_a3_n6p1", 0, 3, 2, 26,  6, 12, BASE_P1N,   255,  48),
    ("17_c24_pre16_a4_n6p1", 0, 4, 2, 24,  6, 12, BASE_P1N,   255,  64),
    # Same high-power combo with avg(pos1,pos2) for direct linearity/noise comparison
    ("18_c22_pre14_a3_n8av", 0, 3, 2, 22,  8, 12, BASE_NORM,  255,  56),
]


def cmd_flash(yes=False):
    if not LAB_HEX.exists():
        print("[ERR] Build first: python3 lab/build_lab.py"); sys.exit(1)
    print(f"=== FLASH Star03-OSU-CFW v0.4-LAB ({LAB_HEX.name}) ===")
    if not yes:
        input("Убери перо с планшета (5+ см) и нажми Enter... ")
    was = otd_stop()
    try:
        info = subprocess.run([str(XPPEN_TOOLS), "info", "--runtime-pid", "0907"], capture_output=True, text=True)
        print(info.stdout.strip())
        if "1227" not in info.stdout:
            subprocess.run([str(XPPEN_TOOLS), "dfu", "--runtime-pid", "0907"], check=True)
            time.sleep(1.6)
        subprocess.run([str(XPPEN_TOOLS), "update", str(LAB_HEX)],
                       input="UPDATE 28BD:1227\n", text=True, check=True)
        time.sleep(2.5)
        subprocess.run([str(XPPEN_TOOLS), "info", "--runtime-pid", "0907"], check=False)
        link = LabLink()
        try:
            tag = link.ping()
            print(f"[OK] LAB PROBE ALIVE! Ping reply = '{tag}'")
        finally:
            link.close()
    finally:
        if was: otd_start()


def cmd_sweep(mode: str, dur: float):
    was = otd_stop()
    try:
        link = LabLink()
        try:
            tag = link.ping()
            print(f"[OK] Connected to v0.4-LAB ('{tag}')")
            print(f"\n[*] РЕЖИМ ЗАМЕРА: [{mode.upper()}] — держи перо МАКСИМАЛЬНО неподвижно (~{len(MATRIX)*dur + 5:.0f} сек)!")
            print("    Жду перо над/на планшете...")
            # Wait for first valid pen packet
            probe = link.measure_stream(duration=0.4, wait_pen=20.0)
            if probe is None:
                print("[ERR] Перо не обнаружено!"); return
            print(f"    [+] Перо поймано! (press={probe['p_min']}..{probe['p_max']}, PR2={probe['telem']['pr2']}, AGC={probe['telem']['agc_x']}/{probe['telem']['agc_y']})")

            # 1. Capture 32-sample raw oscillograms at AGC=0, settle = 1us, 3us, 6us
            oscs = []
            print("\n=== 1. ОСЦИЛЛОГРАММЫ ЗАТУХАНИЯ КАТУШКИ X (32 сэмпла подряд, AGC=0, ADCS=1) ===")
            for s10 in (6, 18, 36):
                link.set_cfg(agc_cap=0x80 | 0, adcs=1, tsamp=2, coil=18, adc_n=16, settle_x10=s10, flags=0, press_div=28)
                time.sleep(0.06)
                o = link.capture_osc(axis=0)
                if o:
                    oscs.append(o)
                    print(f"  settle={o['settle_us']:4.1f}us (coil={o['coil_id']}, PR2={o['pr2']}, agc={o['agc']}): {o['samples'][:16]}")
                    print(f"    samples[16..31]: {o['samples'][16:]}")
            # Also capture at stock AGC (auto) + settle=6us
            link.set_cfg(agc_cap=30, adcs=1, tsamp=2, coil=18, adc_n=16, settle_x10=36, flags=0, press_div=28)
            time.sleep(0.10)
            o_stk = link.capture_osc(axis=0)
            if o_stk:
                oscs.append(o_stk)
                print(f"  stock AGC={o_stk['agc']} settle=6.0us (coil={o_stk['coil_id']}, PR2={o_stk['pr2']}): {o_stk['samples'][:16]}")

            # 2. Run automated A/B Matrix
            print(f"\n=== 2. ЖИВАЯ МАТРИЦА A/B ({mode.upper()}, {dur:.1f}s / точка) ===")
            hdr = f"{'NAME':<20} {'RPS':>6} {'1ms%':>5} {'p95':>5} {'f_us':>5} {'s_us':>5} {'HF_px':>5} {'RMSpx':>5} {'step':>5} {'maxXY':>9} {'clip':>5} {'AGC':>5} {'PR2':>3} {'Pmax':>4}"
            print(hdr)
            print("-" * len(hdr))
            results = []
            mat = MATRIX2 if mode == "round2" else MATRIX
            for row in mat:
                if len(row) == 10:
                    name, ac, adcs, tsamp, coil, adc_n, s10, flg, pdiv, preq = row
                else:
                    name, ac, adcs, tsamp, coil, adc_n, s10, flg, pdiv = row; preq = 0
                link.set_cfg(agc_cap=ac, adcs=adcs, tsamp=tsamp, coil=coil, adc_n=adc_n, settle_x10=s10, flags=flg, press_div=pdiv, precharge_q=preq)
                time.sleep(0.12)  # let AGC/ADC settle
                m = link.measure_stream(duration=dur, wait_pen=4.0)
                if m is None:
                    print(f"{name:<20}  [NO PEN / DROPPED]")
                    results.append({"name": name, "error": "no_pen"})
                    continue
                t = m["telem"]
                print(f"{name:<20} {m['rps']:6.1f} {m['b1_pct']:5.1f} {m['p95']:5.2f} {t['frame_us']:5d} {t['scan_us']:5d} {m['hf_px54']:5.2f} {m['rms_px54']:5.2f} {m['step_rms']:5.1f} {t['max_x']:4d}/{t['max_y']:<4d} {t['clips']:5d} {t['agc_x']:2d}/{t['agc_y']:<2d} {t['pr2']:3d} {m['p_max']:4d}")
                results.append({"name": name, "cfg": row[1:], "meas": m})

            # Restore safe default baseline
            link.set_cfg(agc_cap=30, adcs=1, tsamp=2, coil=18, adc_n=16, settle_x10=36, flags=0, press_div=28)
            out_path = LAB / f"results_{mode}.json"
            out_path.write_text(json.dumps({"mode": mode, "oscs": oscs, "matrix": results}, indent=2) + "\n")
            print(f"\n[OK] Сохранено в {out_path}")
        finally:
            link.close()
    finally:
        if was: otd_start()


def main():
    sys.stdout.reconfigure(line_buffering=True)
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd")
    p_fl = sub.add_parser("flash")
    p_fl.add_argument("-y", "--yes", action="store_true")
    p_sw = sub.add_parser("sweep")
    p_sw.add_argument("mode", choices=["hover", "press", "drag", "round2"])
    p_sw.add_argument("--dur", type=float, default=1.6)
    p_pg = sub.add_parser("ping")
    args = ap.parse_args()
    if args.cmd == "flash":
        cmd_flash(args.yes)
    elif args.cmd == "sweep":
        cmd_sweep(args.mode, args.dur)
    elif args.cmd == "ping":
        was = otd_stop()
        try:
            link = LabLink()
            try:
                print("Ping:", link.ping())
                print("Telem:", json.dumps(link.read_telem(), indent=2))
            finally:
                link.close()
        finally:
            if was: otd_start()
    else:
        ap.print_help()


if __name__ == "__main__":
    main()
