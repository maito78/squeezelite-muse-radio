# Squeezelite for the RaspiAudio Muse Radio (ESP32-S3)

Branch `muse-radio-plain-squeezebox` of RaspiAudio's squeezelite-esp32 fork (`master-v4.3`, 2025-11-26), with a real
`MUSE_RADIO` build target. Built with ESP-IDF v4.4.7, the version RaspiAudio's own image used.

## What this build adds

| Part | Stock RaspiAudio image (SQ011024) | This build |
|---|---|---|
| Buttons 1, 2, 3, ✓ | not supported (resistor ladder on one ADC pin) | `adckeys` GPIO expander: keys become GPIO 100–103 |
| Lower knob | not configured (both settings pointed at the top knob) | `rotary_config` A=6,B=7,SW=45: menu browsing, click = select |
| Screen | 320 px wide, frame hides the edges | 316x232, shifted 5 rows and 1 column (`ST7789:x=5:y=1`), red/blue swapped (`cswap`) |
| Battery | not supported (gauge is on ADC2) | `bat_config` reads ADC2 (`unit=2`); shown in the status bar (`icon=0` hides it) |
| Status bar | – | top 14 px drawn by the radio (Wi-Fi arcs, battery gauge, red below 15%); LMS is told the screen is 316×218 and the driver shifts its picture down (`GDS_SetRowShift`) |
| Wi-Fi networks | saved in the `nvs` partition (0x9000), which flashing the full image erases | saved in the `settings` partition, namespace `wifi` (`aplist` for the list): kept across flashes |
| Logs | UART only | also on the USB-C port |

Default controls (all editable in the web UI, *Hardware* tab):

- Top knob: volume, click = play/pause
- Bottom knob (`rotary_config` option `menu`): turn = up/down, click = open, hold = add to queue
- ✓: play the selected item (resume on Now Playing); hold = add to Favorites
- Button 3: back; hold = Home
- Button 1: Home; hold = power
- Button 2: Now Playing; hold = Favorites

Screen calibration: hold button 1 while the radio starts (or console `display_calibrate`). For each edge,
turn the lower knob until the yellow line is just visible and click; a test screen with border, center cross
and red/green/blue bars follows. Click saves `display_config` and restarts, hold cancels.

The screen shows the state before LMS takes over: Wi-Fi setup steps, connecting (5 attempts), the reason of a
failure, then the IP address.

Bluetooth is not possible: the ESP32-S3 has no Bluetooth Classic.

## Build

```sh
./build-museradio.sh     # Docker; output in build-s3/, single image build-s3/museradio-full.bin
```

## Flash

The radio's flash holds another firmware's partitions and settings, so **erase it first**.
Hold BOOT (inside the headphone jack) while plugging in USB to enter the bootloader. Then:

```sh
esptool.py --chip esp32s3 -p /dev/ttyACM0 erase_flash
esptool.py --chip esp32s3 -p /dev/ttyACM0 write_flash 0x0 build-s3/museradio-full.bin
```

Then join the `squeezelite-xxxxxx` Wi-Fi (password `squeezelite`) and configure Wi-Fi at 192.168.4.1.
In LMS, install the *SqueezeESP32* plugin so the screen shows artwork / VU / spectrum.

## Tuning without rebuilding (web UI → Credits → Show NVS Editor)

- **Screen crop**: `display_config`. `width` is the visible width, `y=` the column offset
  (with `rotate`, `y` moves horizontally, `x` vertically). Visible area = columns y … y+width-1.
- **Button levels**: `gpio_exp_config` `levels=` are raw 12-bit ADC readings for keys 0..3, `tolerance=`
  the accepted distance. With debug logging the idle reading is printed at boot ("adckeys on ADC1…").
- **Battery**: `bat_config` `scale=` maps a raw reading of 4095 to volts. 6.14 comes from RaspiAudio's radio
  firmware (raw 2000 = empty cell, 3.0 V); compare with a multimeter and adjust.
  The status bar icon uses a Li-ion curve per cell (3.4 V = 0 %, 3.7 V = 25 %, 3.9 V = 63 %, 4.2 V = 100 %):
  white, without colors. `icon=0` in `bat_config` turns it off.
- **Knob direction**: swap A and B in `rotary_config` / `volume_rotary`.
