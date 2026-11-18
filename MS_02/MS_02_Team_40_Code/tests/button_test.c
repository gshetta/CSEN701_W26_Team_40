#include <stdio.h>
#include "pico/stdlib.h"
#include "button.h"

#define BUTTON_PIN 14
#define DEBOUNCE_MS 25

int main(void)
{
    stdio_init_all();

    button_t button;
    button_init(&button, BUTTON_PIN, false, DEBOUNCE_MS);
    unsigned press_count = 0;
    uint32_t last_report_ms =
        to_ms_since_boot(get_absolute_time());

    while (true) {
        if (button_update(&button)) {
            ++press_count;
            printf("PRESS event; count=%u\n", press_count);
        }

        uint32_t now_ms =
            to_ms_since_boot(get_absolute_time());

        /* Repeated status also helps if USB connects after startup. */
        if ((uint32_t)(now_ms - last_report_ms) >= 1000u) {
            printf("Button: %s; count=%u\n",
                   button_is_pressed(&button)
                       ? "PRESSED" : "RELEASED",
                   press_count);
            last_report_ms = now_ms;
        }

        sleep_ms(1);
    }
}