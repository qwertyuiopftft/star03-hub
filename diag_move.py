#!/usr/bin/env python3
"""
Movement Quality Diagnostic for Star03-OSU-CFW:
Captures 4s of raw HID pen movement (circles + fast lines) and detects:
- Frozen/duplicate frames while moving (sweep_hold / teleport guard / USB dup)
- Velocity & acceleration spikes / direction reversals (pos1 S-curve / coil-crossing jumps)
- Timing spikes (>1.45ms pressure sweeps or drops during movement)
- Smoothness (2nd-derivative jerk RMS vs speed)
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
                if p.exists(): iface = p.read_text().strip(); break
            nodes[iface] = "/dev/" + Path(sysfs).name
    return nodes

def main():
    dur = float(sys.argv[1]) if len(sys.argv) > 1 else 4.0
    was = otd_active()
    if was:
        subprocess.run(["systemctl", "--user", "stop", "opentabletdriver.service"], check=False)
        time.sleep(0.5)
    fds = []
    try:
        nodes = find_star03()
        for iface, dev in sorted(nodes.items()):
            try: fds.append((iface, os.open(dev, os.O_RDWR | os.O_NONBLOCK)))
            except OSError: pass
        for iface, fd in fds:
            if iface == "02":
                os.write(fd, bytes([0x02, 0xB0, 0x04, 0,0,0,0,0,0,0]))
                time.sleep(0.05)

        print(f"[*] ТЕСТ ДВИЖЕНИЯ ({dur:.1f}s): рисуй плавные круги + быстрые диагональные линии по рабочей зоне...")
        poll_fds = [fd for _, fd in fds]
        pkts = []
        t0 = None
        deadline = time.monotonic() + dur + 10.0
        while True:
            now = time.monotonic()
            if t0 is not None and (now - t0) >= dur: break
            if t0 is None and now >= deadline:
                print("[ERR] Перо не обнаружено!"); return
            r, _, _ = select.select(poll_fds, [], [], 0.02)
            for fd in r:
                while True:
                    try: d = os.read(fd, 64)
                    except BlockingIOError: break
                    if len(d) >= 8 and d[0] == 0x02 and (d[1] & 0xE0) == 0xA0:
                        ts = time.monotonic()
                        if t0 is None:
                            t0 = ts; print("    [+] Запись пошла...")
                        x, y, p = struct.unpack_from("<HHH", d, 2)
                        pkts.append(((ts - t0)*1000.0, x, y, p))

        n = len(pkts)
        if n < 100: print(f"[ERR] Мало пакетов: {n}"); return

        # Drop initial buffered burst (dt < 0.2ms)
        clean = [pkts[0]]
        for q in pkts[1:]:
            if (q[0] - clean[-1][0]) >= 0.2:
                clean.append(q)
        pkts = clean; n = len(pkts)

        dts = [pkts[i][0] - pkts[i-1][0] for i in range(1, n)]
        vx  = [pkts[i][1] - pkts[i-1][1] for i in range(1, n)]
        vy  = [pkts[i][2] - pkts[i-1][2] for i in range(1, n)]
        spd = [math.hypot(a, b) for a, b in zip(vx, vy)]

        # Detect frozen frames WHILE moving (prev_spd > 20 and next_spd > 20, cur_spd == 0)
        frozen_while_moving = []
        big_accel = []
        rev_glitches = []
        for i in range(1, len(spd) - 1):
            if dts[i] > 10.0 or dts[i-1] > 10.0: continue
            if spd[i-1] > 20 and spd[i+1] > 20 and spd[i] <= 2:
                frozen_while_moving.append((pkts[i+1][0], spd[i-1], spd[i], spd[i+1], dts[i]))
            ax = vx[i] - vx[i-1]; ay = vy[i] - vy[i-1]
            acc = math.hypot(ax, ay)
            if spd[i-1] > 25 and acc > max(80.0, spd[i-1] * 0.9):
                big_accel.append((pkts[i+1][0], spd[i-1], spd[i], acc, dts[i], pkts[i+1][1], pkts[i+1][2]))
            # Backward glitch along velocity vector while moving fast
            dot = vx[i]*vx[i-1] + vy[i]*vy[i-1]
            if spd[i-1] > 40 and spd[i] > 15 and dot < -0.3 * spd[i-1] * spd[i]:
                rev_glitches.append((pkts[i+1][0], vx[i-1], vy[i-1], vx[i], vy[i]))

        # Acceleration (2nd diff) RMS during smooth motion (spd 20..250)
        accs = [math.hypot(vx[i]-vx[i-1], vy[i]-vy[i-1]) for i in range(1, len(spd)) if 20 <= spd[i-1] <= 250 and dts[i] < 5.0]
        acc_rms = math.sqrt(sum(a*a for a in accs)/max(1, len(accs)))
        s_acc = sorted(accs) if accs else [0]
        def pct(a, p): return a[min(len(a)-1, int(len(a)*p))]

        gt145 = [d for d in dts if 1.45 < d < 20.0]
        lifts = [d for d in dts if d >= 20.0]
        print(f"\n================ ДИАГНОСТИКА ДВИЖЕНИЯ ({n} pkts) ================")
        print(f"  RPS активный       : {(len(dts)-len(lifts)) / (sum(d for d in dts if d < 20.0)/1000.0):.1f} Hz | >1.45ms: {len(gt145)} | отрывов: {len(lifts)}")
        print(f"  Скорость (cnts/ms) : p50={pct(sorted(spd),0.5):.1f} | p90={pct(sorted(spd),0.9):.1f} | max={max(spd):.1f}")
        print(f"  Рывок/ускорение    : RMS={acc_rms:.1f} cnts ({acc_rms/5.62:.2f} px) | p50={pct(s_acc,0.5):.1f} | p95={pct(s_acc,0.95):.1f} | p99={pct(s_acc,0.99):.1f} | max={s_acc[-1]:.1f}")
        print(f"  Замираний на ходу  : {len(frozen_while_moving)} (dx=dy=0 при скорости >20)")
        print(f"  Резких скачков acc : {len(big_accel)} | Откатов назад (reversals): {len(rev_glitches)}")
        if frozen_while_moving:
            print("  Примеры замираний  :", [(round(t,1), round(s0,1), round(s1,1), round(s2,1), round(dt,2)) for t,s0,s1,s2,dt in frozen_while_moving[:5]])
        if big_accel:
            print("  Примеры скачков acc:", [(round(t,1), round(s0,1), round(s1,1), round(ac,1), round(dt,2), x, y) for t,s0,s1,ac,dt,x,y in big_accel[:6]])
        # Save raw trace for deeper inspection!
        Path("/tmp/move_trace.txt").write_text("\n".join(f"{t:.3f} {x} {y} {p}" for t,x,y,p in pkts) + "\n")
        print("  Сырой трек сохранён в /tmp/move_trace.txt")
        print("=================================================================")
    finally:
        for _, fd in fds:
            try: os.close(fd)
            except OSError: pass
        if was:
            subprocess.run(["systemctl", "--user", "start", "opentabletdriver.service"], check=False)

if __name__ == "__main__":
    main()
