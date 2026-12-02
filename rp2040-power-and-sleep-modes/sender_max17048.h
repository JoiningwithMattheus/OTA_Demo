#ifndef SENDER_MAX17048_H
#define SENDER_MAX17048_H

#include <stdbool.h>

#define MAX17048_ADDR 0x36
#define MAX17048_VCELL 78.125e-6f
#define MAX17048_SOC (1.0f / 256.0f)

bool max17048_read_voltage_checked(float *voltage_v);
bool max17048_read_soc_checked(float *soc_percent);
float max17048_read_voltage(void);
float max17048_read_soc(void);

#endif
