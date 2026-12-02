#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "pico/stdlib.h"
#include "hardware/structs/scb.h"

#include "ota_flash_layout.h"
#include "ota_metadata.h"
#include "boot_metadata.h"

typedef void (*entry_fn_t)(void);

static const char *slot_name(ota_slot_t slot)
{
    if (slot == OTA_SLOT_A)
    {
        return "A";
    }

    if (slot == OTA_SLOT_B)
    {
        return "B";
    }

    return "NONE";
}

static uint32_t get_slot_address(ota_slot_t slot)
{
    if (slot == OTA_SLOT_A)
    {
        return OTA_SLOT_A_ADDR;
    }

    if (slot == OTA_SLOT_B)
    {
        return OTA_SLOT_B_ADDR;
    }

    return 0;
}
static bool slot_image_basic_valid(ota_slot_t slot, uint32_t image_size)
{
    uint32_t base;

    if (slot == OTA_SLOT_A)
    {
        base = OTA_SLOT_A_ADDR;
    }
    else if (slot == OTA_SLOT_B)
    {
        base = OTA_SLOT_B_ADDR;
    }
    else
    {
        return false;
    }

    const uint32_t *vectors = (const uint32_t *)base;

    uint32_t initial_sp = vectors[0];
    uint32_t reset_handler = vectors[1];
    uint32_t reset_handler_address = reset_handler & ~1u;

    if (image_size == 0 || image_size > OTA_SLOT_SIZE)
    {
        return false;
    }

    if (initial_sp < 0x20000000u || initial_sp > 0x20042000u)
    {
        return false;
    }

    if (reset_handler_address < base ||
        reset_handler_address >= base + image_size)
    {
        return false;
    }

    return true;
}

static void jump_to_slot(ota_slot_t slot)
{
    uint32_t app_base = get_slot_address(slot);

    const uint32_t *vectors = (const uint32_t *)app_base;

    uint32_t initial_sp = vectors[0];
    uint32_t reset_handler = vectors[1];

    printf("[SSBL] Booting Slot %s\n", slot_name(slot));

    sleep_ms(50);

    /*
     * Point the Cortex-M vector table at the selected application.
     *
     * After this line, exceptions and interrupts use the application's
     * vector table, instead of the bootloader vector table.
     */
    scb_hw->vtor = app_base;

    // Ensure the VTOR write completes before branching.
    __asm volatile("dsb");
    __asm volatile("isb");

    /*
     * Set the Main Stack Pointer to the application's initial stack value.
     * Then call its reset handler.
     *
     * reset_handler includes bit 0 = 1, which indicates Thumb mode;
     * that is correct and must remain set for the branch.
     */
    __asm volatile("msr msp, %0" ::"r"(initial_sp) :);

    ((entry_fn_t)reset_handler)();

    // The reset handler must never return.
    while (true)
    {
        tight_loop_contents();
    }
}
int main(void)
{
    stdio_init_all();

    // Mainly helpful for USB serial messages during development.
    sleep_ms(1500);

    printf("\n[SSBL] Starting\n");

    ota_metadata_t metadata;

    if (!ota_metadata_read(&metadata))
    {
        printf("[SSBL] Metadata invalid; creating default metadata\n");

        ota_metadata_default(&metadata);
        metadata.image_size = OTA_SLOT_SIZE;

        if (!ota_metadata_write(&metadata))
        {
            printf("[SSBL] Metadata initialization failed\n");
        }
    }

    ota_slot_t selected_slot;
    boot_select_slot(&metadata, &selected_slot);

    if (metadata.pending_slot != OTA_SLOT_NONE)
    {
        printf("[SSBL] Pending update: Slot %s\n",
               slot_name((ota_slot_t)metadata.pending_slot));

        selected_slot = (ota_slot_t)metadata.pending_slot;

        metadata.boot_attempts++;

        if (metadata.boot_attempts > OTA_MAX_BOOT_ATTEMPTS)
        {
            printf("[SSBL] Pending slot failed; rolling back\n");

            metadata.pending_slot = OTA_SLOT_NONE;
            metadata.boot_attempts = 0;
            metadata.image_size = OTA_SLOT_SIZE;
            selected_slot = (ota_slot_t)metadata.active_slot;

            ota_metadata_write(&metadata);
        }
        else
        {
            ota_metadata_write(&metadata);
        }
    }
    else
    {
        selected_slot = (ota_slot_t)metadata.active_slot;
    }

    printf("[SSBL] Selected Slot: %s\n", slot_name(selected_slot));
    printf("[SSBL] Image size: %lu bytes\n",
           (unsigned long)metadata.image_size);

    if (!slot_image_basic_valid(selected_slot, metadata.image_size))
    {
        printf("[SSBL] Selected slot is invalid; cannot boot\n");

        while (true)
        {
            sleep_ms(1000);
        }
    }

    printf("[SSBL] Slot image validation PASS\n");

    jump_to_slot(selected_slot);
}