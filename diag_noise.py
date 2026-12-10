#!/usr/bin/env python3
"""
Deep Signal/Noise Diagnostic for Star03-OSU-CFW:
Measures frame-to-frame noise vs slow drift, checks correlation with pressure-sweep
frames (dt > 1.5ms), and computes real frequency spectrum (DFT 1..450 Hz) of X/Y noise!
"""
import glob, math, os, select, struct, subprocess, sys, time
from pathlib import Path

def otd_active():
    return subprocess.run(["systemctl", "--user", "is-active", "opentabletdriver.service"],
                          capture_output=True, text=True).stdout.strip() == "active"

def find_star03():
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

def main():
    dur = float(sys.argv[1]) if len(sys.argv) > 1 else 3.5
    was = otd_active()
    if was:
        subprocess.run(["systemctl", "--user", "stop", "opentabletdriver.service"], check=False)
        time.sleep(0.5)
    fds = []
    try:
        nodes = find_star03()
        if not nodes:
            print("[ERR] Star 03 not found!"); return
        for iface, dev in sorted(nodes.items()):
            try: fds.append((iface, os.open(dev, os.O_RDWR | os.O_NONBLOCK)))
            except OSError: pass
        for iface, fd in fds:
            if iface == "02":
                os.write(fd, bytes([0x02, 0xB0, 0x04, 0, 0, 0, 0, 0, 0, 0]))
                time.sleep(0.05)

        print(f"[*] ДИАГНОСТИКА ШУМА ({dur:.1f}s): держи перо МАКСИМАЛЬНО неподвижно (или обопри руку)...")
        poll_fds = [fd for _, fd in fds]
        pkts = []  # (t_ms, x, y, p, btn)
        t0 = None
        deadline = time.monotonic() + dur + 10.0
        while True:
            now = time.monotonic()
            if t0 is not None and (now - t0) >= dur:
                break
            if t0 is None and now >= deadline:
                print("[ERR] Перо не обнаружено!"); return
            r, _, _ = select.select(poll_fds, [], [], 0.05)
            for fd in r:
                try: d = os.read(fd, 64)
                except BlockingIOError: continue
                if len(d) >= 8 and d[0] == 0x02 and (d[1] & 0xE0) == 0xA0:
                    ts = time.monotonic()
                    if t0 is None:
                        t0 = ts; print("    [+] Запись пошла...")
                    x, y, p = struct.unpack_from("<HHH", d, 2)
                    pkts.append(((ts - t0) * 1000.0, x, y, p, d[1]))

        n = len(pkts)
        if n < 100:
            print(f"[ERR] Мало пакетов: {n}"); return

        xs = [q[1] for q in pkts]
        ys = [q[2] for q in pkts]
        ps = [q[3] for q in pkts]
        ts = [q[0] for q in pkts]
        dts = [ts[i] - ts[i-1] for i in range(1, n)]
        dxs = [xs[i] - xs[i-1] for i in range(1, n)]
        dys = [ys[i] - ys[i-1] for i in range(1, n)]
        steps = [math.hypot(dx, dy) for dx, dy in zip(dxs, dys)]

        mx, my = sum(xs)/n, sum(ys)/n
        tot_rms = math.sqrt(sum((x-mx)**2 + (y-my)**2 for x, y in zip(xs, ys))/n)
        step_rms = math.sqrt(sum(s*s for s in steps)/len(steps))
        s_steps = sorted(steps)
        def pct(arr, p): return arr[min(len(arr)-1, int(len(arr)*p))]

        # Check correlation of steps with dt > 1.5ms (pressure sweep frames!)
        steps_1ms = [steps[i] for i in range(len(dts)) if dts[i] <= 1.45]
        steps_gt1 = [steps[i] for i in range(len(dts)) if 1.45 < dts[i] < 10.0]
        # Also check NEXT frame after dt > 1.5ms!
        steps_after_p = [steps[i+1] for i in range(len(dts)-1) if 1.45 < dts[i] < 10.0]

        # Band split via moving averages: slow drift (<5 Hz = 150-frame window) vs HF noise (>5 Hz)
        W = 150
        sx_run = sy_run = 0
        slow_e2 = hf_e2 = 0.0
        cnt_b = 0
        for i in range(n):
            sx_run += xs[i]; sy_run += ys[i]
            if i >= W:
                sx_run -= xs[i-W]; sy_run -= ys[i-W]
            if i >= W - 1:
                lx = sx_run / W; ly = sy_run / W
                mid = i - W // 2
                slow_e2 += (lx - mx)**2 + (ly - my)**2
                hf_e2   += (xs[mid] - lx)**2 + (ys[mid] - ly)**2
                cnt_b += 1
        slow_rms = math.sqrt(slow_e2 / max(1, cnt_b))
        hf_rms   = math.sqrt(hf_e2 / max(1, cnt_b))

        # Rough DFT on last 1024 samples (centered) to find dominant noise frequencies!
        M = min(1024, n)
        fs = (M - 1) / ((ts[-1] - ts[-M]) / 1000.0)
        xseg = [xs[-M+i] - mx for i in range(M)]
        yseg = [ys[-M+i] - my for i in range(M)]
        freqs = []
        for k in range(1, min(480, M // 2)):
            f_hz = k * fs / M
            if f_hz > 450: break
            # Goertzel / direct cos-sin
            w = 2.0 * math.pi * k / M
            cw, sw = math.cos(w), math.sin(w)
            rx = ix = ry = iy = 0.0
            # Fast recurrence
            c, s = 1.0, 0.0
            for i in range(M):
                rx += xseg[i] * c; ix -= xseg[i] * s
                ry += yseg[i] * c; iy -= yseg[i] * s
                c, s = c * cw - s * sw, s * cw + c * sw
            amp = (math.hypot(rx, ix) + math.hypot(ry, iy)) / M
            freqs.append((amp, f_hz))
        freqs.sort(reverse=True)

        print(f"\n================ ГЛУБОКАЯ ДИАГНОСТИКА ШУМА ({n} pkts, fs={fs:.1f} Hz) ================")
        print(f"  Общий RMS (span X={max(xs)-min(xs)}, Y={max(ys)-min(ys)}): {tot_rms:.1f} cnts ({tot_rms/5.73:.2f} px @ 55mm)")
        print(f"  Разложение сигнала:")
        print(f"    Медленный дрейф (<6 Hz, рука/тепло) : {slow_rms:.1f} cnts ({slow_rms/5.73:.2f} px)")
        print(f"    Высокочастотный шум (>6 Hz, EMR)    : {hf_rms:.1f} cnts ({hf_rms/5.73:.2f} px)")
        print(f"  Шаг кадр-к-кадру (1ms delta):")
        print(f"    RMS={step_rms:.2f} | p50={pct(s_steps,0.50):.1f} | p90={pct(s_steps,0.90):.1f} | p99={pct(s_steps,0.99):.1f} | max={s_steps[-1]:.1f} cnts")
        if steps_1ms and steps_gt1:
            print(f"  Корреляция со сканом давления:")
            print(f"    На 1ms кадрах     : avg_step = {sum(steps_1ms)/len(steps_1ms):.2f} cnts (max={max(steps_1ms):.1f})")
            print(f"    На pressure кадре : avg_step = {sum(steps_gt1)/len(steps_gt1):.2f} cnts (max={max(steps_gt1):.1f})")
            print(f"    Сразу ПОСЛЕ press : avg_step = {sum(steps_after_p)/len(steps_after_p):.2f} cnts (max={max(steps_after_p):.1f})")
        print(f"  Давление: min={min(ps)}, max={max(ps)} | Пример 15 подряд X: {xs[n//2:n//2+15]}")
        print(f"  Пример 15 подряд Y: {ys[n//2:n//2+15]}")
        print(f"  Топ-8 частот в спектре шума (FFT):")
        for amp, fhz in freqs[:8]:
            print(f"    {fhz:6.1f} Hz : amp = {amp:5.2f} cnts")
        print("=========================================================================")
    finally:
        for _, fd in fds:
            try: os.close(fd)
            except OSError: pass
        if was:
            subprocess.run(["systemctl", "--user", "start", "opentabletdriver.service"], check=False)

if __name__ == "__main__":
    main()
