#include <stdio.h>
#include "pico/stdlib.h"
#include "button.h"

#define SWITCH_PIN 14
#define DEBOUNCE_MS 25

int main(void)
{
    stdio_init_all();

    button_t limit_switch;

    /* Temporary test: your button connects GP14 to 3V3. */
    button_init(&limit_switch, SWITCH_PIN, false, DEBOUNCE_MS);

    bool previous_state = button_is_pressed(&limit_switch);
    uint32_t last_report_ms =
        to_ms_since_boot(get_absolute_time());

    while (true) {
        button_update(&limit_switch);

        bool triggered = button_is_pressed(&limit_switch);

        if (triggered != previous_state) {
            puts(triggered ? "LIMIT TRIGGERED" : "LIMIT RELEASED");
            previous_state = triggered;
        }

        uint32_t now_ms =
            to_ms_since_boot(get_absolute_time());

        if ((uint32_t)(now_ms - last_report_ms) >= 1000u) {
            printf("Limit input: %s\n",
                   triggered ? "TRIGGERED" : "RELEASED");
            last_report_ms = now_ms;
        }

        sleep_ms(1);
    }
}