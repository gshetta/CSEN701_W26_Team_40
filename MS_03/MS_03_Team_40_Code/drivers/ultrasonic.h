#ifndef ULTRASONIC_H
#define ULTRASONIC_H

#include <stdint.h>
#include "pico/stdlib.h"

typedef struct {
    uint trigger_pin;
    uint echo_pin;
    uint32_t last_trigger_us;
} ultrasonic_t;

typedef enum {
    ULTRASONIC_OK,
    ULTRASONIC_TOO_SOON,
    ULTRASONIC_ECHO_ALREADY_HIGH,
    ULTRASONIC_NO_ECHO,
    ULTRASONIC_ECHO_TIMEOUT,
    ULTRASONIC_OUT_OF_RANGE
} ultrasonic_status_t;

void ultrasonic_init(
    ultrasonic_t *sensor,
    uint trigger_pin,
    uint echo_pin
);

/*
 * Returns distance in millimetres when status is ULTRASONIC_OK.
 * Otherwise, distance_mm is set to zero and must not be used.
 *
 * Polling implementation: may wait about 30 ms for an echo.
 * Intended initially for standalone component testing.
 */
ultrasonic_status_t ultrasonic_read(
    ultrasonic_t *sensor,
    uint32_t *distance_mm
);

const char *ultrasonic_status_text(ultrasonic_status_t status);

/*
 * Milestone 3: non-blocking API for RTOS use.
 * ultrasonic_trigger() only sends the 10 us trigger pulse.
 * The echo pulse is timed by a GPIO interrupt (rising/falling edge
 * timestamps) and converted with ultrasonic_pulse_to_mm(), so no task
 * busy-waits for the echo.
 */
ultrasonic_status_t ultrasonic_trigger(ultrasonic_t *sensor);

ultrasonic_status_t ultrasonic_pulse_to_mm(
    uint32_t pulse_us,
    uint32_t *distance_mm
);

#endif