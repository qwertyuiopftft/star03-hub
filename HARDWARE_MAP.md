# XP-Pen Star 03 (`28BD:0907`) — Verified Hardware & `UG901_BPU1006_V11` Map

## MCU & Memory Architecture (Verified on Live Silicon via DFU + DS60001290F + DS80000616M)
- **SoC:** Microchip **`PIC32MX230F128H`** rev `A2` (`DEVID 0x26A02053`, 64-pin TQFP, MIPS32r2 M4K, no FPU, no `CHECON`, 0 DMA channels)
- **Clocks:** `XTAL = 12 MHz`, `DEVCFG2 = 0xFFF87A8A` (`FPLLIDIV=/3, FPLLMUL=×15, FPLLODIV=/1`, `UPLLIDIV=/3, UPLLEN=0`) → **`SYSCLK = PBCLK = 60.0 MHz`** (+20% factory OC over 50 MHz rating), **`UPLL = 48.0 MHz`** (independent). Live `OSCCON = 0x01603360` (`CLKLOCK=0`, `DEVCFG1 = 0xFC67CEDB`, `FCKSM=3`, `FWDTEN=0`).
- **Flash Layout (128 KiB Program Flash `0x1D000000..0x1D01FFFF` + 3 KiB Boot Flash `0xBFC00000..0xBFC00BFF`):**
  - `0x9D000000..0x9D005FFF` (24 KiB): Resident USB DFU Bootloader (`28BD:1227`) — **PROTECTED, NEVER FLASHED**
  - `0x9D006000..0x9D01EFFF` (100 KiB = `102,400 B`): Application (`ic901-code.bin`, ihex base `0x1D006000`)
    - `0x9D007000`: `_start` (`crt0`: `$sp = 0xA0003FF8`, `$gp = 0xA0007FF0`, `.dinit @ 0x9D016B90`)
    - `0x9D01B4E0..0x9D01DFFF` (10.78 KiB): **Verified 100% free `0xFF` flash cave** (`Star03-OSU-CFW` linked at `0x9D01B800..0x9D01DFFF`)
    - `0x9D01E000..0x9D01EFFF` (4 KiB): **DFU boot flag + EEPROM calibration pages — NEVER MODIFY**
- **SRAM Layout (Strictly 16 KiB: KSEG1 `0xA0000000..0xA0003FFF`):**
  - `0xA0000000..0xA0001B77`: Stock `.data` / `.bss` / USB BD / LUTs (`136`-pt X @ `0xA0001190`, `85`-pt Y @ `0xA00013B0`)
  - `0xA0001B80..0xA00037FF` (7296 B): **Verified zero-reference free SRAM** (`CfwState` @ `0xA0001C00`)
  - `0xA0003FF8` downward: Stack (`$sp`)

## Verified 64-Pin PCB Pinout & Analog Integrator Front-End
- **EMR TX (500 kHz PWM):** `RB6` (Pin 17, `RPB6R = 0x0C` → `OC1` from `Timer2`, `PR2 = 102..133` → `451..588 kHz`)
- **EMR RX (Single ADC Channel):** `RE6` (Pin 2, `AN23`, `AD1CHS = 0x00170000`) — **analog envelope integrator** (charges linearly from ~30 to ~340 over `0..32 us` after `RF1` releases reset!)
- **Analog Blanking / Integrator Reset Switches:** `RB4` (Pin 12), `RF1` (Pin 59, integrator reset), `RB7` (Pin 18)
- **Coil Muxes:** `42` X coils (`RB3` + `RB8..RB15`), `26` Y coils (`RD0..RD6`), `1280` counts/coil (`200 LPMM`), active area `50794 × 30474` (`X -= 3233`, `Y -= 3122`)
- **Express-Keys (8 buttons) & LED:** `RF4`, `RF5`, `RE0..RE3`, `RF0`, `RD8`; LED = `RE5` (Pin 1)
- **Interrupts & Priorities:** `Timer2` = Prio 5 (`IPC2=0x14`), `Timer5` = Prio 4 (`IPC5=0x10`, 100 us tick), `USB` = Vector 29 (`0x9D0065A0 -> 0x9D013C08`, Prio 1 sub 3 `IPC7=0x700`)

## v0.4.1 Key Firmware Hooks
- `0x9D007AD8`: `cfw_settle_and_adc` — `1.2 us` settle → safety AGC (`thresh 848`, `0` in normal play) → `RF1=0` → `13.0 us` integrator pre-charge plateau → single hardware auto-convert burst (`SSRC=7, ASAM=1, CLRASAM=1`, `ADCS=4` = `429 ksps < 500 ksps` Errata DS80000616M spec, `SAMC=2` = `333 ns`, `n=6` unrolled plateau sum).
- `0x9D011888`/`0x9D011B44`: high-power `coil_ticks = 24` (`22` on `p4`).
- `0x9D011E28` + `0x9D011E30 → j 0x9D013134`: `cfw_stage1_filter` with direct crop/pack + `sweep_hold` + teleport guard, skipping ~1,200 dead Stage 2/3/border instructions & State 7.
- `0x9D00B614` + `0x9D00B624: nop`: `cfw_post_tx_schedule` — Pure-OSU 1000.0 Hz (1 init sweep + rolling peak-drop instant auto-retune) + skips `mode == 2` while pen is tracked.
