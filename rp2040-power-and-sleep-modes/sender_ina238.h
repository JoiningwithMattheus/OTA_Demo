#ifndef SENDER_INA238_H
#define SENDER_INA238_H

#include <stdbool.h>
#include <stdint.h>

#define INA238_ADDR 0x45
#define R_SHUNT 0.1f
#define I_MAX 1.0f
#define CURRENT_LSB (I_MAX / 32768.0f)

void ina238_init(void);
bool ina238_read_sample(float *voltage_v, float *current_a, float *power_w);
float ina238_read_voltage(void);
float ina238_read_current(void);
float ina238_read_power(void);

#endif
