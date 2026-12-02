#include "ota_metadata.h"

#include <string.h>

#include "ota_flash_layout.h"

#include "hardware/flash.h"
#include "pico/flash.h"
#include "pico/stdlib.h"

static uint32_t simple_checksum(const ota_metadata_t *m)
{
    const uint32_t *words = (const uint32_t *)m;

    uint32_t sum = 0;

    for (unsigned i = 0;
         i < (sizeof(ota_metadata_t) / sizeof(uint32_t)) - 1u;
         ++i)
    {
        sum ^= words[i];
    }

    return sum;
}

static bool metadata_valid(const ota_metadata_t *m)
{
    if (m->magic != OTA_METADATA_MAGIC)
    {
        return false;
    }

    if (m->format != OTA_METADATA_FORMAT)
    {
        return false;
    }

    if (m->active_slot != OTA_SLOT_A &&
        m->active_slot != OTA_SLOT_B)
    {
        return false;
    }

    if (m->pending_slot != OTA_SLOT_A &&
        m->pending_slot != OTA_SLOT_B &&
        m->pending_slot != OTA_SLOT_NONE)
    {
        return false;
    }

    if (m->previous_slot != OTA_SLOT_A &&
        m->previous_slot != OTA_SLOT_B &&
        m->previous_slot != OTA_SLOT_NONE)
    {
        return false;
    }

    if (simple_checksum(m) != m->checksum)
    {
        return false;
    }

    return true;
}

void ota_metadata_default(ota_metadata_t *m)
{
    memset(m, 0, sizeof(*m));

    m->magic = OTA_METADATA_MAGIC;
    m->format = OTA_METADATA_FORMAT;

    m->sequence = 0;

    m->active_slot = OTA_SLOT_A;
    m->pending_slot = OTA_SLOT_NONE;
    m->previous_slot = OTA_SLOT_NONE;

    m->target_version = 0;
    m->image_size = OTA_SLOT_SIZE;
    m->boot_attempts = 0;

    m->state = OTA_IMAGE_CONFIRMED;

    m->checksum = simple_checksum(m);
}

bool ota_metadata_read(ota_metadata_t *out)
{
    const ota_metadata_t *primary =
        (const ota_metadata_t *)(OTA_FLASH_BASE_ADDR +
                                 OTA_METADATA_PRIMARY_OFF);

    const ota_metadata_t *backup =
        (const ota_metadata_t *)(OTA_FLASH_BASE_ADDR +
                                 OTA_METADATA_BACKUP_OFF);

    bool primary_valid = metadata_valid(primary);
    bool backup_valid = metadata_valid(backup);

    if (!primary_valid && !backup_valid)
    {
        ota_metadata_default(out);
        return false;
    }

    if (primary_valid && backup_valid)
    {
        if (primary->sequence >= backup->sequence)
        {
            *out = *primary;
        }
        else
        {
            *out = *backup;
        }

        return true;
    }

    if (primary_valid)
    {
        *out = *primary;
        return true;
    }

    *out = *backup;
    return true;
}

typedef struct
{
    uint32_t offset;
    const uint8_t *data;
    size_t size;
} metadata_write_params_t;

static void flash_program_page(void *param)
{
    metadata_write_params_t *p =
        (metadata_write_params_t *)param;

    flash_range_program(
        p->offset,
        p->data,
        p->size);
}

static void flash_erase_sector(void *param)
{
    uint32_t offset = *(uint32_t *)param;

    flash_range_erase(
        offset,
        OTA_METADATA_SECTOR_SIZE);
}

static bool write_metadata_copy(
    uint32_t offset,
    const ota_metadata_t *metadata)
{
    uint8_t page[FLASH_PAGE_SIZE];

    memset(page, 0xFF, sizeof(page));
    memcpy(page, metadata, sizeof(*metadata));

    uint32_t erase_offset = offset;

    int rc = flash_safe_execute(
        flash_erase_sector,
        &erase_offset,
        UINT32_MAX);

    if (rc != PICO_OK)
    {
        return false;
    }

    metadata_write_params_t params = {
        .offset = offset,
        .data = page,
        .size = FLASH_PAGE_SIZE};

    rc = flash_safe_execute(
        flash_program_page,
        &params,
        UINT32_MAX);

    return rc == PICO_OK;
}

bool ota_metadata_write(const ota_metadata_t *metadata)
{
    ota_metadata_t copy = *metadata;

    ota_metadata_t current;

    if (ota_metadata_read(&current))
    {
        copy.sequence = current.sequence + 1;
    }
    else
    {
        copy.sequence = 1;
    }

    copy.checksum = simple_checksum(&copy);

    bool primary_ok =
        write_metadata_copy(
            OTA_METADATA_PRIMARY_OFF,
            &copy);

    bool backup_ok =
        write_metadata_copy(
            OTA_METADATA_BACKUP_OFF,
            &copy);

    return primary_ok && backup_ok;
}