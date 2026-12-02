# USB HID Button Keyboard Logbook Answer

## Aim

The aim of this task is to make a Raspberry Pi Pico appear to the computer as a USB keyboard. The device name is changed in the USB descriptors, then GPIO buttons are used to send keyboard letters to the computer. The final version supports multiple buttons and an optional turbo mode.

Reference source used for the descriptor structure:

https://github.com/raspberrypi/pico-examples/blob/master/usb/device/dev_hid_composite/usb_descriptors.c

## Step 1: USB Descriptor

USB descriptors tell the computer what the Pico is. When the Pico is plugged in, the host computer asks for descriptors before it loads a driver. The important descriptor types in this project are:

- Device descriptor: basic USB identity, vendor ID, product ID, and string indexes.
- Configuration descriptor: tells the host which USB interfaces exist.
- HID report descriptor: tells the host this device can send keyboard reports.
- String descriptors: human-readable names such as manufacturer and product.

In the Raspberry Pi Pico TinyUSB example, the string descriptor section contains the manufacturer and product name. The current upstream example uses:

```c
"TinyUSB",
"TinyUSB Device",
```

In this project, I changed them to:

```c
"Pico Student",
"Button Keyboard",
```

This means the computer should show the device as a custom USB device instead of the default TinyUSB name.

The relevant code is in `usb_descriptors.c`:

```c
char const *string_desc_arr[] = {
    (const char[]) {0x09, 0x04},
    "Pico Student",
    "Button Keyboard",
    NULL,
    "Debug Serial",
};
```

The first entry, `{0x09, 0x04}`, means English language support. The second entry is the manufacturer string. The third entry is the product string. `NULL` means the serial number is generated from the Pico board's unique USB serial.

## Step 2: Press Button, Get Letter A

The basic idea is:

1. Configure a GPIO pin as an input.
2. Enable the internal pull-up resistor.
3. Connect a button between the GPIO pin and GND.
4. When the button is pressed, the GPIO reads LOW.
5. The code inverts the reading, so pressed becomes `true`.
6. The Pico sends a HID keyboard report for the letter A.
7. The Pico sends a release report so the computer knows the key was released.

Button wiring for GPIO 18:

```text
Pico GP18 ---- button ---- GND
```

On a Raspberry Pi Pico, GP18 is physical pin 24. Do not connect the button directly between 3V3 and GND, because that creates a short circuit when pressed.

The basic single-button logic is:

```c
#define BUTTON_PIN 18
#define DEBOUNCE_MS 10

static uint32_t last_press_time = 0;
static bool button_pressed = false;

void button_init() {
    gpio_init(BUTTON_PIN);
    gpio_set_dir(BUTTON_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_PIN);
}

bool button_read() {
    bool current = !gpio_get(BUTTON_PIN);
    uint32_t now = to_ms_since_boot(get_absolute_time());

    if (current && !button_pressed && (now - last_press_time) > DEBOUNCE_MS) {
        last_press_time = now;
        button_pressed = true;
        return true;
    }

    if (!current) {
        button_pressed = false;
    }

    return false;
}
```

The `gpio_pull_up()` call keeps the pin HIGH when the button is not pressed. When the button is pressed, it connects the pin to GND, so the pin reads LOW. That is why the code uses `!gpio_get()`.

The key sending function is:

```c
static void send_key(uint8_t keycode, bool pressed) {
    uint8_t keycode_arr[6] = {0};

    if (pressed) {
        keycode_arr[0] = keycode;
    }

    tud_hid_keyboard_report(REPORT_ID_KEYBOARD, 0, keycode_arr);
}
```

This does not send a character directly. It sends a USB keyboard report. For example, `HID_KEY_A` means the keyboard A key is currently pressed. Sending `0` afterward means no key is pressed.

## Step 3: Multiple Buttons, Multiple Letters

For multiple buttons, each button needs:

- A GPIO pin.
- A keyboard keycode.
- Its own debounce state.
- Optional turbo setting.

