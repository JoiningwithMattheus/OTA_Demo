#include "max17048.hpp"

namespace {
constexpr uint8_t kRegVCell = 0x02;
constexpr uint8_t kRegSoc = 0x04;
constexpr uint8_t kRegMode = 0x06;
constexpr uint8_t kRegVersion = 0x08;
constexpr uint8_t kRegCrate = 0x16;

constexpr float kVCellLsbV = 78.125e-6f;
constexpr float kSocLsbPercent = 1.0f / 256.0f;
constexpr float kCrateLsbPercentPerHour = 0.208f;
}  // namespace

Max17048::Max17048(i2c_inst_t* i2c, uint8_t address) : i2c_(i2c), address_(address) {}

bool Max17048::begin() const {
    uint16_t version = 0;
    return readVersion(&version) && version != 0x0000;
}

bool Max17048::quickStart() const {
    // Datasheet MODE register quick-start command bit.
    return writeReg16(kRegMode, 0x4000);
}

bool Max17048::readVersion(uint16_t* out) const {
    return readReg16(kRegVersion, out);
}

bool Max17048::readVCell(float* out_v) const {
    uint16_t raw = 0;
    if (!readReg16(kRegVCell, &raw)) {
        return false;
    }
    *out_v = static_cast<float>(raw) * kVCellLsbV;
    return true;
}

bool Max17048::readSoc(float* out_percent) const {
    uint16_t raw = 0;
    if (!readReg16(kRegSoc, &raw)) {
        return false;
    }
    *out_percent = static_cast<float>(raw) * kSocLsbPercent;
    return true;
}

bool Max17048::readCrate(float* out_percent_per_hour) const {
    uint16_t raw = 0;
    if (!readReg16(kRegCrate, &raw)) {
        return false;
    }
    int16_t signed_raw = static_cast<int16_t>(raw);
    *out_percent_per_hour = static_cast<float>(signed_raw) * kCrateLsbPercentPerHour;
    return true;
}

bool Max17048::writeReg16(uint8_t reg, uint16_t value) const {
    uint8_t buffer[3] = {reg, static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value & 0xFFu)};
    return i2c_write_blocking(i2c_, address_, buffer, 3, false) == 3;
}

bool Max17048::readReg16(uint8_t reg, uint16_t* out) const {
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
