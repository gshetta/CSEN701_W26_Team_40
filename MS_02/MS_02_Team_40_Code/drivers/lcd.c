#include "lcd.h"
#include "pico/stdlib.h"

#define LCD_I2C_TIMEOUT_US 3000u

static i2c_inst_t *lcd_bus = NULL;
static uint8_t lcd_address;
static bool backlight_on = true;
static bool lcd_ready = false;

static bool write_expander(uint8_t value)
{
    if (lcd_bus == NULL) {
        return false;
    }

    int result = i2c_write_timeout_us(
        lcd_bus,
        lcd_address,
        &value,
        1,
        false,
        LCD_I2C_TIMEOUT_US
    );

    return result == 1;
}

static uint8_t encode_nibble(uint8_t nibble, bool data)
{
    uint8_t value = 0;

    if (nibble & 0x01) value |= LCD_D4_MASK;
    if (nibble & 0x02) value |= LCD_D5_MASK;
    if (nibble & 0x04) value |= LCD_D6_MASK;
    if (nibble & 0x08) value |= LCD_D7_MASK;

    if (data) {
        value |= LCD_RS_MASK;
    }

    if (backlight_on) {
        value |= LCD_BACKLIGHT_MASK;
    }

    /* RW stays LOW: this driver only writes to the LCD. */
    return value;
}

static bool send_nibble(uint8_t nibble, bool data)
{
    uint8_t value = encode_nibble(nibble, data);

    if (!write_expander(value)) {
        return false;
    }

    sleep_us(1);

    if (!write_expander(value | LCD_ENABLE_MASK)) {
        return false;
    }

    sleep_us(1);

    if (!write_expander(value)) {
        return false;
    }

    sleep_us(1);
    return true;
}

static bool send_byte(uint8_t value, bool data)
{
    if (!send_nibble(value >> 4, data)) {
        return false;
    }

    if (!send_nibble(value & 0x0F, data)) {
        return false;
    }

    sleep_us(50);
    return true;
}

bool LCD_Init(i2c_inst_t *bus, uint8_t address)
{
    lcd_ready = false;

    if (bus == NULL || address < 0x08 || address > 0x77) {
        return false;
    }

    lcd_bus = bus;
    lcd_address = address;
    backlight_on = true;

    /* Allow LCD power-up before instruction initialization. */
    sleep_ms(50);

    if (!write_expander(encode_nibble(0, false))) {
        return false;
    }

    /* HD44780 initialization into 4-bit mode. */
    if (!send_nibble(0x03, false)) return false;
    sleep_ms(5);

    if (!send_nibble(0x03, false)) return false;
    sleep_us(150);

    if (!send_nibble(0x03, false)) return false;
    sleep_us(150);

    if (!send_nibble(0x02, false)) return false;
    sleep_us(150);

    /* 4-bit interface, two lines, 5x8 font. */
    if (!send_byte(0x28, false)) return false;

    /* Display off during setup. */
    if (!send_byte(0x08, false)) return false;

    /* Clear display. */
    if (!send_byte(0x01, false)) return false;
    sleep_ms(2);

    /* Increment cursor, no display shift. */
    if (!send_byte(0x06, false)) return false;

    /* Display on; cursor and blink off. */
    if (!send_byte(0x0C, false)) return false;

    lcd_ready = true;
    return true;
}

bool LCD_Clear(void)
{
    if (!lcd_ready) {
        return false;
    }

    if (!send_byte(0x01, false)) {
        lcd_ready = false;
        return false;
    }

    sleep_ms(2);
    return true;
}

bool LCD_SetCursor(uint row, uint column)
{
    if (!lcd_ready ||
        row >= LCD_ROWS ||
        column >= LCD_COLUMNS) {
        return false;
    }

    uint8_t offset = row == 0 ? 0x00 : 0x40;

    if (!send_byte(0x80 | (offset + column), false)) {
        lcd_ready = false;
        return false;
    }

    return true;
}

bool LCD_WriteText(const char *text)
{
    if (!lcd_ready || text == NULL) {
        return false;
    }

    while (*text != '\0') {
        if (!send_byte((uint8_t)*text, true)) {
            lcd_ready = false;
            return false;
        }

        ++text;
    }

    return true;
}

bool LCD_WriteLine(uint row, const char *text)
{
    if (text == NULL || !LCD_SetCursor(row, 0)) {
        return false;
    }

    bool end_of_text = false;

    for (unsigned column = 0; column < LCD_COLUMNS; ++column) {
        char character = ' ';

        if (!end_of_text) {
            if (*text == '\0') {
                end_of_text = true;
            } else {
                character = *text++;
            }
        }

        if (!send_byte((uint8_t)character, true)) {
            lcd_ready = false;
            return false;
        }
    }

    return true;
}

bool LCD_Backlight(bool enabled)
{
    if (!lcd_ready) {
        return false;
    }

    backlight_on = enabled;

    /* Enable and RW stay LOW. */
    if (!write_expander(encode_nibble(0, false))) {
        lcd_ready = false;
        return false;
    }

    return true;
}