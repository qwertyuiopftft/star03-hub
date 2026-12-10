# Star03 OSU CFW v0.4.0

Custom firmware for the **XP-Pen Star 03 v2** / **UGEE M708 V2** family
(PIC32MX230F128H, USB `28BD:0907`, factory firmware `UG901_BPU1006_V11`).

The main goal is simple: **~1000 Hz USB polling with low EMR noise** for osu!,
while keeping the bootloader and calibration pages untouched.

## Measured results (XP-Pen Star 03 v2, this build)

- **995.3 Hz** on an active spinner: **4978 packets / 5.00 s**
- `1 ms = 98.5%`, `2 ms = 1.5%`, `3 ms = 0.0%`, `0` drops
- OTD output during movement: **996.6 Hz**, `99.8%` of frames `<= 1.5 ms`
- Static HF noise on `p1`: **~3.3 px** (`18.8 counts`) vs `5.8 px` on v0.3.2
- 1000 Hz profile is `p1` (`CRC 0x802D`)

These are measurements from one unit; your numbers can differ slightly.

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
5. Then choose **2) Flash recommended p1**.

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
2) Flash recommended p1 (995 Hz RAW)
3) Flash p5 (experimental smooth: avg + built-in filter)
4) Rollback to v10 (380 Hz, safe)
5) Restore factory stock
6) Backup current stock firmware (slow, ~20-40 min)
7) List firmware profiles
0) Exit
```

## Profiles

| Key | CRC | What it is | OTD recommendation |
|---|---|---|---|
| **p1** | `0x802D` | **995 Hz RAW**, `coil=24`, `pre=16 us`, `ADCS=4`, `n=6`, `pos1`, Pure-OSU | Antichatter 3.5/1.5 or RadialFollow 8/15; OTD RAW also works |
| p5 | `0xE4B6` | **1000 Hz SMOOTH**, `avg` interpolator + built-in RadialHyper | **OTD RAW** (built-in filter already active) |
| v10 | — | Proven rollback, 380 Hz, 0 drops | previous OTD settings |
| stock | — | Factory `UG901_BPU1006_V11` (~266 Hz) | previous OTD settings |

`p1` is the recommended profile. `p5` is experimental: it combines the stock
`avg` interpolation with the built-in RadialHyper filter; test it before
recommending it to someone else.

### OTD presets

The `presets/` folder contains full `settings.json` examples:

- `otd_settings_antichatter_3.5_1.5.json` — smooth; Antichatter 3.5/1.5
- `otd_settings_rf8_inner8_outer15.json` — RadialFollow 8/15

They assume a 1920x1080 display and the XP-Pen Star 03 area
(54.0 x 30.375 mm, rotation 180°). **Back up your own settings first**;
do not blindly replace your whole OTD config.

## CLI

```bash
python3 star03_flasher.py check
python3 star03_flasher.py list
python3 star03_flasher.py flash p1
python3 star03_flasher.py flash p5
python3 star03_flasher.py rollback
python3 star03_flasher.py stock
python3 star03_flasher.py backup
```

Useful flags:

```bash
--yes        # skip the "pen is away" prompt
--force      # allow an unsupported DEVID/firmware string (risky)
--dry-run    # check compatibility only, no writes
```

## If something goes wrong

The bootloader is protected, so the tablet is recoverable.

1. If the tablet is stuck in DFU, it appears as `28BD:1227`.
2. Reconnect it and run the flasher again, or flash the stock image manually:

```bash
python3 star03_flasher.py stock
```

Manual fallback (Linux example):

```bash
./bin/linux-x64/xppen-tools update firmware/ic901-stock.hex
# type: UPDATE 28BD:1227
```

Do **not** erase the full chip or write the bootloader/calibration pages.

## Credits

- `xppen-tools` by **NiceAesth**:
  <https://github.com/NiceAesth/xppen-tools-builds>
- OpenTabletDriver: <https://github.com/OpenTabletDriver/OpenTabletDriver>
- Firmware research, measurements and profiles: Star03 OSU CFW contributors

`bin/xppen-tools*` binaries are redistributed from the upstream
`xppen-tools-builds` release `tip` (SHA256SUMS included). They remain under
their upstream license.

## Version

- CFW: **v0.4.0**
- Flasher: **v0.4.0**
- Target: `PIC32MX230F128H` rev A2, DEVID `0x26A02053`
- Recommended profile: `p1`, CRC `0x802D`
