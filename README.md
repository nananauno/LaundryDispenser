# Pitatto: Laundry Dispenser

A device that doses laundry detergent and softener precisely, by weight. The name comes from
the Japanese "pittari," meaning "perfectly." It combines an M5Stack StopWatch's circular touch
display with a load cell (Mini Scales Unit) for weight feedback, so you get the same amount every
time instead of eyeballing it against measuring cups whose markings never quite agree between
brands.

## Overview

- A single load cell doses two different liquids. Each phase starts by taking a fresh baseline
  weight reading, then tracks the gain from that baseline as "amount poured," so one sensor can
  measure two separate liquids in sequence.
- Dosing is judged by weight, not by time, so it stays accurate even as pump flow rate varies.
- The load cell is zeroed automatically at startup, so no manual calibration step is needed.

## Features

- **Weight-based automatic dosing**: a load cell (M5Stack Mini Scales, HX711) monitors weight in
  real time and stops the pump automatically once the target weight is reached.
- **Circular touch UI**: the target amount (0.1-1.0 cups, in 0.1 steps) is shown in the center,
  with fan-shaped buttons above and below to adjust it, and arc gauges in the upper-left/upper-right
  showing live progress for detergent and softener.
- **Both-cups-on-the-scale flow**: detergent and softener cups sit on the scale from the start,
  poured back-to-back to their own target weights, with no repositioning mid-cycle.
- **Independent dosing buttons**: "DET" (detergent-only) and "SOFT" (softener-only) buttons allow
  topping up just one ingredient.
- **Automatic zero calibration on startup**: the load cell is repeatedly read and re-zeroed until
  the reading settles, retrying up to 10 times.

## Usage

1. **Place the cups on the scale**: put the detergent and softener cups on the tray (on top of the
   Mini Scales) before powering on. Whatever is on the platform at power-on becomes the "empty"
   baseline.
2. **Power on**: automatic zero calibration runs (the screen shows the retry count).
3. **Set the target amount**: use the "+" button at the top and the "-" button at the bottom of the
   screen to adjust the target amount (0.1-1.0 cups).
4. **Start dosing**:
   - Tap the band across the bottom half of the screen (MEASURE) to dose detergent then softener
     back-to-back, each up to its target amount.
   - Tap "DET" to dose detergent only, up to its target amount.
   - Tap "SOFT" to dose softener only, up to its target amount.
5. **Check progress**: the upper-left and upper-right arc gauges show live progress (measured vs.
   target, in grams). Dosing stops automatically once the target is reached.
   - The target amount cannot be changed while dosing is in progress.

### Hardware

- M5Stack StopWatch (the main unit, with a circular AMOLED touch display)
- M5Stack Unit Mini Scales (HX711 load cell) x1 (Grove I2C port: G10 = SDA, G11 = SCL)
- M5Stack Unit Watering (pump unit) x2, one for detergent and one for softener (controlled via
  GPIO3/GPIO4, HIGH = ON, mutually exclusive)

### Build & Flash

Built with PlatformIO.

```bash
pio run -t upload
```

## Not Yet Implemented / Known Limitations

- **Cup-to-gram tables are placeholders**: `kDetergentTableG` / `kSoftenerTableG` in
  `src/main.cpp` are provisional placeholder values, not final measured figures. They need to be
  replaced with values measured against the actual detergent and softener in use.
- **Conversion tables are hardcoded**: the tables currently live in source code. The plan is to
  move them to LittleFS so they can be tuned on-device.
- **On-device UI tuning not done**: button hit areas and layout ratios are still at their design
  values; they haven't been tuned against real-device usage yet.
- **Extended features not started**: automatic refill, low-stock notifications, and washing
  machine integration are still at the concept stage and not implemented.
