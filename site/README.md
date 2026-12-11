# Star03 HUB — browser flasher

Static web flasher for the XP-Pen Star 03 v2 / UGEE M708 V2 (UG901, PIC32MX230F128H).

It flashes the application image directly over WebHID, without Python, Zadig, libusb
or a native driver. Native builds are still offered as a fallback.

## What it does

- Reads the DFU bootloader identity and refuses unknown devices.
- Writes only the application region `0x9D006000..0x9D01EFFF`.
- Never touches the resident bootloader (`0x9D000000..0x9D005FFF`) or calibration.
- Sends the exact 583 framed Intel-HEX records used by the stock updater.
- Verifies the selected profile CRC (p8 `0x00EC`, p9 `0xB860`) before sending FINALIZE.
- Can enter the bootloader from runtime mode through the XP-Pen / UGEE magic
  USB string-descriptor request.
- Offers p8 (998.2 Hz measured, pressure 1/128), p9 (1000.2 Hz Pure-OSU),
  p12 (light EMA, experimental), v10 and factory recovery images.
- Interface languages: Russian, English and Simplified Chinese (saved locally).
  The Tektur and Chinese subset fonts are bundled, so the site works without Google Fonts/CDN.

## Requirements

- Chrome or Edge (WebHID + WebUSB).
- The page must be served over **HTTPS** (the hosted site). `http://localhost`
  is only for local development. `file://` and plain-HTTP LAN addresses will
  not have WebHID/WebUSB.
- Close OpenTabletDriver or the XP-Pen driver only if the tablet does not appear
  in the browser dialog. Reconnect USB after closing them.
- Do not unplug the tablet while the progress bar is moving.

## Browser flow

1. **Connect device** → pick the tablet in the HID dialog.
2. **Enter bootloader** → allow USB access if Chrome asks. The tablet
   re-enumerates as `28BD:1227`.
3. The first time, Chrome asks for permission for the new `28BD:1227` device;
   click **Connect bootloader** and pick `TABLET`. Later updates connect the
   bootloader automatically.
4. Select a firmware profile and click **Update firmware**.
5. A red 3-second warning appears: move the pen 5+ cm away and do not unplug
   USB. The progress bar drains automatically; press **Cancel** to abort and
   fix the pen position before trying again.
6. Wait for `CRC verified` and `Update complete`. The tablet reboots and the
   page reconnects to runtime automatically.

The first update needs one or two browser dialogs. After that the browser keeps
the device permissions and no extra reconnect click is needed.

## Setup guide

The book icon in the top bar opens a localized **Setup guide** with Windows and
Linux instructions. Linux users can copy a ready udev rule block:

```bash
printf '%s\n' \
  'SUBSYSTEM=="hidraw", ATTRS{idVendor}=="28bd", TAG+="uaccess"' \
  'SUBSYSTEM=="usb", ENV{DEVTYPE}=="usb_device", ATTR{idVendor}=="28bd", TAG+="uaccess"' \
  'SUBSYSTEM=="hidraw", ATTRS{idVendor}=="056a", TAG+="uaccess"' \
  'SUBSYSTEM=="usb", ENV{DEVTYPE}=="usb_device", ATTR{idVendor}=="0ac3", ATTR{idProduct}=="ff0f", TAG+="uaccess"' \
  | sudo tee /etc/udev/rules.d/70-star03-browser.rules >/dev/null
sudo udevadm control --reload-rules
```

The rule covers Star03 runtime/DFU (`28bd`), Wacom (`056a`) and XP-Pen
(`0ac3:ff0f`). Replug the tablet after installing it. The copy button copies
the full block.

## Auto-reconnect

The site picks up an already-authorized tablet:

- when the page loads or is reloaded;
- after switching to the `28BD:1227` bootloader;
- after a successful update, when the tablet returns as `28BD:0907`;
- after a physical USB replug.

An explicit **Disconnect** is respected until the next **Connect device** click
or page reload. The very first DFU connection still needs a user gesture:
Chrome does not grant HID permission for a new device without one.

If the tablet is already sitting in DFU mode (`28BD:1227`), use
**Recovery → Continue update**.

## Local preview

```bash
cd site
./serve.sh
# open http://127.0.0.1:8799/
```

Or:

```bash
python3 -m http.server 8799 --bind 127.0.0.1
```

## Deploy

Live site: <https://star03-hub.pages.dev> (Cloudflare Pages).

The folder is completely static. Upload the contents of `site/` to any HTTPS
static host:

- Cloudflare Pages (current production; `npx wrangler pages deploy . --project-name star03-hub --branch main`)
- GitHub Pages
- Netlify / Vercel
- Any nginx/Caddy host with a valid TLS certificate

Keep the `firmware/` and `downloads/` directories next to `index.html`.
A ready-to-upload archive is built as `../star03-web-flasher-site.zip`.

The download menu also has **Native flasher / all builds**, which opens the
modal with macOS, universal and manual-DFU notes.

The footer donation pills (Boosty, DonationAlerts, Ko-fi) are placeholders:
their `href` is `#` and a click shows a localized “coming soon” toast. Replace
each `href` with the real URL to enable it; the toast stops automatically.

## Recovery

If the browser is interrupted mid-flash, the tablet stays in DFU mode and the
site can retry. Native recovery:

```bash
# Linux/macOS
./bin/linux-x64/xppen-tools exit-dfu --pid 1227    # leave DFU without flashing
./flash.sh                                          # or flash p1 natively
```

```bat
:: Windows
bin\windows-x64\xppen-tools.exe exit-dfu --pid 1227
flash.bat
```

The native universal archive contains all three `xppen-tools` builds and the
same firmware images.

## Tested

- Linux, Chromium 155, 2026-12-10.
- Entered DFU from runtime through WebUSB (Linux only).
- Flashed p8 over WebHID: 583 program frames, device CRC `0x00EC`, FINALIZE,
  runtime re-enumeration to `28BD:0907`.
- The tablet still reports `UG901_BPU1006_V11`, 8192 pressure levels, and the
  expected endpoints after the update.

## Notes

- The DFU entry request (`GET_DESCRIPTOR` string index `0xC8`) is a known
  XP-Pen/UGEE backdoor used by the official updater. Chrome exposes it through
  WebUSB on Linux. On Windows Chrome cannot claim the tablet's HID interfaces,
  so the page hides this button; use the native `flash.bat` instead. The page
  can still flash a tablet that the native tool has already put into DFU.
- The firmware files are patched community images. Flashing is at your own risk.
- p8: 998.2 Hz, 0 drops >5 ms, pressure 1/128. Best with OTD filters off.
- p9: 1000.2 Hz, 0 drops >5 ms, pressure on demand. Pure osu.
- p12: 988 Hz, EMA alpha=32, frame-to-frame jitter 0.012 mm (adds ~8 ms lag).
