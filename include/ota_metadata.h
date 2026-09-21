#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "ota_flash_layout.h"

#define OTA_METADATA_MAGIC 0x4f544131u /* "OTA1" */
#define OTA_METADATA_FORMAT 1u
#define OTA_MAX_BOOT_ATTEMPTS 1u

typedef enum
{
    OTA_IMAGE_EMPTY = 0,
    OTA_IMAGE_ACTIVE,
    OTA_IMAGE_DOWNLOADING,
    OTA_IMAGE_READY,
    OTA_IMAGE_PENDING_BOOT,
    OTA_IMAGE_CONFIRMED,
    OTA_IMAGE_INVALID
} ota_image_state_t;

typedef struct
{
    uint32_t magic;
    uint32_t format;
    uint32_t sequence;
    uint32_t active_slot;
    uint32_t pending_slot;
    uint32_t previous_slot;
    uint32_t target_version;
    uint32_t image_size;
    uint32_t boot_attempts;
    uint32_t state;
    uint32_t checksum;
} ota_metadata_t;

bool ota_metadata_read(ota_metadata_t *out);
bool ota_metadata_write(const ota_metadata_t *metadata);
void ota_metadata_default(ota_metadata_t *metadata);