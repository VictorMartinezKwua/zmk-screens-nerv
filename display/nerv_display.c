/* Monochrome OLED composition for Eyelash Corne. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <lvgl.h>
#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>
#include <zmk/battery.h>
#include <zmk/event_manager.h>

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zmk/ble.h>
#include <zmk/endpoints.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/keymap.h>
#include <zmk/split/central.h>
#else
#include <zmk/events/split_peripheral_status_changed.h>
#endif

#define OLED_WIDTH 32
#define OLED_HEIGHT 128
#define FRAME_BYTES (OLED_WIDTH * OLED_HEIGHT / 8)
#define PALETTE_BYTES 8
#define RELAY_NAME "nerv"

enum connection { LINK_UNKNOWN, LINK_USB, LINK_BLE };

struct oled_state {
    uint8_t frame;
    uint8_t battery;
    uint8_t connection;
    uint8_t profile;
    uint8_t profile_connected;
    uint8_t layer;
    uint8_t activity;
};

static lv_obj_t *canvas;
static uint8_t canvas_data[LV_IMG_BUF_SIZE_INDEXED_1BIT(OLED_HEIGHT, OLED_WIDTH)] __aligned(4);
static struct oled_state shown;
static bool has_drawn;

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include "assets/nerv.inc"
static atomic_t pending_keys;
static uint8_t activity;
static uint8_t wave_frame;
static uint8_t decay_ticks;
static uint8_t relayed_connection;
static int64_t next_relay;
#else
#include "assets/longinus.inc"
static atomic_t remote_connection;
static uint8_t spear_frame;
#endif

/* Logical portrait coordinates to the SSD1306's landscape bitmap. */
static void pixel(int x, int y, bool on) {
    if (x < 0 || x >= OLED_WIDTH || y < 0 || y >= OLED_HEIGHT) {
        return;
    }
    unsigned col = OLED_HEIGHT - 1 - y;
    unsigned offset = PALETTE_BYTES + x * OLED_HEIGHT / 8 + col / 8;
    uint8_t mask = BIT(7 - col % 8);
    if (on) {
        canvas_data[offset] |= mask;
    } else {
        canvas_data[offset] &= ~mask;
    }
}

static void rect(int x, int y, int width, int height) {
    for (int dy = 0; dy < height; dy++) {
        for (int dx = 0; dx < width; dx++) {
            pixel(x + dx, y + dy, true);
        }
    }
}

static void glyph(int x, int y, const uint8_t *rows, int width, int height) {
    for (int row = 0; row < height; row++) {
        for (int col = 0; col < width; col++) {
            if (rows[row] & BIT(width - 1 - col)) {
                pixel(x + col, y + row, true);
            }
        }
    }
}

static void small_text(int x, int y, const char *text) {
    static const uint8_t digits[][5] = {
        {7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7}, {7, 1, 7, 1, 7},
        {5, 5, 7, 1, 1}, {7, 4, 7, 1, 7}, {7, 4, 7, 5, 7}, {7, 1, 2, 2, 2},
        {7, 5, 7, 5, 7}, {7, 5, 7, 1, 7},
    };
    static const uint8_t percent[] = {5, 1, 2, 4, 5};
    static const uint8_t b[] = {6, 5, 6, 5, 6};
    static const uint8_t s[] = {7, 4, 7, 1, 7};
    static const uint8_t t[] = {7, 2, 2, 2, 2};
    static const uint8_t u[] = {5, 5, 5, 5, 7};
    static const uint8_t dash[] = {0, 0, 7, 0, 0};
    for (; *text; text++, x += 4) {
        const uint8_t *shape = dash;
        if (*text >= '0' && *text <= '9') {
            shape = digits[*text - '0'];
        } else {
            switch (*text) {
            case '%': shape = percent; break;
            case 'B': shape = b; break;
            case 'S': shape = s; break;
            case 'T': shape = t; break;
            case 'U': shape = u; break;
            }
        }
        glyph(x, y, shape, 3, 5);
    }
}

