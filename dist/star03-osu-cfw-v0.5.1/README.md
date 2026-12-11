# Star03 OSU CFW flasher v0.5.1

Custom firmware for the **XP-Pen Star 03 v2** / **UGEE M708 V2** family
(PIC32MX230F128H, USB `28BD:0907`, factory firmware `UG901_BPU1006_V11`).

The goal is simple: **~1000 Hz USB polling, pressure/buttons, and no forced
smoothing**, while keeping the bootloader and calibration pages untouched.

## Measured results (XP-Pen Star 03 v2, this build)

- `p8` daily driver: **998.2 Hz**, `99.3%` of intervals `1 ms`,
  **0 drops >5 ms**, pressure 1/128, RAW.
- `p9` Pure-OSU: **1000.2 Hz**, `99.5%` `1 ms`, **0 drops >5 ms**,
  pressure on demand, RAW.
- `p12` experimental light EMA: **988 Hz**, frame-to-frame jitter
  **0.012 mm**; adds ~8 ms lag. Use OTD RAW.
- `v10` rollback: 380 Hz, 0 drops. `stock`: factory ~266 Hz.

These are measurements from one unit; your numbers can differ slightly.
Raw 0.03 mm HF jitter with low latency is not achievable on this analog
front-end; see `AUDIT_V05_RU.md` in the source repository.

## Supported hardware

The flasher checks all of this before writing anything:

| Check | Expected |
|---|---|
| MCU | `PIC32MX230F128H` rev A2 |
| DEVID | `0x26A02053` |
| Factory firmware | `UG901_BPU1006_V11` |
| USB runtime / DFU | `28BD:0907` / `28BD:1227` |
| Active area | `50794 x 30474` |

**UGEE M708 V2:** it may work if it reports the same DEVID and firmware string,
but it has not been verified. Run `check` first. If the DEVID differs, do **not**
flash unless you have independently confirmed compatibility.

## Safety

- Only the application region `0x9D006000..0x9D01EFFF` is written.
- The USB DFU bootloader `0x9D000000..0x9D005FFF` and the calibration page
  `0x9D01E000..0x9D01EFFF` are **never touched**.
- Every firmware image is SHA256-checked before flashing.
- `xppen-tools` verifies the flashed CRC before finalizing.
- If power/USB is interrupted, the tablet normally stays in DFU
  (`28BD:1227`); reconnect and rerun the flasher.
- Still: this is experimental firmware. Use at your own risk.

## Quick start

### Windows

1. Install **Python 3.8+** from <https://www.python.org/downloads/>.
   During installation enable **Add Python to PATH**.
2. Extract this folder.
3. Double-click **`flash.bat`**.
4. Choose **1) Check tablet / hardware revision** first.
5. Then choose **2) Flash recommended p8**.

Do **not** install Zadig/WinUSB to make WebUSB work: it replaces the HID
driver, so pen input, OpenTabletDriver and the native HID tools stop working
until the HID driver is restored. The native flasher uses the Windows HID API
and needs no driver replacement.

The web page cannot switch the tablet to DFU on Windows. It can still flash
the tablet after `flash.bat` / `xppen-tools.exe dfu` has put it into DFU;
choose “Already in DFU” on the page in that case.

If Windows blocks the bundled `xppen-tools.exe`, allow it in Defender/SmartScreen.

### Linux

```bash
chmod +x flash.sh
./flash.sh
```

Or directly:

```bash
python3 star03_flasher.py
```

You may need to close OpenTabletDriver before flashing. The flasher stops the
`opentabletdriver.service` user service automatically on Linux.

### macOS

```bash
chmod +x flash.sh
./flash.sh
```

Quit OpenTabletDriver and any XP-Pen driver app first. The bundled
`xppen-tools` is a universal macOS binary.

## Menu

```
1) Check tablet / hardware revision (read-only)
2) Flash recommended p8 (998 Hz RAW + pressure)
3) Flash p9 (1000 Hz Pure-OSU, pressure on demand)
4) Flash p12 (light EMA, experimental)
5) Rollback to v10 (380 Hz, safe)
6) Restore factory stock
7) Backup current stock firmware (slow, ~20-40 min)
8) List firmware profiles
0) Exit
```

## Profiles

| Key | CRC | What it is | OTD recommendation |
|---|---|---|---|
| **p8** | `0x00EC` | **998 Hz RAW + pressure/buttons**, 1/128 move, 1/10 idle | OTD filters off for pure RAW; light Antichatter optional |
| p9 | `0xB860` | **1000 Hz Pure-OSU**, pressure on demand | OTD filters off; pressure updates on demand |
| p12 | `0x67B2` | **988 Hz light EMA** (alpha=32), experimental | **OTD RAW**; do not stack another smoothing filter |
| v10 | — | Proven rollback, 380 Hz, 0 drops | previous OTD settings |
| stock | — | Factory `UG901_BPU1006_V11` (~266 Hz) | previous OTD settings |

`p8` is the recommended daily driver. `p9` is for pure osu. `p12` is for
static/review measurements; it adds latency and is not for latency-critical play.

### OTD presets

The `presets/` folder contains full `settings.json` examples:

- `otd_settings_antichatter_3.5_1.5.json` — smooth; Antichatter 3.5/1.5
- `otd_settings_rf8_inner8_outer15.json` — RadialFollow 8/15

They assume a 1920x1080 display and the XP-Pen Star 03 area
(54.0 x 30.375 mm, rotation 180°). **Back up your own settings first**;
do not blindly replace your whole OTD config.

For `p8`/`p9` RAW the cleanest setup is **all OTD filters off**. For `p12`
the firmware already smooths; keep OTD RAW.

## CLI

```bash
python3 star03_flasher.py check
python3 star03_flasher.py list
python3 star03_flasher.py flash p8
python3 star03_flasher.py flash p9
python3 star03_flasher.py flash p12
python3 star03_flasher.py rollback
python3 star03_flasher.py stock
python3 star03_flasher.py backup
```

Useful flags:

- `--yes` — skip the “pen is away” confirmation.
- `--dry-run` — check compatibility only; do not write.
- `--force` — allow an unsupported DEVID/firmware string (risky).

## Rollback

```bash
python3 star03_flasher.py rollback   # v10 380 Hz
python3 star03_flasher.py stock      # factory
```

## Version

- CFW firmware: **v0.5.0**
- Flasher: **v0.5.1**
- Target: `PIC32MX230F128H` rev A2, DEVID `0x26A02053`
- Recommended profile: `p8`, CRC `0x00EC`
