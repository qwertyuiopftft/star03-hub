> Historical lab notes. For current instructions see [README_RU.md](README_RU.md).

# Star03-OSU-CFW v0.4.1 — Актуальный статус (2026-12-09)

> **2026-12-09 20:47 MSK:** по просьбе пользователя выполнен откат на **`p1` v0.4.0** (`CRC 0x802D`, `precharge=16 мкс`, `settle=1.5 мкс`) — именно эта прошивка дала **`995.3 Гц` / `4978` пакетов на активном спиннере**. v0.4.1 сохранён в `backup_v041/`; точный снимок v0.4.0 — в `saved_v040_995hz_2026-12-09/`; текст ниже описывает v0.4.1 и оставлен для истории.
>
> **2026-12-09 20:56 MSK:** для борьбы с дрожанием OTD `RadialFollow` возвращён на проверенный профиль **`Inner=8.0 / Outer=15.0 / coefficient=0.96`** (был `5.5 / 12.0`). Статический замер выхода OTD: **`0.168 px RMS`**, размах `0.52 px` за 5 с. Конфиг сохранён в снимке (`otd_settings_rf8_inner8_outer15.json`). Если появится ощущение лага — следующий кандидат встроенный `p3` RadialHyper + OTD RAW.

- **Точный MCU (подтверждён по живому DFU):** Microchip **`PIC32MX230F128H`** rev `A2` (`DEVID 0x26A02053`, 64-pin, 128 KiB Flash, **16 KiB SRAM** `0xA0000000..0xA0003FFF`, без `CHECON`, 0 DMA, `SYSCLK=PBCLK=60 MHz`).
- **Текущая прошивка на планшете:** **`p1` v0.4.1** (`p1_v04_osu_1000hz_raw_pos1`, `CRC 0x631B`).
  - `5×5`, `coil=24`, `settle=1.2 us`, `precharge=13.0 us` (интегратор `RE6/AN23` на плато), аппаратный auto-convert burst **`ADCS=4` (`429 ksps < 500 ksps` по Errata `DS80000616M`)**, `SAMC=2` (`333 ns`), `n=6`, `pos1`, high-threshold safety AGC (`848/1023`), прямой выход State 6 (`−1200` мёртвых инструкций), Pure-OSU + instant rolling peak-drop auto-retune + `sweep-hold` + teleport guard.
- **Живой контрольный замер (`cfw-flash bench 5`, 5052 пакетов, 2026-12-09):**
  - **`1ms = 100.0% | 2ms = 0.0% | 3ms = 0.0% | >3.5ms = 0.0%`** (0 дропов, `p50 = 1.00 ms`, `p95 = 1.05 ms`, `p99 = 1.07 ms`, **`max_act = 1.13 ms`**).
  - Сырой ВЧ-шум (`cfw-flash diag 3.5` на `p1` v0.4.0): **`3.29 px` (`18.8 cnts`)** против `5.78 px` на `v0.3.2` (`avg_step = 17.18` против `36.93 / 52.54`).
- **Текущий OTD / Linux-хост:**
  - `OpenTabletDrive` в **`SCHED_RR` prio 50**, закреплён на выделенных чистых ядрах `2, 3` (`~/.config/systemd/user/opentabletdriver.service.d/osu-pin.conf`).
  - `/etc/udev/rules.d/99-osu-input-no-autosuspend.rules`: добавлен `28bd:0907` (`power/control="on"`).
  - `~/.config/OpenTabletDriver/settings.json` (бэкап `settings.json.bak-before-v04`): `DisablePressure=true`, `DisableTilt=true`, `RadialFollow` ужат до `InnerRadius=3.0 px / OuterRadius=9.0 px` (`cfw-flash otd-raw` для чистого RAW).
- **Профили `v0.4.1` (`profiles/manifest.json`):** `p1` (`0x631B`, RAW `pos1`), `p2` (`0x86AF`, RAW `avg` LUT-exact), `p3` (`0x2E53`, встроенный `RadialHyper 2.85/9.25 px`), `p4` (`0x6A10`, Full-Pressure+Buttons `~985 Hz`), плюс откаты `v10` (`380 Hz`) и `stock` (`~266 Hz`). Бэкап исходников v0.3.2 в `backup_v032/`, лаб-стенд в `lab/`.

---

# Star03-OSU-CFW — рабочий контекст и handoff

**Дата:** 2026-12-06  
**Проект:** `~/osu-coach/tools/star03-cfw`  
**Планшет:** XP-Pen Star 03, `28BD:0907`, подключён, OTD активен.  
**Текущая прошивка:** **`p2` v0.3.2** (5×5 + RadialHyper CRISP), повторно прошита 2026-12-06. `xppen-tools update` проверил CRC приложения `0x531B`.  
**Текущий OTD:** включён `RadialFollow` (Screen Space), `InnerRadius=8 px`; остальные OTD-фильтры выключены. Сейчас намеренно тестируется комбинация встроенного `p2`-фильтра и OTD RadialFollow.

> История 2026-12-06: исправлено отсутствие подтверждения `UPDATE` в `cfw-flash`; сначала был залит `p1`, подобран OTD `InnerRadius=8`, затем по просьбе пользователя повторно залит `p2` для нового шумового теста.

> Это не git-репозиторий. Все изменения — обычные файлы в `~/osu-coach/tools/star03-cfw`.

---

## 1. Коротко: что сейчас работает

- Планшет определяется как `28bd:0907 XP-Pen 10 inch PenTablet`, USB 1.1 / 12 Mbps.
- Прошивка живёт в свободной пещере flash `0x9D01B800..0x9D01DFFF`; заводское приложение не тронуто.
- CFW v0.3.2: 5×5 скан, целочисленная интерполяция, заводские LUT, адаптивный decimator давления, отключённый Express-Key stall, защита от телепортов.
- **Фактически сейчас:** `p2` v0.3.2 + OTD `RadialFollow 8 px` — двойная фильтрация, эксперимент для дополнительного подавления шума.
- **Рекомендуемый сетап:** **`p1` + OTD `RadialFollow`** либо **`p1` вообще без фильтров OTD** (именно на чистом RAW был личный рекорд 92.46%).
- **Если оставаться на `p2`/`p3`:** внешние фильтры OTD нужно выключить (`cfw-flash otd-raw`), иначе фильтрация двойная.
- Откат безопасен в любой момент: `cfw-flash rollback` → v10 380 Гц, `cfw-flash stock` → заводская прошивка.
- DFU-загрузчик `28BD:1227` и калибровочная страница `0x9D01E000` не затрагиваются. «Окирпичить» обычной прошивкой нельзя.

---

## 2. Железо и карта памяти

**MCU:** Microchip `PIC32MX250F128D`  
MIPS32r2 M4K, little-endian, без FPU, 60 МГц (XTAL 12 МГц → PLL ×15 / 3).  
128 КиБ flash, 32 КиБ SRAM.

### Flash (KSEG0)

| Диапазон | Назначение | Трогать? |
|---|---|---|
| `0x9D000000..0x9D005FFF` | USB DFU bootloader `28BD:1227` | **НЕТ, никогда** |
| `0x9D006000..0x9D01EFFF` | application `ic901-code.bin` (102400 B) | только через patcher/update |
| `0x9D01B4E0..0x9D01DFFF` | свободная пещера, CFW линкуется с `0x9D01B800` | да, только CFW |
| `0x9D01E000..0x9D01EFFF` | boot flag + EEPROM calibration | **НЕТ, никогда** |
| `0x9D01F000..0x9D01FFFF` | vectors/config block | не трогать вручную |

Линкер CFW: `src/cfw.ld`, база `0x9D01B800`, максимум `0x2800` (10 КиБ).  
`.data`/`.bss` запрещены; состояние — в отдельной SRAM-структуре.

