#include "ina238.hpp"

#include <cmath>

namespace {
constexpr uint8_t kRegConfig = 0x00;
constexpr uint8_t kRegAdcConfig = 0x01;
constexpr uint8_t kRegShuntCal = 0x02;
constexpr uint8_t kRegVShunt = 0x04;
constexpr uint8_t kRegVBus = 0x05;
constexpr uint8_t kRegCurrent = 0x07;
constexpr uint8_t kRegPower = 0x08;
constexpr uint8_t kRegManufacturerId = 0x3E;
constexpr uint8_t kRegDeviceId = 0x3F;

constexpr float kShuntCalScale = 819200000.0f;
constexpr float kBusVoltageLsbV = 0.003125f;
constexpr float kShuntVoltageLsbWideV = 5.0e-6f;
constexpr float kShuntVoltageLsbNarrowV = 1.25e-6f;
}  // namespace

Ina238::Ina238(i2c_inst_t* i2c, uint8_t address)
    : i2c_(i2c), address_(address), low_range_(false), current_lsb_a_(0.0f) {}

bool Ina238::begin(float shunt_resistance_ohm, float max_expected_current_a, bool low_range) {
    if (shunt_resistance_ohm <= 0.0f || max_expected_current_a <= 0.0f) {
        return false;
    }

    low_range_ = low_range;
    current_lsb_a_ = max_expected_current_a / 32768.0f;

    uint16_t config = low_range_ ? static_cast<uint16_t>(1u << 4) : 0u;
    if (!writeReg16(kRegConfig, config)) {
        return false;
    }

    // MODE=continuous shunt+bus+temp, conversion time=1.052 ms, AVG=16
    if (!writeReg16(kRegAdcConfig, 0xFB6A)) {
        return false;
    }

    float shunt_cal = kShuntCalScale * current_lsb_a_ * shunt_resistance_ohm;
    if (low_range_) {
        shunt_cal *= 4.0f;
    }

    uint32_t shunt_cal_u32 = static_cast<uint32_t>(std::lround(shunt_cal));
    if (shunt_cal_u32 == 0u) {
        shunt_cal_u32 = 1u;
    }
    if (shunt_cal_u32 > 0x7FFFu) {
        shunt_cal_u32 = 0x7FFFu;
    }

    return writeReg16(kRegShuntCal, static_cast<uint16_t>(shunt_cal_u32));
}

bool Ina238::readManufacturerId(uint16_t* out) const {
    return readReg16(kRegManufacturerId, out);
}

bool Ina238::readDeviceId(uint16_t* out) const {
    return readReg16(kRegDeviceId, out);
}

bool Ina238::readShuntVoltage(float* out_v) const {
    uint16_t raw = 0;
    if (!readReg16(kRegVShunt, &raw)) {
        return false;
    }
    int16_t signed_raw = static_cast<int16_t>(raw);
    const float lsb = low_range_ ? kShuntVoltageLsbNarrowV : kShuntVoltageLsbWideV;
    *out_v = static_cast<float>(signed_raw) * lsb;
    return true;
}

bool Ina238::readBusVoltage(float* out_v) const {
    uint16_t raw = 0;
    if (!readReg16(kRegVBus, &raw)) {
        return false;
    }
    *out_v = static_cast<float>(raw) * kBusVoltageLsbV;
    return true;
}

bool Ina238::readCurrent(float* out_a) const {
    uint16_t raw = 0;
    if (!readReg16(kRegCurrent, &raw)) {
        return false;
    }
    int16_t signed_raw = static_cast<int16_t>(raw);
    *out_a = static_cast<float>(signed_raw) * current_lsb_a_;
    return true;
}

bool Ina238::readPower(float* out_w) const {
    uint32_t raw = 0;
    if (!readReg24(kRegPower, &raw)) {
        return false;
    }
    *out_w = 0.2f * current_lsb_a_ * static_cast<float>(raw);
    return true;
}

bool Ina238::readSample(Ina238Sample* out) const {
    return readShuntVoltage(&out->shunt_voltage_v) && readBusVoltage(&out->bus_voltage_v) &&
           readCurrent(&out->current_a) && readPower(&out->power_w);
}

bool Ina238::writeReg16(uint8_t reg, uint16_t value) const {
    uint8_t buffer[3] = {reg, static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value & 0xFFu)};
    return i2c_write_blocking(i2c_, address_, buffer, 3, false) == 3;
}

bool Ina238::readReg16(uint8_t reg, uint16_t* out) const {
    if (i2c_write_blocking(i2c_, address_, &reg, 1, true) != 1) {
        return false;
    }
    uint8_t buffer[2] = {0};
    if (i2c_read_blocking(i2c_, address_, buffer, 2, false) != 2) {
        return false;
    }
    *out = static_cast<uint16_t>(buffer[0] << 8) | buffer[1];
    return true;
}

bool Ina238::readReg24(uint8_t reg, uint32_t* out) const {
    if (i2c_write_blocking(i2c_, address_, &reg, 1, true) != 1) {
        return false;
    }
    uint8_t buffer[3] = {0};
    if (i2c_read_blocking(i2c_, address_, buffer, 3, false) != 3) {
        return false;
    }
    *out = (static_cast<uint32_t>(buffer[0]) << 16) | (static_cast<uint32_t>(buffer[1]) << 8) |
           static_cast<uint32_t>(buffer[2]);
    return true;
}
