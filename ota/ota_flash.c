#include "ota_metadata.h"
#include "ota_flash_layout.h"

ota_slot_t get_active_slot(void)
{
    ota_metadata_t m;
    ota_metadata_read(&m);
    return (ota_slot_t)m.active_slot;
}

ota_slot_t get_inactive_slot(void)
{
    return get_active_slot() == OTA_SLOT_A ? OTA_SLOT_B : OTA_SLOT_A;
}

uint32_t get_slot_offset(ota_slot_t slot)
{
    return slot == OTA_SLOT_A ? OTA_SLOT_A_OFFSET : OTA_SLOT_B_OFFSET;
}

uint32_t get_slot_address(ota_slot_t slot)
{
    return slot == OTA_SLOT_A ? OTA_SLOT_A_ADDR : OTA_SLOT_B_ADDR;
}

uint32_t get_slot_size(ota_slot_t slot)
{
    (void)slot;
    return OTA_SLOT_SIZE;
}