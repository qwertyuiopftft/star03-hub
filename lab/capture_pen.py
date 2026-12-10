#!/usr/bin/env python3
"""Capture raw XP-Pen Star03 HID reports and log status/button bit changes.

Safe: opens hidraw read-only, does not stop OTD and does not touch the tablet.
Use it to map tip / barrel buttons / Express Keys before changing firmware.

Examples:
    python3 lab/capture_pen.py 20
    python3 lab/capture_pen.py 20 --all
    python3 lab/capture_pen.py 20 --csv /tmp/star03-buttons.csv
"""

from __future__ import annotations

import argparse
import csv
import os
import select
import struct
import sys
import time
from pathlib import Path

VID = "000028BD"
PID = "00000907"


def hidraw_paths() -> list[tuple[str, str]]:
    out: list[tuple[str, str]] = []
    for sysfs in sorted(Path("/sys/class/hidraw").glob("hidraw*")):
        uevent = sysfs / "device" / "uevent"
        try:
            text = uevent.read_text()
        except OSError:
            continue
        hid_id = ""
        for line in text.splitlines():
            if line.startswith("HID_ID="):
                hid_id = line.split("=", 1)[1].strip().upper()
                break
        if VID in hid_id and PID in hid_id:
            dev = f"/dev/{sysfs.name}"
            if Path(dev).exists():
                out.append((sysfs.name, dev))
    return out


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("seconds", type=float, nargs="?", default=20.0)
    ap.add_argument("--all", action="store_true", help="print every packet, not only changes")
    ap.add_argument("--changes", action="store_true", help="print any packet whose bytes changed, including button/tilt bytes")
    ap.add_argument("--wait", action="store_true", help="wait for the first packet before starting the timer")
    ap.add_argument("--csv", type=Path, help="write all packets to CSV")
    args = ap.parse_args()

    found = hidraw_paths()
    if not found:
        print("Star03 hidraw not found (28BD:0907).", file=sys.stderr)
        return 1

    fds: list[tuple[str, int]] = []
    for name, dev in found:
        try:
            fd = os.open(dev, os.O_RDONLY | os.O_NONBLOCK)
            fds.append((name, fd))
        except OSError as exc:
            print(f"skip {dev}: {exc}", file=sys.stderr)

    if not fds:
        print("Could not open any Star03 hidraw interface.", file=sys.stderr)
        return 1

    print("Star03 HID capture")
    print("  interfaces:", ", ".join(name for name, _ in fds))
    print("  держи перо над планшетом и нажимай: tip, side 1, side 2, Express Keys")
    print(f"  запись {args.seconds:.0f} с" + (" после первого пакета" if args.wait else "") + ", Ctrl+C — стоп")
    print()

    rows: list[tuple] = []
    last_status: dict[str, int] = {}
    last_any: dict[str, bytes] = {}
    deadline = None if args.wait else time.monotonic() + args.seconds
    packets = 0
    started = False

    try:
        while deadline is None or time.monotonic() < deadline:
            rlist, _, _ = select.select([fd for _, fd in fds], [], [], 0.2)
            for name, fd in fds:
                if fd not in rlist:
                    continue
                try:
                    data = os.read(fd, 64)
                except BlockingIOError:
                    continue
                if len(data) < 8:
                    continue
                packets += 1
                if not started:
                    started = True
                    if args.wait:
                        deadline = time.monotonic() + args.seconds
                        print("  [+] первый пакет, пошла запись")
                status = data[1]
                x, y, pressure = struct.unpack_from("<HHH", data, 2)
                ts = time.monotonic()
                rows.append((ts, name, data[0], status, x, y, pressure, data.hex()))

                changed_status = last_status.get(name) != status
                changed_any = last_any.get(name) != data
                last_status[name] = status
                last_any[name] = data
                if args.all or changed_status or (args.changes and changed_any):
                    bits = "".join("1" if status & (1 << b) else "0" for b in range(7, -1, -1))
                    print(
                        f"{ts % 1000:7.3f} {name:8s} "
                        f"st=0x{status:02X} b={bits} "
                        f"x={x:5d} y={y:5d} p={pressure:5d} "
                        f"t8={data[8]:02X} t9={data[9]:02X} raw={data.hex()}"
                    )
                elif changed_any and pressure:
                    # Pressure-only changes are useful while drawing but too noisy to print all.
                    pass
    except KeyboardInterrupt:
        print("\nstopped by user")

    for _, fd in fds:
        try:
            os.close(fd)
        except OSError:
            pass

    if args.csv:
        with args.csv.open("w", newline="") as fh:
            w = csv.writer(fh)
            w.writerow(["t", "iface", "report_id", "status", "x", "y", "pressure", "raw"])
            w.writerows(rows)
        print(f"\nCSV: {args.csv}")

    print(f"\npackets: {packets}")
    if not packets:
        print("Пакетов нет. Поднеси перо к планшету и повтори.")
        return 2

    by_iface: dict[str, list[int]] = {}
    for row in rows:
        by_iface.setdefault(row[1], []).append(row[3])
    for iface, statuses in sorted(by_iface.items()):
        print(f"  {iface}: {len(statuses)} pkts, status={sorted({f'0x{s:02X}' for s in statuses})}")
    pressures = [row[6] for row in rows]
    print(f"  pressure: min={min(pressures)} max={max(pressures)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
