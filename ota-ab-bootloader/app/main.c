#include <stdio.h>

#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/watchdog.h"

#include "wifi_config.h"
#include "version.h"

#include "ota_manager.h"
#include "self_test.h"

#include "cyw43.h"

int main(void)
{
    stdio_init_all();

    sleep_ms(2000);

    printf("\n");
    printf("[APP] Firmware: %s\n", FW_VERSION_STRING);

    if (!app_self_test())
    {
        printf(
            "[APP] Self-test failed. Rebooting without confirmation.\n");

        sleep_ms(500);

        watchdog_reboot(0, 0, 100);

        while (true)
        {
            tight_loop_contents();
        }
    }

    ota_confirm_running_image();

    if (cyw43_arch_init() != 0)
    {
        printf("[WIFI] CYW43 initialization failed\n");
    }
    else
    {
        printf("[WIFI] CYW43 initialized\n");

        cyw43_arch_enable_sta_mode();

        printf(
            "[WIFI] Initial link status: %d\n",
            cyw43_wifi_link_status(
                &cyw43_state,
                CYW43_ITF_STA));

        printf("[WIFI] Connecting to: %s\n", WIFI_SSID);

        int result =
            cyw43_arch_wifi_connect_timeout_ms(
                WIFI_SSID,
                WIFI_PASSWORD,
                CYW43_AUTH_WPA2_AES_PSK,
                30000);

        if (result == 0)
        {
            printf("[WIFI] Connected!\n");
            ota_update_if_available();
        }
        else
        {
            printf("[WIFI] Connection failed: %d\n", result);
        }
    }

    while (true)
    {
        printf(
            "[APP] Running firmware %s\n",
            FW_VERSION_STRING);

        sleep_ms(2000);
    }
}