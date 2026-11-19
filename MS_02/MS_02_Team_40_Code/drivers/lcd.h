#ifndef LCD_H
#define LCD_H

#include <stdbool.h>
#include <stdint.h>
#include "hardware/i2c.h"

/* Common backpack mapping; verify on your actual adapter. */
#define LCD_RS_MASK        (1u << 0)
#define LCD_RW_MASK        (1u << 1)
#define LCD_ENABLE_MASK    (1u << 2)
#define LCD_BACKLIGHT_MASK (1u << 3)

/* PCF8574 outputs connected to LCD D4, D5, D6, D7. */
#define LCD_D4_MASK (1u << 4)
#define LCD_D5_MASK (1u << 5)
#define LCD_D6_MASK (1u << 6)
#define LCD_D7_MASK (1u << 7)

#define LCD_COLUMNS 16
#define LCD_ROWS     2

/*
 * Driver supports one LCD.
 * Initialize the I2C bus/pins before calling LCD_Init.
 * Address is a 7-bit I2C address.
 */
bool LCD_Init(i2c_inst_t *bus, uint8_t address);

bool LCD_Clear(void);

/* Row and column are zero-based. */
bool LCD_SetCursor(uint row, uint column);

bool LCD_WriteText(const char *text);

/* Writes one row, truncating/padding to exactly 16 characters. */
bool LCD_WriteLine(uint row, const char *text);

bool LCD_Backlight(bool enabled);

#endif