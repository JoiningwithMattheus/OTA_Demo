#pragma once

#include <stdint.h>

#define OTA_FLASH_BASE_ADDR        0x10000000u
#define OTA_FLASH_SIZE_BYTES       (2u * 1024u * 1024u)

#define OTA_BOOTLOADER_OFFSET      0x00000000u
#define OTA_BOOTLOADER_SIZE        0x00020000u  /* 128 KB */

#define OTA_METADATA_PRIMARY_OFF   0x00020000u
#define OTA_METADATA_BACKUP_OFF    0x00021000u
#define OTA_METADATA_SECTOR_SIZE   0x00001000u  /* 4 KB */

#define OTA_SLOT_A_OFFSET          0x00022000u
#define OTA_SLOT_SIZE              0x000EF000u  /* 956 KB */
#define OTA_SLOT_B_OFFSET          (OTA_SLOT_A_OFFSET + OTA_SLOT_SIZE)

#define OTA_SLOT_A_ADDR            (OTA_FLASH_BASE_ADDR + OTA_SLOT_A_OFFSET)
#define OTA_SLOT_B_ADDR            (OTA_FLASH_BASE_ADDR + OTA_SLOT_B_OFFSET)

typedef enum {
    OTA_SLOT_A = 0,
    OTA_SLOT_B = 1,
    OTA_SLOT_NONE = 0xffffffffu
} ota_slot_t;