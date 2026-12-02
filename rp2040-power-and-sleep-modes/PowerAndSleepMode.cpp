#include <stdio.h>
#include <string.h>

#include "hardware/i2c.h"
#include "hardware/uart.h"
#include "pico/stdlib.h"
#if PICO_CYW43_SUPPORTED
#include "pico/cyw43_arch.h"
#endif

#define I2C_PORT i2c0
#define I2C_SDA 4
#define I2C_SCL 5

#define UART_ID uart1
#define UART_BAUD_RATE 115200
#define UART_TX_PIN 8
#define UART_RX_PIN 9

#define OBSERVER_I2C_ADDR 0x17
#define OBSERVER_I2C_TIMEOUT_US 1000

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

constexpr uint kLoadLedPins[] = {12, 13, 14, 15};
constexpr float kInaShuntOhm = 0.1f;
constexpr float kInaMaxCurrentA = 1.0f;
constexpr float kInaCurrentLsbA = kInaMaxCurrentA / 32768.0f;
constexpr float kMax17048VCellLsbV = 78.125e-6f;

static int write_observer_line(const char *line)
{
    return i2c_write_timeout_us(I2C_PORT,
                                OBSERVER_I2C_ADDR,
                                reinterpret_cast<const uint8_t *>(line),
                                strlen(line),
                                false,
                                OBSERVER_I2C_TIMEOUT_US);
}

static void log_line(const char *line)
{
    printf("%s", line);
    uart_puts(UART_ID, line);
    write_observer_line(line);
}

static void init_uart_logger()
{
    uart_init(UART_ID, UART_BAUD_RATE);
    gpio_set_function(UART_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(UART_RX_PIN, GPIO_FUNC_UART);
}

static void init_i2c_bus()
{
    i2c_init(I2C_PORT, 100 * 1000);
    gpio_set_function(I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA);
    gpio_pull_up(I2C_SCL);
}

static bool read_reg16_checked(uint8_t address, uint8_t reg, uint16_t *out)
{
    uint8_t data[2] = {0, 0};
    int write_result = i2c_write_timeout_us(I2C_PORT, address, &reg, 1, true, 3000);
    if (write_result != 1)
    {
        *out = 0;
        return false;
    }

    int read_result = i2c_read_timeout_us(I2C_PORT, address, data, 2, false, 3000);
    if (read_result != 2)
    {
        *out = 0;
        return false;
    }

    *out = (static_cast<uint16_t>(data[0]) << 8) | data[1];
    return true;
}

static void log_i2c_scan()
{
    char line[128];
    bool found = false;

    log_line("I2C scan, expected MAX17048=0x36 and INA238=0x45:");
    for (uint8_t address = 0x08; address <= 0x77; ++address)
    {
        uint8_t dummy = 0;
        int result = i2c_read_timeout_us(I2C_PORT, address, &dummy, 1, false, 3000);
        if (result >= 0)
        {
            snprintf(line, sizeof(line), " 0x%02X", address);
            log_line(line);
            found = true;
        }
    }
    log_line(found ? "\r\n" : " none\r\n");
}

static void log_sensor_probe()
{
    char line[160];
    uint16_t value = 0;

    bool max_version_ok = read_reg16_checked(MAX17048_ADDR, MAX17048_REG_VERSION, &value);
    snprintf(line, sizeof(line), "MAX17048 version probe: ok=%s raw=0x%04X\r\n", max_version_ok ? "yes" : "no", value);
    log_line(line);

    bool max_vcell_ok = read_reg16_checked(MAX17048_ADDR, MAX17048_REG_VCELL, &value);
    snprintf(line, sizeof(line), "MAX17048 VCELL probe: ok=%s raw=0x%04X\r\n", max_vcell_ok ? "yes" : "no", value);
    log_line(line);

    bool ina_man_ok = read_reg16_checked(INA238_ADDR, INA238_REG_MANUFACTURER_ID, &value);
    snprintf(line, sizeof(line), "INA238 manufacturer probe: ok=%s raw=0x%04X\r\n", ina_man_ok ? "yes" : "no", value);
    log_line(line);

    bool ina_dev_ok = read_reg16_checked(INA238_ADDR, INA238_REG_DEVICE_ID, &value);
    snprintf(line, sizeof(line), "INA238 device probe: ok=%s raw=0x%04X\r\n", ina_dev_ok ? "yes" : "no", value);
    log_line(line);
}

static void init_load_leds()
{
    for (uint pin : kLoadLedPins)
    {
        gpio_init(pin);
        gpio_set_dir(pin, GPIO_OUT);
        gpio_put(pin, 0);
    }
}

static void led_off()
{
    for (uint pin : kLoadLedPins)
    {
        gpio_put(pin, 0);
    }
}

static bool init_status_led()
{
#if PICO_CYW43_SUPPORTED
    if (cyw43_arch_init() == 0)
    {
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 0);
        return true;
    }
#endif
    return false;
}

static void set_status_led(bool on, bool use_onboard_led)
{
#if PICO_CYW43_SUPPORTED
    if (use_onboard_led)
    {
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, on ? 1 : 0);
    }
