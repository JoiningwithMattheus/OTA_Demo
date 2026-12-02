#include "sender_logger.h"

#include <stdio.h>
#include <string.h>

#include "hardware/i2c.h"
#include "pico/stdlib.h"

#define OBSERVER_I2C_ADDR 0x17
#define ENABLE_OBSERVER_I2C_LINK 0

void sender_logger_init(void)
{
}

void sender_observer_init(void)
{
}

int sender_observer_send(const char *line)
{
#if ENABLE_OBSERVER_I2C_LINK
    return i2c_write_timeout_us(i2c0,
                                OBSERVER_I2C_ADDR,
                                (const uint8_t *)line,
                                (int)strlen(line),
                                false,
                                20000);
#else
    (void)line;
    return 0;
#endif
}

void sender_local_log(const char *line)
{
    printf("%s", line);
}

void sender_log(const char *line)
{
    sender_local_log(line);
    sender_observer_send(line);
}
