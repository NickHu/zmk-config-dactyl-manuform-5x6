# Dactyl Manuform 5×6

Both controllers are nRFMicro 1.3 (nRF52840). The left half handles USB/BLE
and Miryoku. The right half forwards trackball input over BLE to the left.
The keymap keeps the local VI navigation, Caps Lock and thumb changes.

## Build

With west, the Zephyr Python requirements, CMake, Ninja and the Zephyr SDK
ARM toolchain installed, run `bash build.sh`. The script creates a sibling
workspace called `dactyl-west`. To choose a separate workspace, pass its
path as the first argument. Use a new directory when changing the manifest.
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

The Media layer's `EP_TOG` can still cut external power independently
of RGB. A saved off state can turn the rail off again at startup. If
motion stops after toggling power, restore the rail and reboot the right
half with power enabled so it reloads the sensor firmware.

The left half is now central. If the host remembers a right-central
build, forget the old Bluetooth pairing and pair the left half again.
Use the reset image only if stale settings prevent reconnection.

For a diagnostic right build, add `-S zmk-usb-logging` before `--` in
the west build command. Normal builds leave USB logging off. Check the
right controller's serial log for product 0x47, SROM 0xe8 or SPI errors
before troubleshooting optics.