### SRAM

- `0xA0000000..0xA0001B77` — stock `.data/.bss`, USB BD, LUT.
- `0xA0001B80..0xA00037FF` — проверенная свободная SRAM.
- `0xA0001C00` — `CfwState` (magic `ST05`).
- `0xA0003FF8` — вершина стека.

### EMR / USB

- Несущая 500 кГц, 42 X-катушки, 26 Y-катушек, 200 counts/mm.
- Активная область: X `3233..54028`, Y `3122..33597`.
- USB: EP81 — 8 B, bInterval 4; EP82 — 64 B, bInterval 1; EP83 — 10 B, bInterval 1.
- CFW патчит bInterval EP82/EP83 с `0x03` на `0x01` (1000 Гц).
- `xppen-tools info` после CFW всё равно показывает заводскую строку `UG901_BPU1006_V11` — это нормально, CFW не меняет version string.

### Ключевые адреса stock-прошивки

- `0x9D0077EC` — Timer2 ISR / EMR.
- `0x9D007F8C` — `reset_pen_lost`.
- `0x9D00A8DC` — USB HID parser / TX.
- `0x9D00B538` — main scan dispatcher.
- `0x9D00B614` — post-TX scheduler (hook CFW).
- `0x9D00FC78` — sort 7 coils (hook CFW).
- `0x9D01010C` — Stage1 low-pass / hover-freeze (hook CFW).
- `0x9D010470`, `0x9D01088C` — stock soft-float calc X/Y (заменены).
- `0x9D010CB4` — soft-float tilt (вырезан).
- `0x9D0157DC` — pressure/button frequency sweep.
- `0x9D01A13C`, `0x9D01A204` — заводские LUT X/Y (заменены бинарным поиском).
- `0x9D01837A`, `0x9D018393` — bInterval EP82/EP83.

---

## 3. Что именно изменено в CFW

1. **Убран принудительный скан давления после каждого XY-кадра.**  
   Stock/v10 тратят ~1.25 мс на 7-шаговый frequency sweep. CFW делает его реже: давление/кнопки обновляются на ~35–100 Гц, а XY идёт почти на пределе USB.
2. **5×5 / 3×3 скан и целочисленная интерполяция.**  
   Вместо soft-float `sqrtf` — `isqrt`, Q15 `log2`, LUT и бинарный поиск. Точность сохраняется, скорость выше.
3. **Убраны stall’ы.**  
   Express-Key 3.00 мс debounce отключён, пока перо активно; hover-freeze и мёртвый tilt вырезаны.
4. **Adaptive pressure decimator.**  
   `p1/p2/p3`: 1/28 в движении, 1/10 в покое. `p4`: 1/28 / 1/12.
5. **Signal-Drop Instant Auto-Retune (v0.3.2).**  
   Если пик катушки просел ниже 900, pressure sweep запускается на следующем кадре, не дожидаясь 200 мс `reset_pen_lost`.
6. **1-Frame Teleport Guard (v0.3.2).**  
   Скачок >1100 counts (5.5 мм) за один кадр без отрыва пера удерживается; подтверждённый вторым кадром скачок пропускается. Это защита от глитчей интерполятора.
7. **`p2/p3` — встроенный RadialFollow × HyperOSU.**  
   Для игры без фильтров OTD; `p1/p4` — чистый RAW, рассчитанный на внешние фильтры OTD.

---

## 4. Профили

Актуальные профили — только те, что есть в `profiles/manifest.json`.  
Старые `.bin/.hex` в `profiles/` могут оставаться от предыдущих экспериментов; **не прошивать их вслепую**.

| KEY | ID | Скан | ADC | Coil | Pressure | Фильтр | Пещера | Характер |
|---|---|---|---:|---:|---:|---|---:|---|
| `p1` | `p1_v03_5x5_raw_975hz` | 5×5 | 16 | 18 | 1/28 move, 1/10 idle | RAW | 4344 B | RAW-базис, ~955–975 Гц |
| `p2` | `p2_v03_5x5_radhyper_crisp` | 5×5 | 16 | 18 | 1/28, 1/10 | RadialHyper CRISP | 6184 B | встроенный фильтр; **сейчас залит**, OTD RF8 оставлен на тест |
| `p3` | `p3_v03_5x5_radhyper_calm` | 5×5 | 16 | 18 | 1/28, 1/10 | RadialHyper CALM | 6184 B | встроенный фильтр, спокойнее |
| `p4` | `p4_v03_3x3_raw_985hz` | 3×3 | 16 | 15 | 1/28, 1/12 | RAW | 3880 B | максимальная скорость, 3×3 |
| `v10` | `v10_proven_380hz` | 5×5 | 16 | 18 | 1/1 | RAW | — | проверенный откат, 380 Гц |
| `stock` | `stock_ug901_v11` | 7×7 | 50 | 28 | 1/1 | stock | — | заводская, ~266 Гц |

**SHA256 (hex):**

- `p1`: `15f302582b81de9718ed50bc0c7c60bb27b2db00b630ed4cc3c701ea4b2c9d27`
- `p2`: `ba47edfe63fd4fe94271718910580aa5b58d5fbd4ee52fd04bff18b9a2bb94c4`
- `p3`: `e1fb53ff4e6051f68addd3ea74022c5f7b77d1a8d2a7571d272897ff648c2761`
- `p4`: `23812d7b2f0519ee91bb8e0938ebca3b1557be66f417e22bd43be592307f6e82`
- `v10`: `03fd4a9d9394c6e2f6a87d707ffe684fa7a7f07f6254459bb16c9782208adcd6`
- `stock`: `bf9f719ce3fec30a2fb2917e21a94f55271ddeb4c4db26f16ee6fdad1d122e9e`

Проверка: `./cfw-flash verify` — все 4 профиля проходят статический тест, IHEX, LUT bit-exact и Unicorn MIPS32.

---

## 5. Текущий OTD-конфиг

Файл: `~/.config/OpenTabletDriver/settings.json`

- Область: **54.0 × 30.375 мм** (2026-12-06: высота исправлена с 29 до 16:9-пропорции; до этого 54×29 давала по вертикали +4,7 % px/мм; бэкап `settings.json.bak-before-aspect-fix`). Сенса задаётся только областью OTD: 1920/54 = 35,56 px/мм по обеим осям.
- Центр: `(133.66, 108.5)`
- Поворот: **180°**
- Экран: 1920×1080
- Включён только:
  - `RadialFollow.RadialFollowSmoothingScreenSpace`
  - `OuterRadius = 15.0`
  - `InnerRadius = 8.0` (поднято с 5 px после статического A/B-теста 2026-12-06)
  - `SmoothingCoefficient = 0.96`
  - `SoftKneeScale = 2.0`
  - `SmoothingLeakCoefficient = 0.05`
- `TemporalResampler`, `Reconstructor`, `Devocub.Antichatter` — выключены.
- Встроенный tablet-handler в osu!lazer выключен, чтобы не было конфликта с OTD.
- OTD закреплён на ядрах `0,2,3,4,6,7,10` через drop-in:
  `~/.config/systemd/user/opentabletdriver.service.d/osu-pin.conf`.
- Статический A/B на выходе виртуального OTD-устройства: `InnerRadius=8, Coefficient=0.96` дал около `0.92 px RMS` против `1.23 px` при `InnerRadius=5`; `InnerRadius=10` ухудшил до `1.32 px`. При `InnerRadius=8` коэффициенты `0.90` и `0.99` дали `1.13 px` и `1.39 px` соответственно. Оставлен лучший из проверенных вариантов: `8 / 15 / 0.96 / 2 / 0.05`. В игре ещё не проверено.

### Что это значит сейчас

Текущая прошивка — **`p2`**, со встроенным RadialHyper CRISP. В OTD оставлен `RadialFollow` с `InnerRadius=8 px`; это намеренная двойная фильтрация для текущего теста.

