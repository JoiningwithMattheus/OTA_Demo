#include <stdint.h>

#include "hardware/pio.h"
#include "pico/stdlib.h"

#include "dmx.pio.h"

#define DMX_PIN 0

int main(void) {
    stdio_init_all();

    PIO pio = pio0;
    uint sm = 0;
    uint offset = pio_add_program(pio, &dmx_program);

    dmx_program_init(pio, sm, offset, DMX_PIN);

    uint8_t frame[] = {
        0x00,
        255,
        128,
        32,
        0,
    };

    while (true) {
        dmx_send_frame(pio, sm, frame, sizeof(frame));

        sleep_ms(25);
    }
}
