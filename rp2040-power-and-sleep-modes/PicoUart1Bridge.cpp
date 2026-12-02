#include <stdio.h>

#include "hardware/i2c.h"
#include "pico/stdlib.h"

#define I2C_PORT i2c0
#define I2C_SDA 4
#define I2C_SCL 5
#define I2C_BAUD_RATE 100000

#define INA238_ADDR 0x45
#define INA238_REG_CONFIG 0x00
#define INA238_REG_ADC_CONFIG 0x01
#define INA238_REG_SHUNT_CAL 0x02
#define INA238_REG_VBUS 0x05
#define INA238_REG_CURRENT 0x07
#define INA238_REG_MANUFACTURER_ID 0x3E
#define INA238_REG_DEVICE_ID 0x3F

#define MAX17048_ADDR 0x36
#define MAX17048_REG_VCELL 0x02
#define MAX17048_REG_VERSION 0x08

constexpr float kInaShuntOhm = 0.1f;
constexpr float kInaMaxCurrentA = 1.0f;
constexpr float kInaCurrentLsbA = kInaMaxCurrentA / 32768.0f;
constexpr float kMax17048VCellLsbV = 78.125e-6f;
constexpr uint kI2cTimeoutUs = 5000;

static void init_i2c_bus()
{
    i2c_init(I2C_PORT, I2C_BAUD_RATE);
    gpio_set_function(I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA);
    gpio_pull_up(I2C_SCL);
    sleep_ms(50);
}

static void log_line_levels()
{
    gpio_set_function(I2C_SDA, GPIO_FUNC_SIO);
    gpio_set_function(I2C_SCL, GPIO_FUNC_SIO);
    gpio_set_dir(I2C_SDA, GPIO_IN);
    gpio_set_dir(I2C_SCL, GPIO_IN);

    gpio_disable_pulls(I2C_SDA);
    gpio_disable_pulls(I2C_SCL);
    sleep_ms(5);
    int sda_float = gpio_get(I2C_SDA);
    int scl_float = gpio_get(I2C_SCL);

    gpio_pull_down(I2C_SDA);
    gpio_pull_down(I2C_SCL);
    sleep_ms(5);
    int sda_pd = gpio_get(I2C_SDA);
    int scl_pd = gpio_get(I2C_SCL);

    gpio_pull_up(I2C_SDA);
    gpio_pull_up(I2C_SCL);
    sleep_ms(5);
    int sda_pu = gpio_get(I2C_SDA);
    int scl_pu = gpio_get(I2C_SCL);

    printf("GP4/GP5 line levels: float=%d%d pulldown=%d%d pullup=%d%d\r\n",
           sda_float,
           scl_float,
           sda_pd,
           scl_pd,
           sda_pu,
           scl_pu);

    init_i2c_bus();
}

static bool read_reg16_debug(uint8_t address, uint8_t reg, uint16_t *out, const char *label)
{
    uint8_t data[2] = {0, 0};
    int write_result = i2c_write_timeout_us(I2C_PORT, address, &reg, 1, true, kI2cTimeoutUs);
    int read_result = -999;

    if (write_result == 1)
    {
        read_result = i2c_read_timeout_us(I2C_PORT, address, data, 2, false, kI2cTimeoutUs);
    }

    if (write_result == 1 && read_result == 2)
    {
        *out = (static_cast<uint16_t>(data[0]) << 8) | data[1];
        printf("%s: ok=yes write=%d read=%d raw=0x%04X\r\n", label, write_result, read_result, *out);
        return true;
    }

    *out = 0;
    printf("%s: ok=no write=%d read=%d raw=0x0000\r\n", label, write_result, read_result);
    return false;
}

static bool read_reg16(uint8_t address, uint8_t reg, uint16_t *out)
{
    uint8_t data[2] = {0, 0};

    if (i2c_write_timeout_us(I2C_PORT, address, &reg, 1, true, kI2cTimeoutUs) != 1)
    {
        *out = 0;
        return false;
    }

    if (i2c_read_timeout_us(I2C_PORT, address, data, 2, false, kI2cTimeoutUs) != 2)
    {
        *out = 0;
        return false;
    }

    *out = (static_cast<uint16_t>(data[0]) << 8) | data[1];
    return true;
}

