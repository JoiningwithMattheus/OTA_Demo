#include "sender_max17048.h"

#include <stdbool.h>
#include <stdint.h>

#include "hardware/i2c.h"

#define I2C_TIMEOUT_US 5000

static bool read_reg16(uint8_t reg, uint16_t *value)
{
    uint8_t data[2] = {0, 0};

    if (i2c_write_timeout_us(i2c0, MAX17048_ADDR, &reg, 1, true, I2C_TIMEOUT_US) != 1)
    {
        return false;
    }

    if (i2c_read_timeout_us(i2c0, MAX17048_ADDR, data, 2, false, I2C_TIMEOUT_US) != 2)
    {
        return false;
    }

    *value = ((uint16_t)data[0] << 8) | data[1];
    return true;
}

bool max17048_read_voltage_checked(float *voltage_v)
{
    uint16_t raw_voltage = 0;
    if (!read_reg16(0x02, &raw_voltage))
    {
        *voltage_v = 0.0f;
        return false;
    }

    *voltage_v = raw_voltage * MAX17048_VCELL;
    return true;
}

bool max17048_read_soc_checked(float *soc_percent)
{
    uint16_t raw_soc = 0;
    if (!read_reg16(0x04, &raw_soc))
    {
        *soc_percent = 0.0f;
        return false;
    }

    *soc_percent = raw_soc * MAX17048_SOC;
    return true;
}

float max17048_read_voltage(void)
{
    float voltage = 0.0f;
    max17048_read_voltage_checked(&voltage);
    return voltage;
}

float max17048_read_soc(void)
{
    float soc = 0.0f;
    max17048_read_soc_checked(&soc);
    return soc;
}
