#include "pico/stdlib.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "hardware/i2c.h"
#include "hardware/pwm.h"
#include "sender_ina238.h"
#include "sender_logger.h"
#include "sender_max17048.h"

#define LED_PIN 12
#define LED_PIN2 13
#define LED_PIN3 14
#define LED_PIN4 15

#define MAX17048_ADDR 0x36
#define MAX17048_REG_VCELL 0x02
#define MAX17048_REG_VERSION 0x08
#define INA238_REG_MANUFACTURER_ID 0x3E
#define INA238_REG_DEVICE_ID 0x3F

static const uint LEDS[] = {LED_PIN, LED_PIN2, LED_PIN3, LED_PIN4};

static bool read_reg16_checked(uint8_t address, uint8_t reg, uint16_t *out)
{
    uint8_t data[2] = {0, 0};

    if (i2c_write_timeout_us(i2c0, address, &reg, 1, true, 3000) != 1)
    {
        *out = 0;
        return false;
    }

    if (i2c_read_timeout_us(i2c0, address, data, 2, false, 3000) != 2)
    {
        *out = 0;
        return false;
    }

    *out = ((uint16_t)data[0] << 8) | data[1];
    return true;
}

static void log_i2c_scan(void)
{
    char line[32];
    bool found = false;

    sender_log("I2C scan, expected MAX17048=0x36 and INA238=0x45:");
    for (uint8_t address = 0x08; address <= 0x77; address++)
    {
        uint8_t dummy = 0;
        int result = i2c_read_timeout_us(i2c0, address, &dummy, 1, false, 3000);
        if (result >= 0)
        {
            snprintf(line, sizeof(line), " 0x%02X", address);
            sender_log(line);
            found = true;
        }
    }
    sender_log(found ? "\r\n" : " none\r\n");
}

static void log_sensor_probe(void)
{
    char line[128];
    uint16_t value = 0;

    bool max_version_ok = read_reg16_checked(MAX17048_ADDR, MAX17048_REG_VERSION, &value);
    snprintf(line, sizeof(line), "MAX17048 version probe: ok=%s raw=0x%04X\r\n", max_version_ok ? "yes" : "no", value);
    sender_log(line);

    bool max_vcell_ok = read_reg16_checked(MAX17048_ADDR, MAX17048_REG_VCELL, &value);
    snprintf(line, sizeof(line), "MAX17048 VCELL probe: ok=%s raw=0x%04X\r\n", max_vcell_ok ? "yes" : "no", value);
    sender_log(line);

    bool ina_man_ok = read_reg16_checked(INA238_ADDR, INA238_REG_MANUFACTURER_ID, &value);
    snprintf(line, sizeof(line), "INA238 manufacturer probe: ok=%s raw=0x%04X\r\n", ina_man_ok ? "yes" : "no", value);
    sender_log(line);

    bool ina_dev_ok = read_reg16_checked(INA238_ADDR, INA238_REG_DEVICE_ID, &value);
    snprintf(line, sizeof(line), "INA238 device probe: ok=%s raw=0x%04X\r\n", ina_dev_ok ? "yes" : "no", value);
    sender_log(line);
}

static void led_init(void)
{
    for (int i = 0; i < (int)(sizeof(LEDS) / sizeof(LEDS[0])); i++)
    {
        gpio_init(LEDS[i]);
        gpio_set_dir(LEDS[i], GPIO_OUT);
    }
}

static void led_off(void)
{
    for (int i = 0; i < (int)(sizeof(LEDS) / sizeof(LEDS[0])); i++)
    {
        gpio_put(LEDS[i], false);
    }
}

static void read_measurement(void)
{
    char line[96];
    float voltage = 0.0f;
    float current = 0.0f;
    float power = 0.0f;
    float batt_voltage = 0.0f;
    bool batt_ok = max17048_read_voltage_checked(&batt_voltage);

    if (ina238_read_sample(&voltage, &current, &power))
    {
        snprintf(line, sizeof(line), "Voltage: %.3f V\r\n", voltage);
        sender_log(line);
        snprintf(line, sizeof(line), "Current: %.1f mA\r\n", current * 1000.0f);
        sender_log(line);
        snprintf(line, sizeof(line), "Power:   %.1f mW\r\n", power * 1000.0f);
        sender_log(line);
    }
    else
    {
        sender_log("INA238 read failed\r\n");
        log_sensor_probe();
    }

    if (batt_ok)
    {
        snprintf(line, sizeof(line), "MAX17048 VCELL(unverified): %.3f V\r\n", batt_voltage);
        sender_log(line);
    }
    else
    {
        sender_log("MAX17048 read failed\r\n");
    }
}

int main(void)
{
    stdio_init_all();
    sender_logger_init();

    i2c_init(i2c0, 100 * 1000);
    gpio_set_function(4, GPIO_FUNC_I2C);
    gpio_set_function(5, GPIO_FUNC_I2C);
    gpio_pull_up(4);
    gpio_pull_up(5);

    sleep_ms(2000);
    ina238_init();

    led_init();
    sleep_ms(2000);

    int observer_test = sender_observer_send("OBSERVER_I2C_TEST\r\n");
    char startup_line[96];
    snprintf(startup_line,
             sizeof(startup_line),
             "Observer I2C write test to 0x17 result=%d\r\n",
             observer_test);
    sender_local_log(startup_line);

    sender_log("\r\nPowerAndSleepMode sender started from working project code\r\n");
    sender_log("I2C0: SDA=GP4, SCL=GP5, 100 kHz\r\n");
    sender_log("MAX17048 note: VCELL is not a trusted battery value unless the battery source is connected\r\n");
    sender_log("Observer I2C forwarding: disabled for sensor-bus isolation test\r\n");
    sender_log("Observer link: shield D/SDA -> observer GP4, C/SCL -> observer GP5, G -> GND\r\n");
    sender_log("Observer I2C slave address: 0x17\r\n");
    log_i2c_scan();
    log_sensor_probe();

    while (true)
    {
        sender_log("\r\nReading power measurements... All LEDs off\r\n");
        led_off();
        sleep_ms(1000);
        read_measurement();

        for (int i = 0; i < (int)(sizeof(LEDS) / sizeof(LEDS[0])); i++)
        {
            gpio_put(LEDS[i], true);
            sleep_ms(1000);

            char line[32];
            snprintf(line, sizeof(line), "\r\nLED %d ON\r\n", i + 1);
            sender_log(line);
            read_measurement();
        }
    }
}