Варианты:

| Цель | Прошивка | OTD |
|---|---|---|
| Текущий шумовой тест | `p2` | OTD `RadialFollow`, Inner 8 px |
| Изолировать фильтр MCU | `p2` | выключить все OTD-фильтры (`otd-raw`) |
| Вернуться к прежнему RAW-базису | `p1` | `RadialFollow` или `otd-raw` |

`cfw-flash otd-radial-only` **не убирает** встроенный фильтр `p2`; он только оставляет `RadialFollow` в OTD.

### Важный нюанс про рекорд

Личный рекорд **92.46%** на `U make my heart beat fast! +DT` был поставлен на **`p1` с полностью выключенными фильтрами OTD**. Текущий `p2 + OTD RF8` — отдельный эксперимент, а не повтор рекордного сетапа.

---

## 6. Команды

Все команды — из `~/osu-coach/tools/star03-cfw`:

```bash
cd ~/osu-coach/tools/star03-cfw

./cfw-flash list          # список профилей
./cfw-flash verify        # статическая + Unicorn-проверка всех профилей

./cfw-flash flash p1      # RAW-базис
./cfw-flash flash p2      # CRISP (залит сейчас)
./cfw-flash flash p3      # встроенный CALM-фильтр
./cfw-flash flash p4      # 3×3 RAW, максимум скорости
# ВАЖНО: для p2/p3 внешние фильтры OTD нужно выключить: ./cfw-flash otd-raw

./cfw-flash bench 6       # живой RPS, p50/p95/p99, дропы, шум
./cfw-flash diag 3.5      # FFT/шумовая диагностика

./cfw-flash otd-raw         # выключить все фильтры OTD
./cfw-flash otd-radial-only # оставить только RadialFollow
./cfw-flash otd-restore     # вернуть сохранённый бэкап OTD

./cfw-flash rollback      # v10 380 Гц
./cfw-flash stock         # заводская прошивка
```

### Правила прошивки

1. **Перо убрать минимум на 5 см** перед прошивкой и не класть обратно 3 секунды после — идёт калибровка ADC baseline.
2. `cfw-flash` сам останавливает OTD, переводит планшет в DFU и запускает OTD обратно.
3. Не отключать USB во время `update`. Если прошивка прервалась — планшет останется в DFU `28BD:1227`, просто повторить `cfw-flash flash p1` или `xppen-tools update ...`.
4. Не использовать полный erase/flash всего чипа. Обновляется только application image.

### Прямые команды xppen-tools

```bash
cd ~/osu-coach/tools/xppen-tools

./xppen-tools info --runtime-pid 0907
./xppen-tools dfu --runtime-pid 0907
./xppen-tools update <profile.hex>
./xppen-tools exit-dfu
./xppen-tools dump <dir> --pid 1227
./xppen-tools read <addr> <size> --pid 1227
./xppen-tools crc <addr> <size> --pid 1227 --unsafe-memory
```

### Как проверить, какая прошивка залита

Баннеры профилей лежат по разным адресам:

- `p1`: `0x9D01C8B8`
- `p2`/`p3`: `0x9D01CDEC`
- `p4`: `0x9D01C668`

Проверка (планшет кратковременно уйдёт в DFU, прошивка не меняется):

```bash
cd ~/osu-coach/tools/xppen-tools
systemctl --user stop opentabletdriver.service
./xppen-tools dfu --runtime-pid 0907
./xppen-tools read 0x9D01CDEC 64 --pid 1227 --unsafe-memory -o /tmp/banner.bin
strings -n 4 /tmp/banner.bin
./xppen-tools exit-dfu --pid 1227
systemctl --user start opentabletdriver.service
```

Для полной сверки:

```bash
./xppen-tools crc 0x9D006000 102400 --pid 1227 --unsafe-memory
python3 - <<'EOF'
import binascii, pathlib
p = pathlib.Path.home()/"osu-coach/tools/star03-cfw/profiles/p2_v03_5x5_radhyper_crisp.bin"
print(f"0x{binascii.crc_hqx(p.read_bytes(), 0):04X}")
EOF
```

На 2026-12-06 до перепрошивки CRC устройства был `0x531B` (`p2`), после — `0x2838` (`p1`), каждый раз с точным совпадением с соответствующим файлом из `profiles/`.

`runtime-diag` **не работает** с этим CFW: он поддерживается только CyanopenMod-прошивкой. Не считать ошибку `runtime-diag` признаком того, что CFW не установлена.

---

## 7. Результаты и ориентиры

| Прошивка | Режим | RPS | p50 | Комментарий |
|---|---|---:|---:|---|
| stock | 7×7, полный stock | ~266 Гц | 3.76 мс | заводская |
| v10 | 5×5, 380 Гц | 380 Гц | 2.04 мс | проверенный откат, 0 дропов |
| p2 (v0.3.2) | 5×5 + CRISP | около **945 Гц** в последнем live bench | p50 `1.00 мс` | **залит сейчас**, OTD RF8 также включён |
| p1 (v0.3.2) | 5×5 RAW | ~**955–975 Гц** | ~1.0–1.1 мс | предыдущий RAW-базис, сейчас не залит |
| p4 (v0.3) | 3×3 RAW | ~**985 Гц** (теория/кратковременно) | ~1.0 мс | 3×3, меньше SNR-запас |

### Живой замер шума при нажатом пере (2026-12-06)

- Перо стояло в рабочей области OTD и было легко прижато, как при drag-игре.
- Сырой HID: `955.2 Hz`, `4827` пакетов за 5 с, координатный шум `33.6 counts RMS` (~`5.86 px`), из них high-frequency около `5.78 px`, медленный дрейф около `0.88 px`.
- На кадрах pressure-sweep средний шаг был `52.54 counts` против `36.93` на обычных кадрах; сразу после sweep — `51.04`. Это корреляция одного статического прогона, не доказательство причины.
- Измерен выход `OpenTabletDriver Virtual Artist Tablet` через evdev: исходный `InnerRadius=5` — около `1.23 px RMS`; при `InnerRadius=8` и остальных прежних значениях — около `0.92 px RMS`; `InnerRadius=10` — около `1.32 px RMS`.
- `InnerRadius=8`, `OuterRadius=15`, `Coefficient=0.96`, `SoftKnee=2`, `Leak=0.05` оставлен как тестовый компромисс. USB polling не менялся. Требуется отдельный игровой тест на drag-контроле, чтобы оценить ощущение и пространственное отставание.
- Один ранний замер без X/Y-событий был сделан вне OTD area и попал под clipping; он не считается проверкой эффективности фильтра.
- После повторной прошивки p2 сыграна та же `U make my heart beat fast! +DT`: `88.98%`, `123x`, `3 miss`, `aim_err_norm_med=0.355`. Две предыдущие p1+RF8 попытки: `89.15%/81x/6 miss` и `83.73%/88x/6 miss`. Первая p2-попытка выглядит лучше по combo/miss и aim metric, но это пока единичное сравнение.
- P2 live bench после прошивки: active USB RPS `944.6 Hz`, p50 `1.00 мс`, `0` dt-дропов >5 мс. Однако зафиксировано лишь `1.19 s` валидных координат, 2 lift gaps и широкий X/Y span; это невалидный статический noise-тест, если перо не двигали.

**Unicorn-метрики `p2`:**

- Hand tremor 7 Гц + EMR: `36.1 → 19.6 counts` (1.8×).
- Vertical EMR: `19.4 → 1.8 counts` (~0.31 px).
- 240 BPM stream: lag `+0.32 мс`, perp noise `12.8 → 9.8`.
- Fast jump + stop: `0 counts` lag, `0%` overshoot.

**Unicorn-метрики `p3`:**

