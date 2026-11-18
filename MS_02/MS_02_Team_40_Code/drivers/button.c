#include "button.h"

static bool read_pressed(const button_t *button)
{
    bool level = gpio_get(button->pin);
    return button->active_low ? !level : level;
}

void button_init(button_t *button, uint pin,
                 bool active_low, uint32_t debounce_ms)
{
    button->pin = pin;
    button->active_low = active_low;
    button->debounce_ms = debounce_ms;

    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);

    if (active_low) {
        gpio_pull_up(pin);
    } else {
        gpio_pull_down(pin);
    }

    button->raw_pressed = read_pressed(button);
    button->stable_pressed = button->raw_pressed;
    button->changed_at_ms =
        to_ms_since_boot(get_absolute_time());
}

bool button_update(button_t *button)
{
    uint32_t now_ms =
        to_ms_since_boot(get_absolute_time());
    bool pressed = read_pressed(button);

    if (pressed != button->raw_pressed) {
        button->raw_pressed = pressed;
        button->changed_at_ms = now_ms;
    }

    if (button->stable_pressed != button->raw_pressed &&
        (uint32_t)(now_ms - button->changed_at_ms) >=
            button->debounce_ms) {

        button->stable_pressed = button->raw_pressed;

        /* A release updates the state but produces no press event. */
        return button->stable_pressed;
    }

    return false;
}

bool button_is_pressed(const button_t *button)
{
    return button->stable_pressed;
}