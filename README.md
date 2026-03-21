- [Chinese](README.md)
- [English](README.md)

# Update List

- 2024/12/21
  1. Added support for zmk-studio (just refresh the left hand to use).
- 2024/10/24
  1. Modified power supply mode to reduce power consumption.
  2. Fixed the automatic shut-off feature for RGB power supply.

> If your keyboard was updated before October 24, please update to the latest firmware.
> 
---
# Contact Me

For 3D printed model files or any issues and malfunctions with the keyboard, please contact 380465425@qq.com

# How to Update the Keyboard

## 1. Edit the Keymap

Edit [config/eyelash_sofle.keymap](config/eyelash_sofle.keymap) directly, or use the keymap editor linked below. Common key codes use the format `&kp KEY_NAME` (e.g. `&kp RIGHT_GUI` for right cmd).

## 2. Build the Firmware

Push your changes to the `main` branch on GitHub. GitHub Actions will automatically build the firmware.

1. Go to your repo on GitHub
2. Click the **Actions** tab
3. Wait for the build to complete (green checkmark)
4. Click the completed workflow run
5. Download the **firmware** artifact (a `.zip` file containing `.uf2` files)

## 3. Flash the Firmware

1. Unzip the downloaded artifact — you'll get a left and right `.uf2` file
2. Put the **left half** into bootloader mode: double-tap the reset button on the left side
3. A USB drive called `NICENANO` (or similar) will appear on your Mac
4. Drag the left `.uf2` file onto that drive — it will flash and disconnect automatically
5. Repeat steps 2–4 for the **right half** using the right `.uf2` file

> Note: If only the keymap changed (no config changes), you typically only need to flash the left half.

---

# Sofle Keymap

Use this instead of the ZMK editor --> https://nickcoutsos.github.io/keymap-editor/

<img src="keymap-drawer/eyelash_sofle.svg" >

This will allow you to reference the actions defined in the header such as `RGB_TOG`.

| Define          | Action                                                        |
|-----------------|---------------------------------------------------------------|
| `RGB_ON`        | Turns the RGB feature on                                      |
| `RGB_OFF`       | Turns the RGB feature off                                     |
| `RGB_TOG`       | Toggles the RGB feature on and off                            |
| `RGB_HUI`       | Increases the hue of the RGB feature                          |
| `RGB_HUD`       | Decreases the hue of the RGB feature                          |
| `RGB_SAI`       | Increases the saturation of the RGB feature                   |
| `RGB_SAD`       | Decreases the saturation of the RGB feature                   |
| `RGB_BRI`       | Increases the brightness of the RGB feature                   |
| `RGB_BRD`       | Decreases the brightness of the RGB feature                   |
| `RGB_SPI`       | Increases the speed of the RGB feature effect’s animation     |
| `RGB_SPD`       | Decreases the speed of the RGB feature effect’s animation     |
| `RGB_EFF`       | Cycles the RGB feature’s effect forwards                      |
| `RGB_EFR`       | Cycles the RGB feature’s effect in reverse                    |
| `RGB_COLOR_HSB` | Sets a specific HSB (HSV) value for the underglow             |


