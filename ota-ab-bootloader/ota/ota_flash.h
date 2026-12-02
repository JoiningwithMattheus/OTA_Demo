#ifndef OTA_FLASH_H
#define OTA_FLASH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ota_flash_layout.h"

bool ota_flash_erase_slot(ota_slot_t slot);

bool ota_flash_write_page(
    ota_slot_t slot,
    uint32_t offset,
    const uint8_t *data);

#endif