static void draw_header(const struct oled_state *state) {
    static const uint8_t usb[] = {8, 24, 40, 11, 42, 43, 62, 8, 8, 8};
    static const uint8_t ble[] = {8, 12, 42, 25, 14, 14, 25, 42, 12, 8};
    if (state->connection == LINK_USB) {
        glyph(2, 2, usb, 6, 10);
        small_text(2, 14, "USB");
    } else if (state->connection == LINK_BLE) {
        glyph(2, 2, ble, 6, 10);
        small_text(2, 14, "BT");
    } else {
        small_text(2, 14, "--");
    }

    char text[5];
    snprintf(text, sizeof(text), "%u%%", (unsigned)state->battery);
    int left = OLED_WIDTH - (int)strlen(text) * 4;
    int width = state->battery == 100 ? 6 : 7;
    int battery = left - width - 2;
    rect(battery, 4, width, 1);
    rect(battery, 8, width, 1);
    rect(battery, 5, 1, 3);
    rect(battery + width - 1, 5, 2, 3);
    if (state->battery > 0) {
        rect(battery + 2, 6, DIV_ROUND_UP(state->battery * 3, 100), 1);
    }
    small_text(left, 4, text);

    for (int i = 0; i < DIV_ROUND_UP(state->battery, 20); i++) {
        rect(15 + i * 3, 16, 2, 1);
    }
}

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
static void draw_footer(const struct oled_state *state) {
    static const uint8_t layer_glyphs[][8] = {
        {14, 27, 27, 27, 27, 27, 30, 15}, /* Q */
        {27, 27, 27, 27, 27, 31, 31, 10}, /* W */
        {31, 24, 24, 30, 24, 24, 24, 31}, /* E */
        {30, 27, 27, 30, 28, 26, 27, 25}, /* R */
        {27, 27, 31, 31, 27, 27, 27, 27}, /* N */
        {27, 27, 27, 27, 27, 27, 27, 14}, /* U */
        {27, 31, 31, 31, 27, 27, 27, 27}, /* M */
        {30, 27, 27, 30, 27, 27, 27, 30}, /* B */
        {15, 24, 24, 14, 3, 3, 3, 30},   /* S */
        {27, 27, 27, 14, 4, 4, 4, 4},    /* Y */
        {31, 24, 24, 30, 24, 24, 24, 24}, /* F */
    };
    static const uint8_t layer_letters[][4] = {
        {0, 1, 2, 3}, {4, 5, 6, 7}, {8, 9, 6, 7}, {10, 4, 0, 0},
    };
    static const uint8_t positions[] = {5, 10, 16, 22, 27};
    for (int i = 0; i < ARRAY_SIZE(positions); i++) {
        int x = positions[i];
        if (state->connection == LINK_BLE && i == state->profile) {
            rect(x - 1, 109, 3, 3);
            pixel(x, 110, state->profile_connected);
        } else {
            pixel(x - 1, 109, true);
            pixel(x + 1, 109, true);
            pixel(x - 1, 111, true);
            pixel(x + 1, 111, true);
        }
    }

    uint8_t layer = state->layer < ARRAY_SIZE(layer_letters) ? state->layer : 0;
    int count = layer == 3 ? 2 : 4;
    int left = (OLED_WIDTH + 1 - count * 6) / 2;
    for (int i = 0; i < count; i++) {
        glyph(left + i * 6, 117, layer_glyphs[layer_letters[layer][i]], 5, 8);
    }
}

static void draw_activity(uint8_t level) {
    for (int i = 0; i < 6; i++) {
        int x = 3 + i * 4;
        if (i < level) {
            rect(x, 100, 2, 1);
            rect(x + 1, 98, 2, 2);
            rect(x + 2, 97, 2, 1);
        } else {
            pixel(x + 1, 99, true);
        }
    }
}

