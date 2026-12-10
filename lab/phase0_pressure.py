#!/usr/bin/env python3
"""Phase 0: pressure/button scheduler cost on the v0.4-LAB firmware.

Flashes nothing. Requires the lab probe already running:
    python3 lab/run_lab.py flash -y
    python3 lab/phase0_pressure.py

The script stops OTD while measuring, holds the pen stationary, and compares:
  - no pressure + skip mode 2 (p1-like baseline);
  - no pressure, mode 2 enabled (Express Keys / button scan cost);
  - pressure decimators 128/64/32/16/8/4/2;
  - same with the p1 v0.4 analog front-end (coil=24, pre=16us, ADCS=4, n=6).

Output: lab/results_pressure.json
"""

from __future__ import annotations

import json
import statistics
import sys
import time
from pathlib import Path

from run_lab import (
    FLAG_AUTO_ADC,
    FLAG_NO_PRESSURE,
    FLAG_SKIP_MODE2,
    FLAG_SWEEP_HOLD,
    LAB,
    LabLink,
    otd_start,
    otd_stop,
)

# p1 v0.4.0 analog front-end, as measured in lab/results_round2.json row 17.
P1_FRONT = dict(agc_cap=0, adcs=4, tsamp=2, coil=24, adc_n=6, settle_x10=12, precharge_q=64)

NO_PRESSURE_SKIP = FLAG_AUTO_ADC | FLAG_SWEEP_HOLD | FLAG_NO_PRESSURE | FLAG_SKIP_MODE2
NO_PRESSURE_MODE2 = FLAG_AUTO_ADC | FLAG_SWEEP_HOLD | FLAG_NO_PRESSURE
PRESSURE = FLAG_AUTO_ADC | FLAG_SWEEP_HOLD

CONFIGS = [
    ("baseline_p1_skip", NO_PRESSURE_SKIP, 255),
    ("nopress_mode2", NO_PRESSURE_MODE2, 255),
    ("press_128", PRESSURE, 128),
    ("press_64", PRESSURE, 64),
    ("press_32", PRESSURE, 32),
    ("press_16", PRESSURE, 16),
    ("press_8", PRESSURE, 8),
    ("press_4", PRESSURE, 4),
    ("press_2", PRESSURE, 2),
]


def median_run(link: LabLink, duration: float, repeats: int = 3) -> dict:
    runs = []
    for _ in range(repeats):
        m = link.measure_stream(duration=duration, wait_pen=8.0)
        if m is None:
            continue
        runs.append(m)
        time.sleep(0.15)
    if not runs:
        return {"error": "no_pen"}

    def med(key: str) -> float:
        return round(statistics.median(float(r[key]) for r in runs), 2)

    return {
        "rps": med("rps"),
        "b1_pct": med("b1_pct"),
        "p50": med("p50"),
        "p95": med("p95"),
        "p99": med("p99"),
        "rms_cnt": med("rms_cnt"),
        "p_min": min(r["p_min"] for r in runs),
        "p_max": max(r["p_max"] for r in runs),
        "frame_us": int(statistics.median(r["telem"]["frame_us"] for r in runs)),
        "frame_us_max": max(r["telem"]["frame_us_max"] for r in runs),
        "sweeps_mod": int(statistics.median(r["telem"]["sweeps_mod"] for r in runs)),
        "runs": len(runs),
    }


def main() -> int:
    sys.stdout.reconfigure(line_buffering=True)
    was_otd = otd_stop()
    try:
        link = LabLink()
        try:
            print(f"LAB: {link.ping()}")
            print("\nПоложи перо на планшет и держи неподвижно. Жду первый пакет...")
            probe = link.measure_stream(duration=0.4, wait_pen=300.0)
            if probe is None:
                print("[ERR] Перо не найдено.")
                return 2
            print(f"[+] Перо есть, pressure={probe['p_min']}..{probe['p_max']}. Поехали.\n")

            print(f"{'CONFIG':<20} {'RPS':>6} {'1ms%':>6} {'p95':>5} {'p99':>5} {'f_us':>5} {'fmax':>5} {'sw':>4} {'Pmax':>5} {'rms':>5}")
            print("-" * 82)
            results = []
            for name, flags, press_div in CONFIGS:
                link.set_cfg(**P1_FRONT, flags=flags, press_div=press_div)
                time.sleep(0.15)
                m = median_run(link, duration=1.5, repeats=3)
                results.append({"name": name, "flags": flags, "press_div": press_div, "meas": m})
                if "error" in m:
                    print(f"{name:<20}  [NO PEN]")
                    continue
                print(
                    f"{name:<20} {m['rps']:6.1f} {m['b1_pct']:6.1f} {m['p95']:5.2f} {m['p99']:5.2f} "
                    f"{m['frame_us']:5d} {m['frame_us_max']:5d} {m['sweeps_mod']:4d} {m['p_max']:5d} {m['rms_cnt']:5.2f}"
                )

            link.set_cfg(**P1_FRONT, flags=NO_PRESSURE_SKIP, press_div=255)
            out = LAB / "results_pressure.json"
            out.write_text(json.dumps({"front": P1_FRONT, "matrix": results}, indent=2) + "\n")
            print(f"\n[OK] {out}")
            return 0
        finally:
            link.close()
    finally:
        if was_otd:
            otd_start()


if __name__ == "__main__":
    raise SystemExit(main())
