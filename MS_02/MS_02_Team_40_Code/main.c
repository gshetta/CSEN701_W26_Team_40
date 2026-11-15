
#include "pico/stdlib.h"

#define EXTERNAL_LED 16
#define OFF_INPUT    15
#define ONBOARD_LED  25

int main() {
    gpio_init(EXTERNAL_LED);
    gpio_set_dir(EXTERNAL_LED, GPIO_OUT);

    gpio_init(ONBOARD_LED);
    gpio_set_dir(ONBOARD_LED, GPIO_OUT);

    // Turn both LEDs ON immediately
    gpio_put(EXTERNAL_LED, 1);
    gpio_put(ONBOARD_LED, 1);
    sleep_ms(1000);

    gpio_init(OFF_INPUT);
    gpio_set_dir(OFF_INPUT, GPIO_IN);
    gpio_pull_up(OFF_INPUT);

    while (true) {
        if (gpio_get(OFF_INPUT) == 0) {
            gpio_put(EXTERNAL_LED, 0);
            gpio_put(ONBOARD_LED, 0);
        } else {
            gpio_put(EXTERNAL_LED, 1);
            gpio_put(ONBOARD_LED, 1);
        }

        sleep_ms(20);
    }
}