The final code uses a `struct` so the program can handle several buttons in a loop instead of copying the same code many times:

```c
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
```

Button mapping:

```text
GP18 -> A
GP19 -> B
GP20 -> C
GP21 -> D
GP22 -> E
```

The first four buttons send one key press per physical press. The GP22 button has turbo mode enabled.

## Step 4: Optional Turbo Mode

Normal mode sends one key tap when the button is pressed.

Turbo mode repeatedly sends the key while the button is held down. In this project, the turbo interval is:

```c
#define TURBO_INTERVAL_MS 80
```

This means the key repeats about every 80 ms while the turbo button is held.

The turbo check is:

```c
if (is_down && button->was_down && button->turbo &&
    (now_ms - button->last_turbo_ms) >= TURBO_INTERVAL_MS) {
    button->last_turbo_ms = now_ms;
    return true;
}
```

This avoids using a long blocking delay. The USB task can still run regularly, which is important because TinyUSB needs `tud_task()` to be called often.

## Final `main.c`

```c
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
```

## Final `usb_descriptors.h`

```c
#ifndef USB_DESCRIPTORS_H_
#define USB_DESCRIPTORS_H_

enum {
    REPORT_ID_KEYBOARD = 1,
    REPORT_ID_COUNT
};

#endif
```

## Important `usb_descriptors.c` Sections

This section declares the device as a USB HID keyboard:

```c
uint8_t const desc_hid_report[] = {
    TUD_HID_REPORT_DESC_KEYBOARD(HID_REPORT_ID(REPORT_ID_KEYBOARD))
};
```

This section creates a composite USB device with CDC serial and HID keyboard:

```c
enum {
    ITF_NUM_CDC,
    ITF_NUM_CDC_DATA,
    ITF_NUM_HID,
    ITF_NUM_TOTAL
};

#define CONFIG_TOTAL_LEN (TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + TUD_HID_DESC_LEN)
#define EPNUM_CDC_NOTIF 0x81
#define EPNUM_CDC_OUT 0x02
#define EPNUM_CDC_IN 0x82
#define EPNUM_HID 0x83
```

This is the custom string descriptor section:

```c
char const *string_desc_arr[] = {
    (const char[]) {0x09, 0x04},
    "Pico Student",
    "Button Keyboard",
    NULL,
    "Debug Serial",
};
```

## Important `tusb_config.h` Settings

```c
#define CFG_TUD_HID 1
#define CFG_TUD_CDC 1
#define CFG_TUD_MSC 0
#define CFG_TUD_MIDI 0
#define CFG_TUD_VENDOR 0
```

`CFG_TUD_HID 1` enables keyboard HID support. `CFG_TUD_CDC 1` enables the debug serial COM port. The keyboard works as HID; the COM port is only for debug messages such as `Key A`.

## Testing

Build command:

```powershell
cmake -S . -B build-mingw -G "MinGW Makefiles"
cmake --build build-mingw
```

Output file:

```text
build-mingw/usb_button_keyboard.uf2
```

Test steps:

1. Hold the Pico BOOTSEL button and plug it into USB.
2. Copy `usb_button_keyboard.uf2` to the Pico drive.
3. Open Notepad or another text editor.
4. Press the physical buttons.
5. The computer should receive A, B, C, D, or E depending on the button.
6. Holding the GP22 button should repeatedly send E because turbo mode is enabled.

## Screenshot Proof

Insert screenshot here later:

```text
[Screenshot of custom USB device name]
[Screenshot of Notepad receiving A/B/C/D/E]
[Screenshot of serial monitor showing Key A, Key B, etc.]
```

## Conclusion

The Pico was configured as a USB HID keyboard using TinyUSB. The USB descriptor was changed so the device has a custom manufacturer and product name. GPIO buttons were read using internal pull-up resistors, debounced in software, and mapped to keyboard HID keycodes. The final program supports multiple buttons and turbo mode for repeated key output.
