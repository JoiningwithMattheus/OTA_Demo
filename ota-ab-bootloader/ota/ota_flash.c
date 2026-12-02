#include "ota_flash.h"

#include <stdint.h>

#include "hardware/flash.h"
#include "pico/flash.h"

static uint32_t slot_offset(ota_slot_t slot)
{
    if (slot == OTA_SLOT_A)
    {
        return OTA_SLOT_A_OFFSET;
    }

    if (slot == OTA_SLOT_B)
    {
        return OTA_SLOT_B_OFFSET;
    }

    return 0xffffffffu;
}

static void erase_callback(void *param)
{
    uint32_t offset = *(uint32_t *)param;

    flash_range_erase(
        offset,
        FLASH_SECTOR_SIZE);
}

typedef struct
{
    uint32_t offset;
    const uint8_t *data;
} program_params_t;

static void program_callback(void *param)
{
    program_params_t *p = (program_params_t *)param;

    flash_range_program(
        p->offset,
        p->data,
        FLASH_PAGE_SIZE);
}

bool ota_flash_erase_slot(ota_slot_t slot)
{
    uint32_t base = slot_offset(slot);

    if (base == 0xffffffffu)
    {
        return false;
    }

    for (uint32_t offset = 0;
         offset < OTA_SLOT_SIZE;
         offset += FLASH_SECTOR_SIZE)
    {
        uint32_t physical_offset = base + offset;

        int rc = flash_safe_execute(
            erase_callback,
            &physical_offset,
            UINT32_MAX);

        if (rc != PICO_OK)
        {
            return false;
        }
    }

    return true;
}

bool ota_flash_write_page(
    ota_slot_t slot,
    uint32_t offset,
    const uint8_t *data)
{
    uint32_t base = slot_offset(slot);

    if (base == 0xffffffffu)
    {
        return false;
    }

    if (offset >= OTA_SLOT_SIZE)
    {
        return false;
    }

    if ((offset % FLASH_PAGE_SIZE) != 0)
    {
        return false;
    }

    if (offset + FLASH_PAGE_SIZE > OTA_SLOT_SIZE)
    {
        return false;
    }

    program_params_t params = {
        .offset = base + offset,
        .data = data};

    int rc = flash_safe_execute(
        program_callback,
        &params,
        UINT32_MAX);

    return rc == PICO_OK;
}