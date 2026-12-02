#ifndef OTA_NETWORK_H
#define OTA_NETWORK_H

#include <stdbool.h>
#include <stdint.h>

#include "ota_flash_layout.h"

bool ota_network_download_to_slot(
    ota_slot_t target_slot,
    uint32_t *image_size);

#endif