- Hand tremor: `36.1 → 14.3 counts` (2.5×).
- Vertical EMR: `19.4 → 5.0 counts` (~0.87 px).
- 240 BPM stream: lag `+0.50 мс`.
- Fast jump + stop: `0%` overshoot.

Это синтетические/эмуляторные проверки, а не гарантия каждого живого прогона. Живые цифры зависят от USB-контроллера, загрузки CPU, состояния пера и прогрева.

### Игровой результат

- Карта: `U make my heart beat fast! [elzix's insane <3] +DT`, 3.95★.
- **92.46%**, `195x` combo, **1 miss**, **0 fifty-drops**.
- По анализу реплея: `0` телепортов и `0` замираний на этом прогоне.
- Сравнивать реплеи только при одинаковых модах и примерно одинаковом прогреве; ранние сравнения «на холодную» с разогретыми давали ложные выводы.

---

## 8. Известные баги и что с ними сделано

### Текущее состояние (проверено 2026-12-06)

- До первой перешивки был залит **`p2` v0.3.2** (CRC `0x531B`) с OTD `RadialFollow`.
- `cfw-flash` не передавал в `xppen-tools update` подтверждение `UPDATE 28BD:1227`, поэтому прошивка молча не записывалась. Исправлено (теперь передаётся автоматически).
- После исправления сначала залит `p1` (CRC `0x2838`), затем по просьбе пользователя повторно залит **`p2` v0.3.2** (CRC `0x531B`, verified). Сейчас тестируется `p2 + OTD RF8`.
- 2026-12-06 OTD `InnerRadius` изменён `5 → 8 px`; статический A/B на выходе OTD показал `1.23 → 0.92 px RMS`. OTD daemon активен.
- После прошивки p2 сыграна та же `U make my heart beat fast! +DT`: `88.98%`, `123x`, `3 miss`, `aim_err_norm_med=0.355`. Это перспективно, но пока одна попытка.
- Следующая проверка: повторить `bench 5` с действительно неподвижным пером в активной области; последний bench имел только `1.19 s` валидных данных, 2 lift gaps и широкий X/Y span, поэтому не годится как статический шумовой замер.
- Предыдущий аудит ошибочно утверждал, что залит `p1` (на самом деле был `p2`). Теперь состояние проверено по баннеру и CRC.
- Рекорд 92.46% был на `p1` без фильтров OTD; текущий эксперимент — `p2` + OTD `RadialFollow 8 px`.

### Спиннер / потеря резонанса

Исторический баг: на `Yuuaku no Inori`, спиннер `t≈345 s`, курсор замирал на 130–200 мс и телепортировался. Причина — резкое нажатие/отпускание смещало LC-резонанс, а при `press_div=48`, `coil=17` и слишком высоком пороге потери пера срабатывал `reset_pen_lost`.

В v0.3.2:

- `press_div` снижен до `28` в движении / `10` в покое;
- `coil` возвращён на `18`;
- порог потери пера — `0.55×`;
- добавлен Signal-Drop Instant Auto-Retune;
- добавлен 1-Frame Teleport Guard;
- `calc_axis_5pt` получил жёсткие clamp’ы и проверку границ.

На рекордном прогоне `p1` телепортов/замираний не было. Но фикс стоит ещё проверить на быстром спиннере с резким нажатием/отпусканием и `bench 5`.

### `runtime-diag`

`xppen-tools runtime-diag` возвращает ошибку «only supported by CyanopenMod CFW». Это не поломка: в Star03-OSU-CFW нет этого диагностического протокола. Использовать `cfw-flash bench` / `diag`.

### Устаревшие тексты

- `README_RU.md` — от v0.1: местами пишет `adc=22`, `1/48`, `~900 Гц`, `p2 = 3×3`. Это уже не соответствует текущему manifest.
- `cfw-flash list` тоже печатает старые описания (`adc=16`, `1/28`) и старые примеры (`adc=22`, `1/48`).
- Актуальные параметры — в `build_cfw.py` / `profiles/manifest.json`, а не в этих текстах.

### Имена версий

ID профилей и имена файлов содержат `v03`, но баннер и исходник — **v0.3.2**. Это не разные прошивки; так исторически сложилось.

---

## 9. Сборка

```bash
cd ~/osu-coach/tools/star03-cfw
python3 build_cfw.py
./cfw-flash verify
```

Нужны:

- `clang` с target `mipsel-none-elf`
- `ld.lld`, `llvm-objcopy`, `llvm-nm`
- Python-пакеты `capstone`, `keystone`, `unicorn`

`build_cfw.py`:

- берёт **immutable stock** `~/osu-coach/backups/xppen_star03_ug901_stock_IMMUTABLE/ic901-code.bin`;
- проверяет точные stock-опкоды перед каждым патчем (при mismatch — abort);
- компилирует C в пещеру `0x9D01B800`;
- проверяет, что пещера была `0xFF`;
- генерирует `.bin`, `.hex` и `profiles/manifest.json`.

Исходники:

- `src/cfw_core.c` — основная логика.
- `src/cfw.ld` — линкер.
- `src/radial_lut.h` — LUT soft-knee.
- `verify_cfw_unicorn.py` — статическая + Unicorn-проверка.
- `diag_noise.py` — FFT/шум.
- `cfw-flash` — CLI.

---

## 10. Бэкапы и восстановление

**Заводские бэкапы:**

- `~/osu-coach/backups/xppen_star03_ug901_stock/`
- `~/osu-coach/backups/xppen_star03_ug901_stock_IMMUTABLE/`

Ключевые файлы:

- `ic901-main.bin` — полный 128 КиБ образ.
- `ic901-code.bin` — application 102400 B.
- `ic901-loader.bin` — bootloader 24576 B.
- `ic901-boot-flash.bin` — boot flag page.
- `ic901-vectors.bin` — vectors.
- `ic901-stock.hex` — готовый к recovery IHEX.

**Откат:**

```bash
./cfw-flash rollback   # v10, 380 Гц, 0 дропов
./cfw-flash stock      # заводская
```

Если что-то пошло не так и планшет в DFU:

```bash
cd ~/osu-coach/tools/xppen-tools
./xppen-tools info --pid 1227
./xppen-tools update ~/osu-coach/tools/star03-cfw/profiles/p1_v03_5x5_raw_975hz.hex
# или
./xppen-tools update ~/osu-coach/backups/xppen_star03_ug901_stock_IMMUTABLE/ic901-stock.hex
```

Не трогать `0x9D000000..0x9D005FFF` и `0x9D01E000..0x9D01EFFF`. Это единственные реально опасные области.

---

## 11. Что делать дальше

### Если цель — играть

Сейчас тестируется `p2 + OTD RadialFollow (InnerRadius=8)`. Для A/B без перепрошивки:

```bash
./cfw-flash otd-raw           # оставить только встроенный фильтр p2
./cfw-flash otd-radial-only   # вернуть OTD RadialFollow
```

Для возврата к прежнему RAW-базису:

```bash
./cfw-flash flash p1
./cfw-flash otd-raw
```

Сравнивать на одной карте и одинаковых модах; менять только один параметр за раз.

### Если цель — проверить/продолжить разработку

1. `./cfw-flash verify` — убедиться, что все 4 профиля проходят.
2. `./cfw-flash bench 6` — снять живой RPS/шум (нужно водить пером; OTD временно остановится).
3. `./cfw-flash diag 3.5` — FFT-диагностика шума.
4. Для проверки спиннер-фикса: `p1`, быстрый спиннер с резким нажатием/отпусканием, затем анализ реплея на `freeze`/`teleport`.
5. При пересборке: `python3 build_cfw.py` → `./cfw-flash verify` → `./cfw-flash flash p1` → `./cfw-flash bench 6`.

### Технический долг

