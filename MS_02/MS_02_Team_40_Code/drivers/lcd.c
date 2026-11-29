#include "lcd.h"
#include "pico/stdlib.h"

#define LCD_I2C_TIMEOUT_US 3000u

static i2c_inst_t *lcd_bus = NULL;
static uint8_t lcd_address;
static bool backlight_on = true;
static bool lcd_ready = false;

static bool write_expander(uint8_t value)
{
    return lcd_bus != NULL &&
        i2c_write_timeout_us(lcd_bus, lcd_address, &value, 1,
                             false, LCD_I2C_TIMEOUT_US) == 1;
}

static uint8_t encode_nibble(uint8_t nibble, bool data)
{
    uint8_t value = 0;
    if (nibble & 0x01) value |= LCD_D4_MASK;
    if (nibble & 0x02) value |= LCD_D5_MASK;
    if (nibble & 0x04) value |= LCD_D6_MASK;
    if (nibble & 0x08) value |= LCD_D7_MASK;
    if (data) value |= LCD_RS_MASK;
    if (backlight_on) value |= LCD_BACKLIGHT_MASK;
    return value; /* RW remains LOW. */
}

static bool send_nibble(uint8_t nibble, bool data)
{
    uint8_t value = encode_nibble(nibble, data);
    const uint8_t pulse[] = {value, value | LCD_ENABLE_MASK, value};
    for (unsigned i = 0; i < 3; ++i) {
        if (!write_expander(pulse[i])) return false;
        sleep_us(1);
    }
    return true;
}

static bool send_byte(uint8_t value, bool data)
{
    if (!send_nibble(value >> 4, data) ||
        !send_nibble(value & 0x0F, data)) return false;
    sleep_us(50);
    return true;
}

bool LCD_Init(i2c_inst_t *bus, uint8_t address)
{
    lcd_ready = false;
    if (bus == NULL || address < 0x08 || address > 0x77) return false;
    lcd_bus = bus;
    lcd_address = address;
    backlight_on = true;

    sleep_ms(50);
    if (!write_expander(encode_nibble(0, false))) return false;
    if (!send_nibble(0x03, false)) return false;
    sleep_ms(5);

    const uint8_t startup[] = {0x03, 0x03, 0x02};
    for (unsigned i = 0; i < 3; ++i) {
        if (!send_nibble(startup[i], false)) return false;
        sleep_us(150);
    }

    /* 4-bit/two-line, display off, clear, increment, display on. */
    const uint8_t commands[] = {0x28, 0x08, 0x01, 0x06, 0x0C};
    for (unsigned i = 0; i < sizeof(commands); ++i) {
        if (!send_byte(commands[i], false)) return false;
        if (commands[i] == 0x01) sleep_ms(2);
    }
    lcd_ready = true;
    return true;
}

bool LCD_Clear(void)
{
    if (!lcd_ready) return false;
    lcd_ready = send_byte(0x01, false);
    if (lcd_ready) sleep_ms(2);
    return lcd_ready;
}

bool LCD_SetCursor(uint row, uint column)
{
    if (!lcd_ready || row >= LCD_ROWS || column >= LCD_COLUMNS)
        return false;
    uint8_t offset = row == 0 ? 0x00 : 0x40;
    lcd_ready = send_byte(0x80 | (offset + column), false);
    return lcd_ready;
}

bool LCD_WriteText(const char *text)
{
    if (!lcd_ready || text == NULL) return false;
    for (; *text != '\0'; ++text) {
        if (!send_byte((uint8_t)*text, true)) {
            lcd_ready = false;
            return false;
        }
    }
    return true;
}

bool LCD_WriteLine(uint row, const char *text)
{
    if (text == NULL || !LCD_SetCursor(row, 0)) return false;
    bool ended = false;
    for (unsigned column = 0; column < LCD_COLUMNS; ++column) {
        char character = ' ';
        if (!ended && *text != '\0') character = *text++;
        else ended = true;
        if (!send_byte((uint8_t)character, true)) {
            lcd_ready = false;
            return false;
        }
    }
    return true;
}

bool LCD_Backlight(bool enabled)
{
    if (!lcd_ready) return false;
    backlight_on = enabled;
    lcd_ready = write_expander(encode_nibble(0, false));
    return lcd_ready;
}
