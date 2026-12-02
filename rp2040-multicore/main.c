#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/irq.h"

#define MESSAGE_MAX_LENGTH 64

const uint LED1 = 15;
const uint LED2 = 14;

static char received_message[MESSAGE_MAX_LENGTH];
static size_t received_length = 0;

static void send_string_to_core1(const char *message) {
    while (true) {
        uint8_t next_char = (uint8_t)*message++;

        multicore_fifo_push_blocking(next_char);
        if (next_char == '\0') {
            return;
        }
    }
}

static void print_and_send_message(char *message, size_t *message_length) {
    if (*message_length == 0) {
        return;
    }

    message[*message_length] = '\0';
    printf("Send: %s\n", message);
    send_string_to_core1(message);
    *message_length = 0;
}

void core1_irq_handler(void) {
    while (multicore_fifo_rvalid()) {
        char next_char = (char)multicore_fifo_pop_blocking();

        if (next_char == '\0') {
            received_message[received_length] = '\0';
            printf("Received: %s\n", received_message);
            received_length = 0;
        } else if (received_length < MESSAGE_MAX_LENGTH - 1) {
            received_message[received_length++] = next_char;
        }
    }

    multicore_fifo_clear_irq();
}

void core1_entry(void) {
    multicore_fifo_clear_irq();
    irq_set_exclusive_handler(SIO_IRQ_PROC1, core1_irq_handler);
    irq_set_enabled(SIO_IRQ_PROC1, true);

    while (true) {
        gpio_put(LED2, true);
        sleep_ms(100);
        gpio_put(LED2, false);
        sleep_ms(100);
    }
}


int main(void) {
    stdio_init_all();

    gpio_init(LED1);
    gpio_set_dir(LED1, GPIO_OUT);
    gpio_init(LED2);
    gpio_set_dir(LED2, GPIO_OUT);

    multicore_launch_core1(core1_entry);

    char message[MESSAGE_MAX_LENGTH];
    size_t message_length = 0;
    bool led1_state = false;
    uint64_t next_led1_toggle_us = time_us_64() + 1000000u;

    printf("Type a message and press Enter.\n");

    while (true) {
        if (time_us_64() >= next_led1_toggle_us) {
            led1_state = !led1_state;
            gpio_put(LED1, led1_state);
            next_led1_toggle_us = time_us_64() + 1000000u;
        }

        int input = stdio_getchar_timeout_us(0);
        if (input == '\n') {
            print_and_send_message(message, &message_length);
        } else if (input != '\r' && input != PICO_ERROR_TIMEOUT) {
            message[message_length++] = (char)input;

            if (message_length == MESSAGE_MAX_LENGTH - 1) {
                print_and_send_message(message, &message_length);
            }
        }

        sleep_ms(1);
    }
}
