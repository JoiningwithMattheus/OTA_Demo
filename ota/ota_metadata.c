#include "ota_metadata.h"
#include "hardware/flash.h"
#include "pico/flash.h"
#include <string.h>

static uint32_t simple_checksum(const ota_metadata_t *m)
{
    const uint32_t *words = (const uint32_t *)m;
    uint32_t sum = 0;
    for (unsigned i = 0; i < (sizeof(*m) / 4u) - 1u; ++i)
    {
        sum ^= words[i];
    }
    return sum;
}

void ota_metadata_default(ota_metadata_t *m)
{
    memset(m, 0, sizeof(*m));
    m->magic = OTA_METADATA_MAGIC;
    m->format = OTA_METADATA_FORMAT;
    m->active_slot = OTA_SLOT_A;
    m->pending_slot = OTA_SLOT_NONE;
    m->previous_slot = OTA_SLOT_NONE;
    m->state = OTA_IMAGE_CONFIRMED;
    m->checksum = simple_checksum(m);
}