#include "sender_ina238.h"

#include <stdbool.h>
#include <stdio.h>

#include "hardware/i2c.h"
#include "pico/stdlib.h"
#include "sender_logger.h"

#define REG_CONFIG 0x00
#define REG_ADC_CONFIG 0x01
#define REG_SHUNT_CAL 0x02
#define REG_VBUS 0x05
#define REG_CURRENT 0x07
#define REG_MANUFACTURER_ID 0x3E
#define REG_DEVICE_ID 0x3F

#define I2C_TIMEOUT_US 5000

static bool write_reg16(uint8_t reg, uint16_t value)
{
    uint8_t buf[3] = {reg, (value >> 8) & 0xFF, value & 0xFF};
    return i2c_write_timeout_us(i2c0, INA238_ADDR, buf, 3, false, I2C_TIMEOUT_US) == 3;
}

static bool read_reg16(uint8_t reg, uint16_t *value)
{
    uint8_t data[2] = {0, 0};

    if (i2c_write_timeout_us(i2c0, INA238_ADDR, &reg, 1, true, I2C_TIMEOUT_US) != 1)
    {
        return false;
    }

    if (i2c_read_timeout_us(i2c0, INA238_ADDR, data, 2, false, I2C_TIMEOUT_US) != 2)
    {
        return false;
    }

    *value = ((uint16_t)data[0] << 8) | data[1];
    return true;
}

void ina238_init(void)
{
    bool ok = true;
    ok = write_reg16(REG_CONFIG, 0x0010) && ok;

    uint16_t cal = (uint16_t)(819200000.0f * CURRENT_LSB * R_SHUNT) * 4;
    if (cal == 0)
    {
        cal = 1;
    }

    ok = write_reg16(REG_ADC_CONFIG, 0xFB6A) && ok;
    ok = write_reg16(REG_SHUNT_CAL, cal) && ok;
    sleep_ms(10);

    uint16_t manufacturer = 0;
    uint16_t device = 0;
    bool manufacturer_ok = read_reg16(REG_MANUFACTURER_ID, &manufacturer);
    bool device_ok = read_reg16(REG_DEVICE_ID, &device);

    char line[96];
    snprintf(line,
             sizeof(line),
             "INA238 init: addr=0x%02X cal=%u writes=%s man=%s/0x%04X dev=%s/0x%04X\r\n",
             INA238_ADDR,
             cal,
             ok ? "ok" : "fail",
             manufacturer_ok ? "ok" : "fail",
             manufacturer,
             device_ok ? "ok" : "fail",
             device);
    sender_log(line);
}

bool ina238_read_sample(float *voltage_v, float *current_a, float *power_w)
{
    uint16_t voltage_raw = 0;
    uint16_t current_raw = 0;

    if (!read_reg16(REG_VBUS, &voltage_raw) || !read_reg16(REG_CURRENT, &current_raw))
    {
        return false;
    }

    *voltage_v = (float)voltage_raw * 3.125e-3f;
    *current_a = (float)((int16_t)current_raw) * CURRENT_LSB;
    *power_w = (*voltage_v) * (*current_a);
    return true;
}

float ina238_read_voltage(void)
{
    uint16_t raw = 0;
    if (!read_reg16(REG_VBUS, &raw))
    {
        return 0.0f;
    }

    return (float)raw * 3.125e-3f;
}

float ina238_read_current(void)
{
    uint16_t raw = 0;
    if (!read_reg16(REG_CURRENT, &raw))
    {
        return 0.0f;
    }

    return (float)((int16_t)raw) * CURRENT_LSB;
}

float ina238_read_power(void)
{
    float voltage = 0.0f;
    float current = 0.0f;
    float power = 0.0f;

    if (!ina238_read_sample(&voltage, &current, &power))
    {
        return 0.0f;
    }

    return power;
}
