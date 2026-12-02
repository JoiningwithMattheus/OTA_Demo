#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/dma.h"
#include "hardware/irq.h"

const char src[] = "This text was copied by DMA!";
char dst[sizeof(src)] = {0};

int dma_chan;
volatile bool dma_done = false;

void dma_handler() {
    // Clear the DMA interrupt request
    dma_hw->ints0 = 1u << dma_chan;

    // Tell main program that DMA is finished
    dma_done = true;
}

int main() {
    stdio_init_all();
    sleep_ms(2000);

    printf("DMA demo starting...\n\n");

    printf("Before DMA transfer:\n");
    printf("src = %s\n", src);
    printf("dst = %s\n\n", dst);

    // Claim an unused DMA channel
    dma_chan = dma_claim_unused_channel(true);

    // Get default DMA configuration
    dma_channel_config c = dma_channel_get_default_config(dma_chan);

    // Transfer 8 bits at a time because we are copying characters
    channel_config_set_transfer_data_size(&c, DMA_SIZE_8);

    // Increase read address after each byte
    channel_config_set_read_increment(&c, true);

    // Increase write address after each byte
    channel_config_set_write_increment(&c, true);

    // Enable DMA interrupt when this channel finishes
    dma_channel_set_irq0_enabled(dma_chan, true);

    // Connect DMA IRQ 0 to our handler function
    irq_set_exclusive_handler(DMA_IRQ_0, dma_handler);
    irq_set_enabled(DMA_IRQ_0, true);

    // Configure and start DMA
    dma_channel_configure(
        dma_chan,
        &c,
        dst,          // WRITE_ADDR: destination
        src,          // READ_ADDR: source
        sizeof(src),  // TRANS_COUNT: number of transfers
        true          // start immediately / trigger DMA
    );

    printf("DMA started. CPU is waiting for interrupt...\n\n");

    // Wait until DMA interrupt handler says transfer is complete
    while (!dma_done) {
        tight_loop_contents();
    }

    printf("DMA interrupt received.\n\n");

    printf("After DMA transfer:\n");
    printf("src = %s\n", src);
    printf("dst = %s\n", dst);

    while (true) {
        sleep_ms(1000);
    }
}