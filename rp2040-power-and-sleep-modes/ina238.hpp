#ifndef INA238_HPP
#define INA238_HPP

#include <cstdint>

#include "hardware/i2c.h"

struct Ina238Sample {
    float shunt_voltage_v;
    float bus_voltage_v;
    float current_a;
    float power_w;
};

class Ina238 {
public:
    static constexpr uint8_t kDefaultAddress = 0x40;
    static constexpr uint16_t kExpectedManufacturerId = 0x5449;
    static constexpr uint16_t kExpectedDeviceId = 0x238;

    Ina238(i2c_inst_t* i2c, uint8_t address = kDefaultAddress);

    bool begin(float shunt_resistance_ohm, float max_expected_current_a, bool low_range = false);

    bool readManufacturerId(uint16_t* out) const;
    bool readDeviceId(uint16_t* out) const;
    bool readShuntVoltage(float* out_v) const;
    bool readBusVoltage(float* out_v) const;
    bool readCurrent(float* out_a) const;
    bool readPower(float* out_w) const;
    bool readSample(Ina238Sample* out) const;

    uint8_t address() const { return address_; }
    float current_lsb() const { return current_lsb_a_; }

private:
    bool writeReg16(uint8_t reg, uint16_t value) const;
    bool readReg16(uint8_t reg, uint16_t* out) const;
    bool readReg24(uint8_t reg, uint32_t* out) const;

    i2c_inst_t* i2c_;
    uint8_t address_;
    bool low_range_;
    float current_lsb_a_;
};

#endif
