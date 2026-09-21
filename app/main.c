#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"

#include "version.h"
#include "ota_metadata.h"
#include <stdio.h>

static void blink_version_pattern(void)
{
    for (int i = 0; i < FW_DEMO_BLINK_COUNT; ++i)
    {
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 1);
        sleep_ms(120);
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 0);
        sleep_ms(120);
    }
    sleep_ms(800);
}

int main()
{
    stdio_init_all();

    if (cyw43_arch_init())
    {
        printf("CYW43 initialization failed\n");
        return 1;
    }

    cyw43_arch_enable_sta_mode();

    const char *ssid = "TP-Link_0F2A";
    const char *password = "33303321";

    printf("Connecting to Wi-Fi...\n");

    int result = cyw43_arch_wifi_connect_timeout_ms(
        ssid,
        password,
        CYW43_AUTH_WPA2_AES_PSK,
        30000);

    if (result != 0)
    {
        printf("Wi-Fi connection failed: %d\n", result);
        cyw43_arch_deinit();
        return 1;
    }

    printf("Wi-Fi connected!\n");

    while (true)
    {
        blink_version_pattern();
        printf("Hello!\n");
    }
}