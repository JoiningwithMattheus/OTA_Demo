#ifndef MAX17048_HPP
#define MAX17048_HPP

#include <cstdint>

#include "hardware/i2c.h"

class Max17048 {
public:
    static constexpr uint8_t kDefaultAddress = 0x36;

    Max17048(i2c_inst_t* i2c, uint8_t address = kDefaultAddress);

    bool begin() const;
    bool quickStart() const;
    bool readVersion(uint16_t* out) const;
    bool readVCell(float* out_v) const;
    bool readSoc(float* out_percent) const;
    bool readCrate(float* out_percent_per_hour) const;

private:
    bool writeReg16(uint8_t reg, uint16_t value) const;
    bool readReg16(uint8_t reg, uint16_t* out) const;

    i2c_inst_t* i2c_;
    uint8_t address_;
};

#endif
