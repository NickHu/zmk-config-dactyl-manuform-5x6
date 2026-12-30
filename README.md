# Dactyl Manuform 5×6

Both controllers are nRFMicro 1.3 (nRF52840). The left half handles USB/BLE
and Miryoku. The right half forwards trackball input over BLE to the left.
BASE uses Caps Word, TAP uses Caps Lock, and navigation uses VI keys.

Mod-taps and layer-taps use balanced hold-tap with a 200 ms tapping term.
Pressing and releasing another key during the hold selects the hold action.
Layer-taps and non-Shift mod-taps use a 175 ms quick-tap window for repeats.
GUI, Alt and Ctrl mod-taps also force a tap within 150 ms of typing.
Shift mod-taps skip both rules so you can tap T and immediately hold it
for Shift, as in `that?`.

After 200 ms without typing, rolling the ball with no modifiers held
activates Miryoku BUTTON for 1.2 seconds after the last movement.
The left thumb keys Esc, Space and Tab become middle, left and right
click. The two extra left thumb
keys also keep BUTTON active until its timeout. Other keys cancel it.

Tap those extra keys for Backspace and Delete as usual. Hold for 200 ms
before rolling the ball to use either mode outside the TAP layer.

- Hold Backspace for smooth two-axis scrolling. Down scrolls down with
  standard host settings. Scroll speed depends on host HID support.
- Hold Delete to move the text caret with the ball. Each 32 counts on
  the dominant axis sends an arrow key. Hold Shift to select text or
  Ctrl to jump by word in editors that support those shortcuts.

The right half waits 5 ms after a motion interrupt and polls every 5 ms
while motion stays active. It uses the 32,768 Hz cycle counter to measure
2D speed before BLE transmission. After a gap over 20 ms, the first sample
uses the 5 ms interrupt window. Both axes share
the same gain, from 0.12× at rest through 0.25× at 4,000 counts/s to a maximum
of 0.55× at 16,000 counts/s. Fractional movement carries across samples.

## Build

With west, the Zephyr Python requirements, CMake, Ninja and the Zephyr SDK
ARM toolchain installed, run `bash build.sh`. The script creates a sibling
workspace called `dactyl-west`. To choose a separate workspace, pass its
path as the first argument. Each rebuild replaces its config directory. Use a new directory when changing the manifest.
The script builds three UF2s there and never flashes them.

The manifest pins ZMK, Miryoku and the PMW3389DM example. The local Zephyr
module extracts the example's 4,094 SROM bytes at build time. Only the right
half builds the driver. It checks product ID 0x47 and firmware ID 0xe8,
then reports signed X/Y movement at 2,000 CPI with X inverted.

## Before flashing

Confirm the sensor marking and wiring on the **right** half. Check supply
and logic levels against the actual breakout, including any regulator and
level shifting. Verify that external power stays on. RGB toggling is
decoupled from the external rail so turning off LEDs won't reset the sensor.

| SPI2 signal | nRF52840 | Pro Micro |
| --- | --- | --- |
| MOTION, active low with pull-up | P0.15 | D2 |
| CS, active low | P0.17 | D3 |
| SCK | P0.20 | D4 |
| MOSI | P0.13 | D5 |
| MISO | P0.24 | D6 |

SPI2 runs in mode 3 at 2 MHz. WS2812 data uses SPI3 on P0.08.
The matrix uses D7/D8 on both sides. Firmware sets the persistent UICR
GPIO mode for P0.09/P0.10, which disables NFC on those pins.

Flash each half with its matching UF2. If old split bonds prevent pairing,
settings_reset clears stored settings and bonds. Only use it intentionally
on both halves, then reload both regular images and re-pair.

Check typing on both sides first. Compare finger motion with the seated
ball and check both axes. If only a finger tracks, inspect the lens seating,
sensor-to-ball distance and ball finish before changing the driver.

## Power and diagnostics

Both halves drive P0.05 low at boot to enable the nRFMicro 1.3 charger.
The pinned ZMK board code checks a legacy board symbol and skips this
step, so the shared shield declares a GPIO hog. Confirm the controller
revision and battery wiring before connecting USB.

The left controller proxies the right battery level over BLE. RGB turns
off automatically on idle without cutting sensor power. After deep sleep,
press a key on the right half to wake the trackball. MEDIA offers only
external power on. If restoring a saved-off rail, reboot the right half
after enabling power to reload the sensor firmware.

For a diagnostic right build, add `-S zmk-usb-logging` before `--` in
the west build command. Normal builds leave USB logging off. Check the
right controller's serial log for product 0x47, SROM 0xe8 or SPI errors
before troubleshooting optics.