- Обновить `README_RU.md` и тексты `cfw-flash list` под актуальные `adc=16`, `1/28`, `v0.3.2`.
- Добавить в `cfw-flash` команду `status`: читать баннер/CRC через DFU и показывать, какой профиль реально залит.
- Убрать из `profiles/` старые неиспользуемые `.bin/.hex` или пометить их `legacy/`.
- Добавить git-репозиторий, если проект будет развиваться (сейчас его нет).
- Добавить SHA256-проверку для `v10` и `stock` в `cfw-flash` (сейчас проверяются только профили из manifest).
- Проверить спиннер-фикс на нескольких живых прогонах, а не только на одном реплее.
- Всегда проверять реальный профиль чтением баннера/CRC через DFU, а не по истории команд (2026-12-06 аудит ошибался: думал `p1`, был `p2`).

---

## 12. Быстрая шпаргалка

```bash
cd ~/osu-coach/tools/star03-cfw

# текущий тест: p2 + OTD RF8
# изолировать встроенный p2-фильтр:
./cfw-flash otd-raw
# вернуть OTD RadialFollow:
./cfw-flash otd-radial-only

# другие профили
./cfw-flash flash p1        # прежний RAW-базис
./cfw-flash flash p4

# откат
./cfw-flash rollback
./cfw-flash stock

# диагностика
./cfw-flash verify
./cfw-flash bench 6
./cfw-flash diag 3.5
```

**Главное правило:** перо убрать на 5+ см перед прошивкой и на 3 секунды после.  
**Главное ограничение:** не трогать bootloader `0x9D000000..0x9D005FFF` и calibration `0x9D01E000..0x9D01EFFF`.  
**Фактически сейчас:** `p2` v0.3.2 (CRC `0x531B`) + OTD `RadialFollow`, Inner 8 px.  
**Рекордный сетап:** `p1` + `otd-raw` (чистый RAW, 92.46% на U make my heart beat fast! +DT).

---

## 13. Web-прошивальщик Star03 HUB (2026-12-10)

Сделан статический сайт `site/` в стилистике FGG-HUB: тёмный фон, пилюля
«My devices», карточка с пунктирной рамкой, нижняя кнопка «Connect device».

Что уже работает и проверено на живом планшете (Linux, Chromium 155):

- Вход в DFU из runtime через WebUSB: магический `GET_DESCRIPTOR` string `0xC8`.
- Прошивка через WebHID: 583 кадра Intel-HEX, стирание, CRC `0x802D`,
  FINALIZE, возврат в runtime `28BD:0907`.
- Профили p1/p5/v10/stock и проверка CRC на устройстве.
- HID-фильтр по vendor usage page, чтобы в диалоге был только нужный интерфейс:
  runtime `0xFF0A`, DFU `0xFF00`.
- Нативные сборки остаются в `downloads/` как fallback.

Текущее состояние после тестов: **p1 v0.4.0, CRC `0x802D`, runtime**,
OTD снова видит планшет (проверено `xppen-tools info`).

Файлы:

- `site/` — готовый статический сайт.
- `star03-web-flasher-site.zip` — архив для HTTPS-хостинга.
- `site/README_RU.md` — инструкция по деплою и прошивке.
- `site/serve.sh` — локальный предпросмотр на `http://127.0.0.1:8799/`.

Важно: WebHID/WebUSB работают только на HTTPS или `localhost`. Если на
Windows/macOS WebUSB заблокирует HID-устройство, сайт предложит нативный
прошивальщик. DFU-планшет можно прошить из браузера в любом случае.

Дополнительно (2026-12-10): убрана пилюля «My devices», иконка устройства
заменена на чип, добавлен выбор языка RU/EN/中文 (сохраняется в localStorage).
Китайский шрифт — локальный subset `site/fonts/star03-cjk.woff` (54 КБ), без
Google Fonts. Скроллбары тёмные, без системных стрелок.

---

## 14. Hallmark redesign: индустриальный app screen (2026-12-10)

Полный редизайн интерфейса в стиле сухой десктопной утилиты (Linear/VIA):
плоские панели `#111114` с рамкой `1px solid #27272a`, без фиолетового акцента,
градиентов и свечений; выравнивание по левому краю; моноширинные VID:PID, CRC,
частоты и лог. Профили показаны таблицей, состояние устройства — spec-таблицей.

Модалка «Перед прошивкой»: плоская карточка, красная полоска 2px сверху,
две короткие строки, моноширинный таймер, кнопка «Отмена», тонкий прогресс-бар
на 3 секунды. Свечения и тега PRE-FLASH нет.

Во время записи профили и кнопка отключения блокируются (disabled + guard).

Проверка Hallmark: `sloplint --scope app` — 0 FAIL / 0 REFLEX / 0 WARN;
`--kept` — ссылки 4/4, script hooks 3/3. Render-tier не запускался: нет
`puppeteer-core`; визуальная проверка — через локальный браузер и скриншоты.

Файлы: `site/index.html`, `site/styles.css`, `site/tokens.css`, `site/base.css`,
`site/app.js` (только презентационные правки и guard). WebHID-логика, профили
и набор языков RU/EN/ZH сохранены; в переводах поправлена только пунктуация
(точки/тире в мета-строках), чтобы пройти copy-гейты.

---

## 15. Анимация меню языка и автоподключение (2026-12-10)

### Меню языка

Открытие меню языка теперь анимировано: карточка выезжает вниз на 6 px с
fade, пункты появляются каскадом с задержкой 24/48/72 мс, галочка активного
языка всплывает на 96 мс. Длительность 220 мс, только `transform` и `opacity`,
`prefers-reduced-motion` обнуляет задержки и длительность.

Меню выровнено по правому краю блока `.top-actions` (ширина 184 px, `right: 0`),
поэтому в пустом состоянии оно полностью перекрывает светлую кнопку
«Подключить устройство», а не оставляет от неё обрезанный фрагмент.

### Автоподключение

Добавлены `findKnownDevice()` и `autoConnectKnown()`:

- при загрузке страницы сайт сам открывает уже разрешённый runtime-планшет;
- после входа в DFU ждёт `28BD:1227` до 7 с и подключается автоматически;
- после успешной прошивки ждёт возврат `28BD:0907` до 9 с и сам возвращается
  в runtime;
- слушает `navigator.hid.connect` и подхватывает планшет после переподключения
  USB;
- при возврате на вкладку (`visibilitychange`) повторяет попытку, если планшет
  ещё не подключён;
- явный **Disconnect** ставит `userDisconnected`, поэтому автоподключение не
  спорит с намерением пользователя;
- токен `autoConnectToken` отменяет фоновый опрос при ручном подключении.
- `expectDisconnect` сбрасывается после FINALIZE и при подключении runtime,
  чтобы поздний `disconnect` не оставлял UI в режиме прошивки.

Первое подключение к DFU по-прежнему требует жеста: Chrome не выдаёт
разрешение на новое HID-устройство без действия пользователя. После первого
разрешения переходы DFU → runtime и перезагрузка страницы проходят без
повторного нажатия «Connect».

### Проверка

- Живой планшет `28BD:0907`: автоподключение при загрузке страницы работает,
  консоль без ошибок.
- Mock WebHID/WebUSB: runtime → DFU автоподключение, DFU → runtime после
  переподключения, загрузка сразу в DFU, пустое состояние без ошибок.
- `sloplint --scope app --kept`: 0 FAIL / 0 REFLEX / 0 WARN, ссылки 4/4,
  script hooks 3/3.
- WebHID-протокол, профили и CRC не менялись; правки в `app.js` касаются
  только подключения и презентации.

Версии ассетов: `styles.css?v=22`, `app.js?v=23`.

---

## 16. Вычитка интерфейса RU/EN/ZH (2026-12-10)

Прошёл по всем экранам и убрал кальки, канцелярит и повторы:

