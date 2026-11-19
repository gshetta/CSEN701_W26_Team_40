#include <stdio.h>

#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "lcd.h"

#define LCD_SDA_PIN 20
#define LCD_SCL_PIN 21
#define LCD_ADDRESS 0x27

static bool initialize_display(void)
{
    if (!LCD_Init(i2c0, LCD_ADDRESS)) {
        return false;
    }

    return LCD_WriteLine(0, "M2 LCD TEST") &&
           LCD_WriteLine(1, "Count: 0");
}

int main(void)
{
    stdio_init_all();

    i2c_init(i2c0, 100000);

    gpio_set_function(LCD_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(LCD_SCL_PIN, GPIO_FUNC_I2C);

    gpio_pull_up(LCD_SDA_PIN);
    gpio_pull_up(LCD_SCL_PIN);

    bool display_ok = false;
    bool was_connected = false;
    bool backlight_on = true;

    unsigned count = 0;

    uint32_t last_update_ms =
        to_ms_since_boot(get_absolute_time());

    while (true) {
        bool connected = stdio_usb_connected();

        if (connected && !was_connected) {
            puts("\nLCD1602 + PCF8574 TEST");
            puts("SDA=GP20; SCL=GP21; address=0x27.");
            puts("r = initialize/retry");
            puts("b = toggle backlight");
            puts("c = clear and reset count");

            count = 0;
            backlight_on = true;
            display_ok = initialize_display();

            puts(display_ok
                ? "I2C writes succeeded. Verify displayed text."
                : "Communication failed. Check address and wiring.");

            last_update_ms =
                to_ms_since_boot(get_absolute_time());
        }

        was_connected = connected;

        if (!connected) {
            sleep_ms(10);
            continue;
        }

        int key = getchar_timeout_us(0);

        if (key == 'r') {
            count = 0;
            backlight_on = true;
            display_ok = initialize_display();

            puts(display_ok
                ? "Initialized. Verify display."
                : "Initialization failed.");

            last_update_ms =
                to_ms_since_boot(get_absolute_time());

        } else if (key == 'b' && display_ok) {
            backlight_on = !backlight_on;
            display_ok = LCD_Backlight(backlight_on);

        } else if (key == 'c' && display_ok) {
            count = 0;

            display_ok =
                LCD_Clear() &&
                LCD_WriteLine(0, "M2 LCD TEST") &&
                LCD_WriteLine(1, "Count: 0");

            last_update_ms =
                to_ms_since_boot(get_absolute_time());
        }

        uint32_t now_ms =
            to_ms_since_boot(get_absolute_time());

        if (display_ok &&
            (uint32_t)(now_ms - last_update_ms) >= 1000u) {
            char line[17];

            ++count;
            snprintf(line, sizeof(line), "Count: %u", count);

            display_ok = LCD_WriteLine(1, line);

            if (!display_ok) {
                puts("LCD write failed. Press r to retry.");
            }

            last_update_ms = now_ms;
        }

        sleep_ms(1);
    }
}