# NERV dual OLED screens for ZMK

Typing-reactive NERV waves and layer/status display for the central half, plus an animated Longinus spear display for the peripheral half. Built for two 128×32 SSD1306 monochrome I²C OLEDs on an Eyelash Corne with nice!nano v2.

## Use the complete Eyelash example

Copy `examples/eyelash-corne-nerv-v4/display` and `examples/eyelash-corne-nerv-v4/zephyr` into the root of your ZMK config repository. Merge `eyelash_oled.dtsi` into your board overlay and include it from the keyboard keymap. It configures the Eyelash Corne OLED wiring (SDA P0.17, SCL P0.20, address 0x3c). Add the settings from `eyelash_corne.conf`, especially `CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM=y`, `CONFIG_ZMK_SPLIT_RELAY_EVENT=y`, and `CONFIG_NICE_OLED_WIDGET_STATUS=n`. Preserve your existing keymap and west manifest, merging only what you need.

Build one central and one peripheral firmware image for your own board, then flash each half with its matching image. Do not flash the example UF2s onto other keyboards.

## Adapt to another split keyboard

The display source and both sprite sheets are in `display/`. The example overlay is hardware-specific. Set up an SSD1306 node in each half's devicetree and select it as `zephyr,display`. Set its dimensions to 128×32 and configure orientation/inversion to match your panel. Configure the correct I²C controller and pins for your MCU. The renderer currently expects the split central/peripheral roles and ZMK split relay support to pass the host connection indicator to the other half. Layer labels and profile dots are central-side status elements.

The NERV and Longinus previews are in `examples/eyelash-corne-nerv-v4/`. Edit the sprite sheets and regenerate frame arrays with `python3 scripts/generate_nerv_frames.py` (Pillow required).

See the complete [Eyelash configuration example](examples/eyelash-corne-nerv-v4/).
