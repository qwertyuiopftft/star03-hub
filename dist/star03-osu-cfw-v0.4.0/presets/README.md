# OTD presets

These are **full OpenTabletDriver `settings.json` examples**, not small
filter-only snippets. Back up your current settings before replacing anything.

They assume:

- XP-Pen Star 03 (`28BD:0907`)
- 1920x1080 display
- tablet area 54.0 x 30.375 mm, rotation 180°
- LinuxArtistMode output

## `otd_settings_antichatter_3.5_1.5.json`

- `Devocub.Antichatter`: **enabled**
  - Latency 2.5
  - Strength 3.5
  - Multiplier 1.5
  - Frequency 1000
- `RadialFollow`: disabled
- `DisablePressure = true`, `DisableTilt = true`

This is the "smooth but heavier" profile. It removes most hand tremor/chatter
at the cost of some latency. Recommended with `p1` (RAW firmware).

## `otd_settings_rf8_inner8_outer15.json`

- `RadialFollowSmoothingScreenSpace`: **enabled**
  - InnerRadius 8.0
  - OuterRadius 15.0
  - SmoothingCoefficient 0.96
  - SoftKneeScale 2.0
  - SmoothingLeakCoefficient 0.05
- `Antichatter`: disabled
- `DisablePressure = true`, `DisableTilt = true`

This is the lighter profile from the earlier v0.3.2 tuning. It has less lag
than Antichatter, but the `pos1` firmware can still show small steps.

## `p5` smooth firmware

If you flash `p5` (avg + built-in RadialHyper), use **OTD RAW**:

- Disable RadialFollow
- Disable Antichatter
- Disable TemporalResampler / Reconstructor

The firmware already applies its own filter.
