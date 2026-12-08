# NERV dual OLED screens for ZMK

Typing-reactive NERV waves on the central half and two animated Longinus spears on the peripheral half. Designed for a split keyboard with two 128 × 32 SSD1306 monochrome I²C displays.

![NERV v4 dual-screen concept](eyelash-corne-nerv-v4/maqueta-nerv.png)

## Screen previews

| Central screen | Peripheral screen |
| --- | --- |
| ![NERV waves and layer indicators](eyelash-corne-nerv-v4/izquierda-32x128.png) | ![Intertwined Longinus spears](eyelash-corne-nerv-v4/derecha-32x128.png) |

The spears rotate through a 32-frame, one-bit animation. The NERV waves react to typing.

![Animated Longinus spear preview](eyelash-corne-nerv-v4/demo-nerv-longinus.gif)

## Complete Eyelash Corne configuration

For the full Eyelash Corne setup, including the keymap, firmware settings, OLED integration, and NERV display assets, see [Victor’s complete ZMK configuration](https://github.com/VictorMartinezKwua/zmk-corne-vims/tree/eyelash-volume-niceview). This repository also contains a smaller standalone example focused on the display integration.

## Install with the Eyelash Corne example

Copy `display/` and `zephyr/` into the root of your ZMK config repository. The complete board-specific example, including an OLED devicetree overlay and firmware settings, is in [`eyelash-corne-nerv-v4/`](eyelash-corne-nerv-v4/).

That example configures the Eyelash Corne wiring (SDA P0.17, SCL P0.20, address 0x3c) and central/peripheral split roles. Merge the overlay and relevant settings into your existing board files. Keep your own keymap and west manifest, adding any required split relay dependency and Kconfig settings from the example. Build firmware for your own board and flash each half with its matching build. Do not flash firmware built for the example onto another keyboard.

## Adapt to another split keyboard

The display source and both sprite sheets are in `display/`. Set up an SSD1306 node in each half's devicetree and select it as `zephyr,display`. Configure the I²C controller, pins, orientation, and inversion for your hardware. The status handoff currently expects ZMK split central/peripheral roles and split relay support. Layer labels and Bluetooth profile indicators are drawn on the central screen.

Edit the sprite sheets in `display/assets/` and regenerate their frame arrays with `python3 scripts/generate_nerv_frames.py` (requires Pillow).