- Рабочий режим: заголовок «Обновление прошивки», подзаголовок без «Режим
  работы», кнопки «Перейти в загрузчик» / «Уже в загрузчике (DFU)», подпись
  «После перехода выберите устройство 28BD:1227 в окне Chrome». То же в EN/ZH.
- В таблице статусов режим теперь «Обычный» / «Normal» / «正常» вместо
  «Рабочий режим» / «Runtime» / «运行时». Имя устройства берётся из модели
  «XP-Pen Star 03 v2», а не из USB-поля «10 inch PenTablet».
- Пустое состояние: «Планшет не подключён» вместо «Нет авторизованных
  устройств», короткое пояснение про HID.
- Нет WebHID/HTTPS: «Браузер не поддерживается» / «Нужен HTTPS», без повторов
  в кнопке; кнопка подключения отключена, блок восстановления скрыт.
- DFU: «Готов к прошивке» + «Перед записью идёт 3-секундный отсчёт», статус
  «HID-канал открыт» вместо тройного «загрузчик подключён».
- Запись/готово/ошибка: «Идёт обновление», «Прошивка обновлена», «Ошибка»;
  ошибка показывается один раз в подзаголовке, статус — «Остановлено», без
  дублирующего тоста. Лог прошивки переведён, VID:PID в логе в верхнем регистре.
- Восстановление: блок «Восстановление» / «Завершите прерванное обновление
  через загрузчик» / «Продолжить обновление».
- Модалка: короткое пояснение, требования WebHID/WebUSB и ручной DFU без
  ссылок на несуществующие подписи кнопок.
- Тосты и ошибки: убраны повторы, локализованы timeout, CRC mismatch, загрузка
  и обрезка файла прошивки.

Технически: WebHID/DFU-протокол, профили, CSS и анимации не менялись.
Пересобран subset `fonts/star03-cjk-v4.woff` под новые иероглифы (имя файла
прежнее). `sloplint --scope app --kept`: 0 FAIL / 0 REFLEX / 0 WARN,
ссылки 4/4, script hooks 3/3.

Версии ассетов: `styles.css?v=22`, `app.js?v=34`.

Дополнительно: автоподключение при загрузке теперь опрашивает устройство до
3 секунд, а после `disconnect` делает короткую повторную попытку. Это ловит
переход runtime → DFU, когда событие `connect` приходит раньше очистки
предыдущего transport.

---

## 17. Колонка «Прошивка» вместо «Режим» (2026-12-10)

Средняя колонка карточки «Устройство» теперь называется «Прошивка» /
«Firmware» / «固件». Значение:

- **runtime:** читается фирменный USB string descriptor №4 через WebUSB
  `GET_DESCRIPTOR` (`value=0x0304`, `index=0x0409`), тот же источник, что у
  `xppen-tools info`. На живом планшете отдаёт `UG901_BPU1006_V11`.
- **DFU (28BD:1227):** выводится `DFU`.
- **нет WebUSB-разрешения / descriptor не читается:** `Unknown` /
  `Неизвестно` / `未知`.

Что проверено и почему не больше:

- HID-репорт runtime не отдаёт версию; `cfw_banner` лежит в памяти, но не
  публикуется в USB-дескрипторах.
- `bcdDevice` через WebUSB равен `0.0.0` — для версии прошивки бесполезен.
- CRC приложения читается только DFU-командой `0x04`; в runtime недоступен.
- CFW не переписывает строку `UG901_BPU1006_V11`, поэтому по descriptor нельзя
  отличить p1/p5/v10/stock. Колонка показывает реальную базовую метку, не
  выдуманную CFW-версию.
- В «Профиле» оставлено только имя профиля (`995 Hz RAW`), без `p1 / ...`,
  чтобы не дублировать ключ и версию.

CSS, анимации и WebHID/DFU-протокол не менялись. Версия ассетов:
`styles.css?v=22`, `app.js?v=35`.

---

## 18. Tektur и подтверждение успешной прошивки (2026-12-10)

### Шрифт

Подключён **Tektur** (OFL, Google Fonts) локально:
`site/fonts/tektur-latin.woff2`, `site/fonts/tektur-cyrillic.woff2`,
лицензия `site/fonts/OFL-Tektur.txt`. Кириллица и латиница покрыты,
китайский по-прежнему падает в `Star03 CJK`. Токены:
`--font-body` / `--font-display` начинаются с Tektur, `--font-mono`
остаётся системным моноширинным для VID:PID, CRC и лога. Внешних CDN нет.

### Успешная прошивка

После `FINALIZE` и проверки CRC на главном экране появляется плоский
success-баннер:

- зелёная полоса 2 px и галочка, без свечения;
- заголовок «Прошивка записана» / «Firmware flashed» / «固件已写入»;
- профиль и CRC, например «Профиль 995 Hz RAW. CRC 0x802D проверен»;
- пока идёт ребут: «Переподключение…»;
- после автоматического возврата в runtime: «Планшет в обычном режиме»;
- баннер живёт после перехода в runtime; через 8 секунд после «Планшет в
  обычном режиме» улетает вверх с fade (`success-out`), через 15 секунд —
  если переподключение так и не завершилось;
- кнопка × остаётся для ручного закрытия и запускает ту же анимацию;
- при старте новой прошивки/входе в DFU/Disconnect скрывается;
- страница прокручивается к баннеру, с учётом prefers-reduced-motion.

Старый тост «Планшет перезагружается…» убран, чтобы не дублировать баннер.
Логика WebHID/DFU и профили не менялись.

Проверка: mock-прошивка p1 прошла 583 кадра, CRC `0x802D`, FINALIZE,
баннер появился в done, затем обновился после runtime-переподключения.
`sloplint --scope app --kept`: 0 FAIL / 0 REFLEX / 0 WARN, ссылки 4/4.

Версии: `app.js?v=37`, `styles.css?v=24`, `tokens.css?v=2`.

---

## 19. Меню загрузки по платформам (2026-12-10)

Иконка загрузки в топбаре больше не скачивает universal-архив напрямую.
Клик открывает компактное меню:

- **Windows** → `downloads/star03-osu-cfw-v0.4.0-windows.zip`;
- **Linux** → `downloads/star03-osu-cfw-v0.4.0-linux.tar.gz`;
- **macOS** → disabled, «скоро» / «coming soon» / «即将推出».

Меню закрывается по клику вне, Escape, при выборе языка и после клика по
ссылке. С языковым меню они взаимоисключающие. Кнопка получила
`aria-haspopup="menu"` и `aria-expanded`; подписи обновляются в RU/EN/ZH.
Полный список в футере «Нативный прошивальщик / скачать» не менялся;
позже он переехал в это же меню (раздел 20).

CSS: `.download-wrap`, `.download-menu`, `.download-option`; анимация
открытия общая `menu-in` (переименована из `lang-menu-in`). Tektur
используется в пунктах, метаданные остаются mono.

Версии: `app.js?v=38`, `styles.css?v=25`, `tokens.css?v=2`.
`sloplint --scope app --kept`: 0 FAIL / 0 REFLEX / 0 WARN, ссылки 4/4.


---

## 20. Футер: только донат, нативный флешер в меню загрузок (2026-12-10)

Из футера удалены:

- meta-строка «Star03 HUB, экспериментальная прошивка / p1, CRC 0x802D,
  измерено 995.3 Гц, загрузчик не тронут»;
- кнопка «Нативный прошивальщик / скачать»;
- строка «Chrome / Edge, WebHID» (требования остались в модалке,
  `modal.browserNote`).

Футер теперь — одна центрированная донат-группа: сердечко, «Поддержать
проект» и три пилюли Boosty / DonationAlerts / Ko-fi. Ссылки пока заглушки
(`href="#"`), клик показывает локализованный тост «Донат-ссылка скоро
появится». После замены `href` на реальный URL обработчик перестаёт
перехватывать клик. На мобильных группа переносится и остаётся по центру.

