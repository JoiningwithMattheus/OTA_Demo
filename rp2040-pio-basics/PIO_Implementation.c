// main.c
#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/clocks.h"
#include "shift_out.pio.h"

#define DATA_PIN 2
#define CLOCK_PIN 3
#define LATCH_PIN 4

void pio_shift_write(PIO pio, uint sm, uint8_t val)
{
    pio_sm_put_blocking(pio, sm, ((uint32_t)val) << 24);
}

int main()
{
    stdio_init_all();

    PIO pio = pio0;
    int sm = 0;

    uint offset = pio_add_program(pio, &shift_out_program);

    pio_sm_config c = shift_out_program_get_default_config(offset);

    sm_config_set_out_pins(&c, DATA_PIN, 1);

    sm_config_set_set_pins(&c, CLOCK_PIN, 2);

    sm_config_set_out_shift(&c, true, false, 32);

    float clkdiv = 32.0f; 
    sm_config_set_clkdiv(&c, clkdiv);

    pio_gpio_init(pio, DATA_PIN);
    pio_gpio_init(pio, CLOCK_PIN);
    pio_gpio_init(pio, LATCH_PIN);

    pio_sm_set_consecutive_pindirs(pio, sm, DATA_PIN, 1, true);
    pio_sm_set_consecutive_pindirs(pio, sm, CLOCK_PIN, 2, true);

    pio_sm_init(pio, sm, offset, &c);
    pio_sm_set_enabled(pio, sm, true);

    while (true)
    {
        pio_shift_write(pio, sm, 0x00);
        sleep_ms(200);

        for (int p = 0; p < 8; ++p)
        {
            uint8_t v = (uint8_t)(1u << p);
            pio_shift_write(pio, sm, v);
            sleep_ms(300);
        }
    }
    return 0;
}
