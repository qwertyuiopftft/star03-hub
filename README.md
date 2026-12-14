# Star03 HUB

[Open the flasher](https://star03-hub.akmoy44.workers.dev/) · [Русский](README_RU.md) · [Changes](CHANGELOG.md)

I built this for my XP-Pen Star 03 V2. Some UGEE M708 V2 tablets share the same hardware. Check yours before installing anything.

The unit I tested reports `UG901_BPU1006_V11` and uses a PIC32MX230F128H, revision A2 (`0x26A02053`). USB IDs are `28BD:0907` in normal use and `28BD:1227` in the bootloader. Stop if the hardware check fails. A matching USB ID alone is insufficient.

## Install

Close OpenTabletDriver and the XP-Pen driver. Keep the pen at least 5 cm from the surface through the check and reboot. Both can reset the tablet. Leave the USB cable connected until the tablet is back.

- **Windows x64** — Extract the Windows ZIP. Install Python 3.8 or later with Tcl/Tk and the Python launcher. Run `flash.bat`, click **Check tablet**, select a profile, then **Install**. The 0.5.2 Windows USB path still needs a physical test.
- **Linux x64** — Use Chromium over HTTPS. Connect the tablet, enter DFU and select the bootloader if prompted. If the device is missing, see the Linux tab in the guide. The archive also includes `./flash.sh check` and `./flash.sh flash p8`.

Restart your driver after the tablet reconnects. Keep your area and rotation. Turn off filters when measuring raw input.

## Which profile?

| Profile | Use |
| --- | --- |
| p8 | Start here for raw coordinates and pressure. |
| g6speed | Experimental XY sampling without temporal smoothing. |
| p9 | Raw input with pressure on demand. |
| p12 | Experimental smoothing. |
| v10 / stock | Older custom firmware or the factory image for the tested revision. |

I measured 990.23 reports/s and an 82.44 µm mean distance between consecutive reports on g6speed at one fixed position. Results vary across the surface. The browser jitter score uses a different measurement. The lab firmware is excluded.

## Troubleshooting

If the tablet stays in DFU, keep it connected and use **Recovery** on the site. If the chip check fails, stop and save the log. Include the OS, firmware string, USB IDs and the last error when reporting a problem. Remove serial numbers first.

[Web flasher](site/README.md) · [Hardware notes](HARDWARE_MAP.md) · [Native package](dist/star03-osu-cfw-v0.5.2/README.md)
