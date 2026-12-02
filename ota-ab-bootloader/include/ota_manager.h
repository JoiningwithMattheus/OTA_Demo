#ifndef OTA_MANAGER_H
#define OTA_MANAGER_H

#include <stdbool.h>

void ota_confirm_running_image(void);

bool ota_update_if_available(void);

#endif