#include "pico/stdlib.h"
#include "bsp/board_api.h"
#include "tusb.h"
#include "class/hid/hid.h"
#include "usb_descriptors.h"

#define DEBOUNCE_MS 10
#define TURBO_INTERVAL_MS 80

typedef struct {
    uint pin;
    uint8_t keycode;
    bool turbo;
    bool was_down;
    uint32_t last_edge_ms;
    uint32_t last_turbo_ms;
} button_t;

static button_t buttons[] = {
    {18, HID_KEY_A, false, false, 0, 0},
    {19, HID_KEY_B, false, false, 0, 0},
    {20, HID_KEY_C, false, false, 0, 0},
    {21, HID_KEY_D, false, false, 0, 0},
    {22, HID_KEY_E, true,  false, 0, 0},
};

static void buttons_init(void) {
    for (size_t i = 0; i < count_of(buttons); i++) {
        gpio_init(buttons[i].pin);
        gpio_set_dir(buttons[i].pin, GPIO_IN);
        gpio_pull_up(buttons[i].pin);
    }
}

static bool button_is_down(uint pin) {
    return !gpio_get(pin);
}

static bool wait_for_hid_ready(uint32_t timeout_ms) {
    uint32_t start_ms = to_ms_since_boot(get_absolute_time());

    while (!tud_hid_ready()) {
        tud_task();
        sleep_ms(1);

        uint32_t now_ms = to_ms_since_boot(get_absolute_time());
        if ((now_ms - start_ms) >= timeout_ms) {
            return false;
        }
    }

    return true;
}

static void send_key(uint8_t keycode, bool pressed) {
    uint8_t keycode_arr[6] = {0};

    if (pressed) {
        keycode_arr[0] = keycode;
    }

    tud_hid_keyboard_report(REPORT_ID_KEYBOARD, 0, keycode_arr);
}

static void write_key_to_serial(uint8_t keycode) {
    if (!tud_cdc_connected()) {
        return;
    }

    char key_char = '?';
    if (keycode >= HID_KEY_A && keycode <= HID_KEY_Z) {
        key_char = (char) ('A' + keycode - HID_KEY_A);
    }

    char message[] = "Key A\r\n";
    message[4] = key_char;

    tud_cdc_write(message, sizeof(message) - 1);
    tud_cdc_write_flush();
}

static void tap_key(uint8_t keycode) {
    if (!wait_for_hid_ready(20)) {
        return;
    }

    send_key(keycode, true);
    sleep_ms(5);

    if (!wait_for_hid_ready(20)) {
        return;
    }

    send_key(0, false);
    write_key_to_serial(keycode);
}

static bool button_should_tap(button_t *button, uint32_t now_ms) {
    bool is_down = button_is_down(button->pin);

    if (is_down && !button->was_down && (now_ms - button->last_edge_ms) > DEBOUNCE_MS) {
        button->was_down = true;
        button->last_edge_ms = now_ms;
        button->last_turbo_ms = now_ms;
        return true;
    }

    if (!is_down && button->was_down && (now_ms - button->last_edge_ms) > DEBOUNCE_MS) {
        button->was_down = false;
        button->last_edge_ms = now_ms;
        return false;
    }

    if (is_down && button->was_down && button->turbo &&
        (now_ms - button->last_turbo_ms) >= TURBO_INTERVAL_MS) {
        button->last_turbo_ms = now_ms;
        return true;
    }

    return false;
}

int main(void) {
    board_init();
    tud_init(BOARD_TUD_RHPORT);

    if (board_init_after_tusb) {
        board_init_after_tusb();
    }

    buttons_init();

    while (true) {
        tud_task();

        uint32_t now_ms = to_ms_since_boot(get_absolute_time());
        for (size_t i = 0; i < count_of(buttons); i++) {
            if (button_should_tap(&buttons[i], now_ms)) {
                tap_key(buttons[i].keycode);
            }
        }
    }

    return 0;
}

uint16_t tud_hid_get_report_cb(uint8_t instance,
                               uint8_t report_id,
                               hid_report_type_t report_type,
                               uint8_t *buffer,
                               uint16_t reqlen) {
    (void) instance;
    (void) report_id;
    (void) report_type;
    (void) buffer;
    (void) reqlen;

    return 0;
}

void tud_hid_set_report_cb(uint8_t instance,
                           uint8_t report_id,
                           hid_report_type_t report_type,
                           uint8_t const *buffer,
                           uint16_t bufsize) {
    (void) instance;
    (void) report_id;
    (void) report_type;
    (void) buffer;
    (void) bufsize;
}