static int track_typing(const zmk_event_t *event) {
    const struct zmk_keycode_state_changed *key = as_zmk_keycode_state_changed(event);
    if (key && key->state && key->usage_page == HID_USAGE_KEY &&
        !is_mod(key->usage_page, key->keycode)) {
        atomic_inc(&pending_keys);
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(nerv_typing, track_typing);
ZMK_SUBSCRIPTION(nerv_typing, zmk_keycode_state_changed);

static void populate_state(struct oled_state *state) {
    atomic_val_t presses = atomic_set(&pending_keys, 0);
    if (presses > 0) {
        activity = MIN(6, activity + MIN(presses, 6));
        decay_ticks = 0;
    } else if (activity && ++decay_ticks >= 2) {
        activity--;
        decay_ticks = 0;
    }
    state->activity = activity;
    if (activity) {
        state->frame = 1 + wave_frame++ % (ARRAY_SIZE(nerv_frames) - 1);
    }
    struct zmk_endpoint_instance endpoint = zmk_endpoints_selected();
    state->connection = endpoint.transport == ZMK_TRANSPORT_USB ? LINK_USB : LINK_BLE;
    state->profile = zmk_ble_active_profile_index();
    state->profile_connected = zmk_ble_active_profile_is_connected();
    state->layer = zmk_keymap_highest_layer_active();

    /* Send once on a change and every few seconds to resync after reconnect. */
    int64_t now = k_uptime_get();
    if (state->connection != relayed_connection || now >= next_relay) {
        struct zmk_split_relay_event_payload message = {
            .header = {.event_type_size = sizeof(RELAY_NAME) - 1, .event_data_size = 1},
            .event_type = RELAY_NAME,
            .event_data = {state->connection},
        };
        bool queued = zmk_split_central_send_relay_event(&message) == 0;
        relayed_connection = state->connection;
        next_relay = now + (queued ? 3000 : 500);
    }
}
#else
static int track_connection(const zmk_event_t *event) {
    const struct zmk_relay_event_received *message = as_zmk_relay_event_received(event);
    if (message && strcmp(message->event_name, RELAY_NAME) == 0 &&
        message->event_data_size == 1 && message->event_data[0] <= LINK_BLE) {
        atomic_set(&remote_connection, message->event_data[0]);
    }
    const struct zmk_split_peripheral_status_changed *split =
        as_zmk_split_peripheral_status_changed(event);
    if (split && !split->connected) {
        atomic_set(&remote_connection, LINK_UNKNOWN);
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(nerv_connection, track_connection);
ZMK_SUBSCRIPTION(nerv_connection, zmk_relay_event_received);
ZMK_SUBSCRIPTION(nerv_connection, zmk_split_peripheral_status_changed);

static void populate_state(struct oled_state *state) {
    state->frame = spear_frame++ % ARRAY_SIZE(longinus_frames);
    state->connection = atomic_get(&remote_connection);
}
#endif

static void refresh(lv_timer_t *timer) {
    ARG_UNUSED(timer);
    struct oled_state state = {.battery = MIN(zmk_battery_state_of_charge(), 100)};
    populate_state(&state);
    if (has_drawn && memcmp(&state, &shown, sizeof(state)) == 0) {
        return;
    }
    shown = state;
    has_drawn = true;

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    memcpy(canvas_data + PALETTE_BYTES, nerv_frames[state.frame], FRAME_BYTES);
    draw_activity(state.activity);
    draw_footer(&state);
#else
    memcpy(canvas_data + PALETTE_BYTES, longinus_frames[state.frame], FRAME_BYTES);
#endif
    draw_header(&state);
    lv_obj_invalidate(canvas);
}

lv_obj_t *zmk_display_status_screen(void) {
    /* The vendor panel uses the SSD1306's reverse-display mode. */
    bool inverted = DT_PROP(DT_CHOSEN(zephyr_display), inversion_on);
    lv_color_t background = inverted ? lv_color_white() : lv_color_black();
    lv_color_t foreground = inverted ? lv_color_black() : lv_color_white();
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, background, 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    canvas = lv_canvas_create(screen);
    lv_canvas_set_buffer(canvas, canvas_data, OLED_HEIGHT, OLED_WIDTH, LV_IMG_CF_INDEXED_1BIT);
    lv_canvas_set_palette(canvas, 0, background);
    lv_canvas_set_palette(canvas, 1, foreground);
    lv_obj_align(canvas, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_timer_create(refresh, 90, NULL);
    refresh(NULL);
    return screen;
}
