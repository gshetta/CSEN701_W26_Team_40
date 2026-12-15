#ifndef DC_MOTOR_H
#define DC_MOTOR_H

#include <stdbool.h>
#include "pico/stdlib.h"

typedef struct {
    uint enable_pin;
    uint in1_pin;
    uint in2_pin;
    int command;
} dc_motor_t;

void dc_motor_init(
    dc_motor_t *motor,
    uint enable_pin,
    uint in1_pin,
    uint in2_pin
);

/* Disable drive: motor coasts. */
void dc_motor_stop(dc_motor_t *motor);

/*
 * Command: -100..100.
 * Sign selects direction; magnitude selects PWM duty.
 * Returns false if reversal is requested while running.
 * Stop before requesting the opposite direction.
 */
bool dc_motor_set(dc_motor_t *motor, int command);

#endif