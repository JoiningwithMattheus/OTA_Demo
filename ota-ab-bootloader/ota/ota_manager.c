#include "ota_manager.h"

#include <stdio.h>

#include "hardware/watchdog.h"
#include "pico/stdlib.h"

#include "ota_config.h"
#include "ota_metadata.h"
#include "ota_network.h"
#include "ota_flash_layout.h"
#include "version.h"

void ota_confirm_running_image(void)
{
    ota_metadata_t metadata;

    if (!ota_metadata_read(&metadata))
    {
        ota_metadata_default(&metadata);
        metadata.image_size = OTA_SLOT_SIZE;
    }

    ota_slot_t running_slot;

    if (metadata.pending_slot != OTA_SLOT_NONE)
    {
        running_slot =
            (ota_slot_t)metadata.pending_slot;
    }
    else
    {
        running_slot =
            (ota_slot_t)metadata.active_slot;
    }

    metadata.active_slot = running_slot;
    metadata.pending_slot = OTA_SLOT_NONE;
    metadata.previous_slot = OTA_SLOT_NONE;
    metadata.boot_attempts = 0;
    metadata.state = OTA_IMAGE_CONFIRMED;

    if (!ota_metadata_write(&metadata))
    {
        printf("[OTA] Failed to confirm firmware\n");
        return;
    }

    printf(
        "[OTA] Firmware confirmed as Slot %s\n",
        running_slot == OTA_SLOT_A ? "A" : "B");
}

bool ota_update_if_available(void)
{
    ota_metadata_t metadata;

    if (!ota_metadata_read(&metadata))
    {
        ota_metadata_default(&metadata);
        metadata.image_size = OTA_SLOT_SIZE;

        if (!ota_metadata_write(&metadata))
        {
            printf("[OTA] Cannot initialize metadata\n");
            return false;
        }
    }

    if (metadata.pending_slot != OTA_SLOT_NONE)
    {
        printf("[OTA] Update already pending\n");
        return false;
    }

    if (FW_VERSION_NUMBER >= OTA_UPDATE_VERSION)
    {
        printf(
            "[OTA] Firmware %s is already current\n",
            FW_VERSION_STRING);

        return false;
    }

    ota_slot_t current_slot =
        (ota_slot_t)metadata.active_slot;

    ota_slot_t target_slot =
        current_slot == OTA_SLOT_A
            ? OTA_SLOT_B
            : OTA_SLOT_A;

    printf(
        "[OTA] Update available: %s -> %s\n",
        FW_VERSION_STRING,
        OTA_UPDATE_VERSION_STRING);

    printf(
        "[OTA] Active Slot: %s\n",
        current_slot == OTA_SLOT_A ? "A" : "B");

    printf(
        "[OTA] Target Slot: %s\n",
        target_slot == OTA_SLOT_A ? "A" : "B");

    uint32_t image_size = 0;

    if (!ota_network_download_to_slot(
            target_slot,
            &image_size))
    {
        printf("[OTA] Download/update failed\n");
        return false;
    }

    metadata.previous_slot = current_slot;
    metadata.pending_slot = target_slot;
    metadata.target_version = OTA_UPDATE_VERSION;
    metadata.image_size = image_size;
    metadata.boot_attempts = 0;
    metadata.state = OTA_IMAGE_ACTIVE;

    if (!ota_metadata_write(&metadata))
    {
        printf(
            "[OTA] Failed to commit pending update\n");
        return false;
    }

    printf(
        "[OTA] Slot %s marked PENDING\n",
        target_slot == OTA_SLOT_A ? "A" : "B");

    printf("[OTA] Rebooting into SSBL...\n");

    sleep_ms(500);

    watchdog_reboot(0, 0, 100);

    while (true)
    {
        tight_loop_contents();
    }
}