#ifndef BUTTON_H
#define BUTTON_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"

typedef struct {
    uint pin;
    bool active_low;
    bool raw_pressed;
    bool stable_pressed;
    uint32_t changed_at_ms;
    uint32_t debounce_ms;
} button_t;

void button_init(button_t *button, uint pin,
                 bool active_low, uint32_t debounce_ms);

/* Call regularly. Returns true once per debounced press. */
bool button_update(button_t *button);

bool button_is_pressed(const button_t *button);

#endif