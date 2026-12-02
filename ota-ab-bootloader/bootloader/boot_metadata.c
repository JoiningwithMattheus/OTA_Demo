#include "ota_metadata.h"

bool boot_select_slot(
    const ota_metadata_t *metadata,
    ota_slot_t *selected)
{
    if (metadata->pending_slot != OTA_SLOT_NONE)
    {
        *selected = (ota_slot_t)metadata->pending_slot;
        return true;
    }

    *selected = (ota_slot_t)metadata->active_slot;
    return true;
}