Нативный флешер не потерян: в меню загрузки добавлен пункт «Нативный
прошивальщик / все сборки» с разделителем. Он закрывает меню и открывает
прежнюю модалку с macOS/universal и manual DFU; `#nativeBtn` переехал туда,
`showNativeModal`/`hideNativeModal` не менялись.

Новые ключи: `donate.label`, `donate.soon`, `download.native`,
`download.nativeMeta` (RU/EN/ZH). Удалены `footer.left`, `footer.right`,
`under.native`, `browser.ok/useChrome/https`. CSS: `.download-divider`,
`.download-option { white-space: nowrap }`, меню шириной 260px; футер
центрирован. CJK-сабсет v5 пересобран под новые подписи.

Версии: `app.js?v=40`, `styles.css?v=27`, `tokens.css?v=3`.
`sloplint --scope app --kept`: 0 FAIL / 0 REFLEX / 0 WARN, ссылки 4/4.

Архив: `star03-web-flasher-site.zip`
SHA-256: `2f26e7dd55fea48cd38204bbaa3da7791861f4ac5818870a70b182d56f75014f`

---

## 21. Гайд по подключению и web-профили v0.5 (2026-12-10)

В топбар добавлена кнопка-книга `#guideBtn` → модалка «Как подключить».
Внутри — вкладки Windows/Linux, локализация RU/EN/ZH, мобильная вёрстка.

Linux-гайд содержит готовый udev-блок с кнопкой копирования:

```bash
printf '%s\n' \
  'SUBSYSTEM=="hidraw", ATTRS{idVendor}=="28bd", TAG+="uaccess"' \
  'SUBSYSTEM=="usb", ENV{DEVTYPE}=="usb_device", ATTR{idVendor}=="28bd", TAG+="uaccess"' \
  'SUBSYSTEM=="hidraw", ATTRS{idVendor}=="056a", TAG+="uaccess"' \
  'SUBSYSTEM=="usb", ENV{DEVTYPE}=="usb_device", ATTR{idVendor}=="0ac3", ATTR{idProduct}=="ff0f", TAG+="uaccess"' \
  | sudo tee /etc/udev/rules.d/70-star03-browser.rules >/dev/null
sudo udevadm control --reload-rules
```

Правило покрывает Star03 runtime/DFU (`28bd`), Wacom (`056a`) и XP-Pen
(`0ac3:ff0f`). После установки — переподключить планшет. В гайде больше нет
`localhost`: пользовательская версия рассчитана на боевой HTTPS-хостинг.

Web-профили обновлены на v0.5:

- `p8` — 998 Hz RAW + Pressure (recommended), CRC `0x00EC`;
- `p9` — 1000 Hz Pure-OSU, CRC `0xB860`;
- `p12` — Light Smoothing (experimental), EMA alpha=32, CRC `0x67B2`;
- `v10` и `stock` — откаты.

`p1`/`p5` убраны из web-манифеста и `.b64`; в native-каталоге и `profiles/`
они остаются. Fallback в `app.js` и `state.selected` переведены на `p8`,
тег recommended — на `p8`, experimental — на `p12`.

CJK-сабсет пересобран в `star03-cjk-v6.woff` (248 глифов) под новые строки
гайда. Версии: `app.js?v=42`, `styles.css?v=28`, `tokens.css?v=4`.

`sloplint --scope app --kept`: 0 FAIL / 0 REFLEX / 0 WARN, ссылки 4/4.
Проверено: RU/EN/ZH, копирование udev-блока, мобильный 390 px, без overflow.

**Релиз ещё не собран:** `star03-web-flasher-site.zip` не пересобран,
нативные архивы всё ещё v0.4.0 с p1/p5. Следующий шаг — native v0.5,
download-меню и финальный zip.

---

## 22. Git-репозиторий, version feed и update banner (2026-12-11)

- Донат-блок в футере скрыт (`hidden`), ссылки добавим позже; разметка и
  обработчики сохранены.
- В футере теперь `v0.5.0` + «Что нового». Модалка changelog берёт заметки из
  `site/version.json` (RU/EN/ZH), показывает версию и дату.
- `site/app.js` содержит `APP_VERSION = "0.5.0"`; при загрузке и раз в 5 минут
  сайт тянет `version.json` с cache-bust. Если версия новее — под топбаром
  появляется полоса обновления с mint-точкой, кнопкой «Что нового» и
  закрытием на сессию.
- `site/version.json`: `version`, `date`, `url`, `repo`, локализованные `notes`.
  Сейчас `url`/`repo` пустые — ссылка на релиз/репозиторий скрыта.
- Git-репозиторий создан: **private**
  <https://github.com/qwertyuiopftft/star03-hub>, ветка `main`, коммит
  `a08dde7 Star03 HUB v0.5.0`.
- Push файла `.github/workflows/pages.yml` GitHub отклонил: у OAuth-токена
  `gh` нет scope `workflow`. Шаблон workflow лежит в `tools/github-pages.yml`;
  после `gh auth refresh -s workflow` его нужно скопировать в
  `.github/workflows/pages.yml` и запушить. Repo private: для GitHub Pages
  нужен подходящий план или public/external HTTPS hosting.
- `tools/check_release.py` сверяет тег, `site/version.json` и `APP_VERSION`.
- Версии сайта: `app.js?v=43`, `styles.css?v=29`, `tokens.css?v=5`,
  CJK v7 (267 глифов).
- Проверки: update banner (искусственно `0.5.1`), changelog RU/EN/ZH,
  donation hidden, guide/copy, mobile 390 px, `sloplint` clean.

**Сделано в разделе 23:** нативные архивы v0.5, download-меню на v0.5,
`star03-web-flasher-site.zip`, тег и GitHub Release `v0.5.0`.

---

## 23. v0.5.0: нативные архивы и release packaging (2026-12-11)

- `dist/star03-osu-cfw-v0.5.0/` — нативный Python-флешер v0.5.0:
  профили `p8` (recommended), `p9`, `p12`, `v10`, `stock`;
  `star03_flasher.py list` проверен, все SHA256 профилей сходятся.
- Старый `dist/star03-osu-cfw-v0.4.0/` удалён из рабочего дерева (остался в
  истории Git); старые v0.4.0-архивы убраны из `site/downloads/`.
- Собраны архивы:
  - `site/downloads/star03-osu-cfw-v0.5.0-windows.zip`
  - `site/downloads/star03-osu-cfw-v0.5.0-linux.tar.gz`
  - `site/downloads/star03-osu-cfw-v0.5.0-macos.tar.gz`
  - `site/downloads/star03-osu-cfw-v0.5.0-universal.zip`
- Download-меню и модалка «Нативный прошивальщик» переведены на v0.5.0,
  все ссылки проверены `HTTP 200`; macOS в верхнем меню всё ещё disabled
  «скоро», но macOS-архив доступен в нативном списке.
- `site/version.json` обновлён: дата `2026-12-11`, добавлен пункт про
  нативные архивы; `CHANGELOG.md` — та же дата.
- Пересобран `star03-web-flasher-site.zip` (5.2 МБ):
  `SHA-256 4cc2b354663ba6deb7b2cc3dcacca92dee0d489142466679f421b993bc017480`.
- `tools/check_release.py v0.5.0` проходит.
- Тег и GitHub Release созданы:
  <https://github.com/qwertyuiopftft/star03-hub/releases/tag/v0.5.0>
  (private). Ассеты: site zip + четыре нативных архива.
- Локальный и релизный `star03-web-flasher-site.zip` совпадают по SHA-256.

