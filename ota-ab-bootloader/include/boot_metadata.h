#ifndef BOOT_METADATA_H
#define BOOT_METADATA_H

#include <stdbool.h>
#include "ota_metadata.h"

bool boot_select_slot(
    const ota_metadata_t *metadata,
    ota_slot_t *selected);

#endif