#else
    (void)on;
    (void)use_onboard_led;
#endif
}

static void ina238_write_reg16(uint8_t reg, uint16_t value)
{
    uint8_t buffer[3] = {reg, static_cast<uint8_t>((value >> 8) & 0xFF), static_cast<uint8_t>(value & 0xFF)};
    i2c_write_blocking(I2C_PORT, INA238_ADDR, buffer, 3, false);
}

static uint16_t ina238_read_reg16(uint8_t reg)
{
    uint8_t data[2] = {0, 0};
    i2c_write_blocking(I2C_PORT, INA238_ADDR, &reg, 1, true);
    i2c_read_blocking(I2C_PORT, INA238_ADDR, data, 2, false);
    return (static_cast<uint16_t>(data[0]) << 8) | data[1];
}

static uint16_t max17048_read_reg16(uint8_t reg)
{
    uint8_t data[2] = {0, 0};
    i2c_write_blocking(I2C_PORT, MAX17048_ADDR, &reg, 1, true);
    i2c_read_blocking(I2C_PORT, MAX17048_ADDR, data, 2, false);
    return (static_cast<uint16_t>(data[0]) << 8) | data[1];
}

static void ina238_init()
{
    ina238_write_reg16(INA238_REG_CONFIG, 0x0010);

    uint16_t cal = static_cast<uint16_t>(819200000.0f * kInaCurrentLsbA * kInaShuntOhm) * 4;
    if (cal == 0)
    {
        cal = 1;
    }

    ina238_write_reg16(INA238_REG_ADC_CONFIG, 0xFB6A);
    ina238_write_reg16(INA238_REG_SHUNT_CAL, cal);
    sleep_ms(10);

    char line[96];
    snprintf(line, sizeof(line), "INA238 init: addr=0x%02X cal=%u\r\n", INA238_ADDR, cal);
    log_line(line);
}

static float ina238_read_voltage()
{
    int16_t raw = static_cast<int16_t>(ina238_read_reg16(INA238_REG_VBUS));
    return static_cast<float>(raw) * 3.125e-3f;
}

static float ina238_read_current()
{
    int16_t raw = static_cast<int16_t>(ina238_read_reg16(INA238_REG_CURRENT));
    return static_cast<float>(raw) * kInaCurrentLsbA;
}

static float max17048_read_voltage()
{
    uint16_t raw = max17048_read_reg16(MAX17048_REG_VCELL);
    return static_cast<float>(raw) * kMax17048VCellLsbV;
}

static void read_measurement()
{
    char line[96];

    float voltage = ina238_read_voltage();
    float current = ina238_read_current();
    float power = voltage * current;
    float batt_voltage = max17048_read_voltage();

    snprintf(line, sizeof(line), "Voltage: %.3f V\r\n", voltage);
    log_line(line);
    snprintf(line, sizeof(line), "Current: %.1f mA\r\n", current * 1000.0f);
    log_line(line);
    snprintf(line, sizeof(line), "Power:   %.1f mW\r\n", power * 1000.0f);
    log_line(line);
    snprintf(line, sizeof(line), "Battery: %.3f V\r\n", batt_voltage);
    log_line(line);
}

int main()
{
    stdio_init_all();

    init_uart_logger();
    init_i2c_bus();

    sleep_ms(2000);
    ina238_init();

    bool using_onboard_led = init_status_led();
    init_load_leds();
    sleep_ms(2000);

    log_line("\r\nPowerAndSleepMode sender started\r\n");
    log_line("I2C0: SDA=GP4, SCL=GP5, 100 kHz\r\n");
    log_line("UART1 mirror: TX=GP8, RX=GP9, 115200 baud\r\n");
    log_line("Load LEDs: GP12, GP13, GP14, GP15\r\n");
    log_line("Observer wiring: shield D/SDA -> observer GP4, C/SCL -> observer GP5, G -> GND\r\n");
    log_line("Observer address: I2C slave 0x17 on shield C/D lines\r\n");
    log_i2c_scan();
    log_sensor_probe();

    int observer_result = write_observer_line("OBSERVER_DIRECT_TEST\r\n");
    char observer_line[96];
    snprintf(observer_line,
             sizeof(observer_line),
             "Observer direct write result=%d expected=%u\r\n",
             observer_result,
             static_cast<unsigned>(strlen("OBSERVER_DIRECT_TEST\r\n")));
    printf("%s", observer_line);
    uart_puts(UART_ID, observer_line);

    bool led_state = false;

    while (true)
    {
        led_state = !led_state;
        set_status_led(led_state, using_onboard_led);

        log_line("\r\nReading power measurements... All LEDs off\r\n");
        led_off();
        sleep_ms(1000);
        read_measurement();

        for (uint i = 0; i < count_of(kLoadLedPins); ++i)
        {
            gpio_put(kLoadLedPins[i], 1);
            sleep_ms(1000);

            char line[32];
            snprintf(line, sizeof(line), "\r\nLED %u ON\r\n", i + 1);
            log_line(line);
            read_measurement();
        }
    }
}