static bool write_reg16(uint8_t address, uint8_t reg, uint16_t value)
{
    uint8_t buffer[3] = {reg, static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value & 0xFF)};
    return i2c_write_timeout_us(I2C_PORT, address, buffer, 3, false, kI2cTimeoutUs) == 3;
}

static void log_sensor_probe()
{
    uint16_t value = 0;
    read_reg16_debug(MAX17048_ADDR, MAX17048_REG_VERSION, &value, "MAX17048 version probe");
    read_reg16_debug(MAX17048_ADDR, MAX17048_REG_VCELL, &value, "MAX17048 VCELL probe");
    read_reg16_debug(INA238_ADDR, INA238_REG_MANUFACTURER_ID, &value, "INA238 manufacturer probe");
    read_reg16_debug(INA238_ADDR, INA238_REG_DEVICE_ID, &value, "INA238 device probe");
}

static void ina238_init()
{
    bool ok = true;
    ok = write_reg16(INA238_ADDR, INA238_REG_CONFIG, 0x0010) && ok;

    uint16_t cal = static_cast<uint16_t>(819200000.0f * kInaCurrentLsbA * kInaShuntOhm) * 4;
    if (cal == 0)
    {
        cal = 1;
    }

    ok = write_reg16(INA238_ADDR, INA238_REG_ADC_CONFIG, 0xFB6A) && ok;
    ok = write_reg16(INA238_ADDR, INA238_REG_SHUNT_CAL, cal) && ok;
    sleep_ms(10);

    printf("INA238 init: addr=0x%02X cal=%u writes=%s\r\n", INA238_ADDR, cal, ok ? "ok" : "fail");
}

static bool read_ina238_sample(float *voltage_v, float *current_a, float *power_w)
{
    uint16_t voltage_raw = 0;
    uint16_t current_raw = 0;

    if (!read_reg16(INA238_ADDR, INA238_REG_VBUS, &voltage_raw) ||
        !read_reg16(INA238_ADDR, INA238_REG_CURRENT, &current_raw))
    {
        *voltage_v = 0.0f;
        *current_a = 0.0f;
        *power_w = 0.0f;
        return false;
    }

    *voltage_v = static_cast<float>(voltage_raw) * 3.125e-3f;
    *current_a = static_cast<float>(static_cast<int16_t>(current_raw)) * kInaCurrentLsbA;
    *power_w = (*voltage_v) * (*current_a);
    return true;
}

static bool read_max17048_voltage(float *voltage_v)
{
    uint16_t raw = 0;
    if (!read_reg16(MAX17048_ADDR, MAX17048_REG_VCELL, &raw))
    {
        *voltage_v = 0.0f;
        return false;
    }

    *voltage_v = static_cast<float>(raw) * kMax17048VCellLsbV;
    return true;
}

static void read_measurement()
{
    float voltage = 0.0f;
    float current = 0.0f;
    float power = 0.0f;
    float battery = 0.0f;

    if (read_ina238_sample(&voltage, &current, &power))
    {
        printf("Voltage: %.3f V\r\n", voltage);
        printf("Current: %.1f mA\r\n", current * 1000.0f);
        printf("Power:   %.1f mW\r\n", power * 1000.0f);
    }
    else
    {
        printf("INA238 read failed\r\n");
    }

    if (read_max17048_voltage(&battery))
    {
        printf("Battery: %.3f V\r\n", battery);
    }
    else
    {
        printf("MAX17048 read failed\r\n");
    }
}

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    printf("\r\nPico EXT observer fixed-bus debug\r\n");
    printf("Bus: i2c0 GP4 SDA physical pin 6, GP5 SCL physical pin 7\r\n");
    printf("Required wiring: shield +=3V3 OUT, G=GND, D=SDA/GP4, C=SCL/GP5\r\n\r\n");

    init_i2c_bus();
    log_line_levels();
    log_sensor_probe();
    ina238_init();

    while (true)
    {
        printf("\r\nObserver reading power measurements...\r\n");
        read_measurement();
        sleep_ms(1000);
    }
}