**Остаётся:** push workflow с scope `workflow` (шаблон
`tools/github-pages.yml`), public/Pro для GitHub Pages либо внешний HTTPS
хостинг. Сам сайт с version feed и changelog готов.

---

## 24. Хостинг на Cloudflare Pages (2026-12-11)

- Сайт задеплоен напрямую из `site/` в Cloudflare Pages:
  - проект: `star03-hub`, production branch `main`;
  - production URL: <https://star03-hub.pages.dev/>;
  - последний deployment: `caa24f59-8dfe-4a30-9b28-2362e9b8fb68`;
  - загружено 20 файлов (~5.2 МБ): `firmware/*.b64`, `downloads/*`,
    шрифты, `version.json`; повторный деплой проверен через
    `tools/deploy_site.sh`.
- Репозиторий остаётся **private**; ссылки на него и на релиз в
  `site/version.json` (`repo`, `url`) намеренно пустые.
- Добавлен `tools/deploy_site.sh`: проверяет версию, собирает чистый staging
  без `.hallmark`, `.wrangler`, README и делает `wrangler pages deploy`.
- Cloudflare-аккаунт `akmoy44@gmail.com`, account id
  `dacf904f0af1f58ee320df694881bedd`; wrangler авторизован через OAuth.
  Креды не коммитятся.
- Cloudflare agent setup: глобально установлены skills в
  `~/.agents/skills/` (k2, workers, wrangler и др.); MCP-сервер `cloudflare`
  добавлен в `~/.config/opencode/opencode.json`, статус `pending` — нужно
  выполнить `/mcps` в OpenCode и войти в Cloudflare. `cf` CLI не ставился.
- **Важно:** в сети Beltelecom `*.pages.dev` блокируется: локальный DNS
  отдаёт `82.209.230.73`, HTTP отвечает 302 на `rd.beltelecom.by`, HTTPS
  рвёт TLS handshake. Внешняя проверка check-host.net: `200` из Бразилии,
  Украины и США; `version.json`, `firmware/manifest.json` и ZIP-архив
  отдаются. Для Беларуси/России нужен кастомный домен на этом же
  Pages-проекте.
- Проверка локально: `node --check site/app.js`, `sloplint` чистый,
  `tools/check_release.py v0.5.0` проходит.

---

## 25. Автодеплой Git → Cloudflare Pages (2026-12-11)

- Cloudflare Pages `star03-hub` подключён к GitHub
  `qwertyuiopftft/star03-hub` через GitHub App. Доступ приложения ограничен
  только этим репозиторием.
- Настройки сборки:
  - production branch: `main`;
  - build command: `bash tools/build_site.sh`;
  - build output: `site-dist`;
  - automatic deployments: enabled.
- Первый автозапуск на коммите `37abea6` завершился **Failure**: в репозитории
  ещё не было `tools/build_site.sh`.
- После коммита `64e8a07` (`Add clean static site build for Pages Git
  deploys`) автодеплой прошёл:
  - deployment `5d2d4c18-acc7-4c47-a42e-4c2c973c83f9`;
  - source `64e8a07`, status `success`, 15 s, 20 assets;
  - production URL `https://star03-hub.pages.dev/` обновлён.
- Build log: clone → `bash tools/build_site.sh` → `site-dist` → upload 20/20 →
  success.
- Проверка снаружи: `star03-hub.pages.dev/version.json` и deployment URL
  отдают `200`, `Content-Type: application/json`, одинаковый ETag.
- `tools/deploy_site.sh` остаётся для ручного direct upload.
- Бесплатное зеркало `https://star03-hub.akmoy44.workers.dev/` — это
  Worker-прокси (`worker/proxy.js`) на текущий Pages production. Оно
  обновляется автоматически после каждого Pages-деплоя. Для работы прокси
  нужен compatibility flag `global_fetch_strictly_public`, иначе Worker
  получает error 1042 при fetch на `*.pages.dev`.
  `tools/deploy_worker.sh` нужен только при изменении кода прокси.

---

## 26. v0.5.1: Windows VM test и DEVID hotfix (2026-12-11)

- Физическую Windows с `/dev/sdc3` загрузили в QEMU/KVM с `-snapshot`
  (OVMF, q35, USB passthrough планшета), без изменения оригинального диска.
  Windows загрузилась, auto-login, Chrome на месте.
- Результаты:
  - сайт открывается на Windows-Chrome, WebHID видит `28BD:0907`;
  - WebUSB-запрос из сайта **не переключил** планшет в DFU (в VM; вероятно,
    так же на реальном Windows);
  - нативный `xppen-tools.exe dfu --runtime-pid 0907` **переключил**
    планшет в `28BD:1227`;
  - после ручного reattach DFU-устройства в QEMU сайт через WebHID
    прошил `p8`, дождался CRC и планшет вернулся в `28BD:0907`;
  - нативный `xppen-tools.exe info` и `dfu` на Windows работают;
    таймаут был в Python-обёртке при чтении DEVID через `dump`.
- Исправления:
  - `enter_dfu()` терпит таймаут `xppen-tools dfu` и опрашивает `28BD:1227`;
  - при таймауте DEVID на Windows флешер предлагает продолжить без проверки
    (CRC всё равно проверяет bootloader);
  - сайт в гайде и в подсказке DFU пишет команду
    `xppen-tools.exe dfu --runtime-pid 0907` и «Уже в загрузчике (DFU)»;
  - нативные архивы пересобраны как v0.5.1.
- QEMU-снапшот удалён, физическая Windows не изменялась. В VM DFU-устройство
  пришлось подключать вручную после re-enumeration; на реальном Windows
  оно должно появиться само.
- Пересобран `star03-web-flasher-site.zip` под v0.5.1:
  `SHA-256 9a4b3c2346791a184743832b654d8da2746dd91b1fcdf0dd10acd60cbde90575`.
- Нативные архивы v0.5.1 и старый hotfix удалены из `site/downloads`;
  ссылки в меню и модалке переведены на v0.5.1.
- GitHub Release: <https://github.com/qwertyuiopftft/star03-hub/releases/tag/v0.5.1>
  (private). Ассеты: site zip + четыре нативных архива v0.5.1.
- `tools/check_release.py v0.5.1` проходит; локальный и релизный
  `star03-web-flasher-site.zip` совпадают по SHA-256.
- Проверка живого зеркала: v0.5.1, WebHID/WebUSB доступны, changelog 3 пункта,
  mobile 390 px без overflow, `sloplint` clean.

---

## 27. Windows: запрет WebUSB-входа в DFU + нативный гайд (2026-12-11)

- Причина: на Windows Chrome не может захватить HID-интерфейсы планшета,
  поэтому кнопка «Перейти в загрузчик» через WebUSB заведомо не работает.
  WebHID-прошивка уже находящегося в DFU планшета работает.
- Сайт:
  - на Windows кнопка входа в DFU скрыта, вместо неё показано объяснение
    и ссылка на скачивание Windows-архива;
  - кнопка «Уже в загрузчике (DFU)» остаётся — после ручного
    `xppen-tools.exe dfu --runtime-pid 0907`;
  - `enterBootloader()` дополнительно защищён проверкой ОС;
  - гайд Windows переписан на `flash.bat`: download → `1) Check` →
    `2) Flash p8` → при вопросе про DEVID ответить `y`;
  - тексты обновлены на en/ru/zh, `app.js?v=46`.
- Документация: `README.md`, `CHANGELOG.md`, `site/version.json` и
  `dist/star03-osu-cfw-v0.5.1/README.md` описывают нативный путь.
- Проверка: Playwright с Windows UA — кнопка входа скрыта, блок с
  предупреждением и ссылкой виден; с Linux UA — кнопка входа видна,
  предупреждение скрыто; mobile 390 px без overflow.
- Версия остаётся v0.5.1 (изменён только сайт); site zip пересобран.
