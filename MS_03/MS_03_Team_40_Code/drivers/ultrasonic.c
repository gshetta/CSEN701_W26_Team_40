#include "ultrasonic.h"

#define MEASUREMENT_INTERVAL_US 60000u
#define ECHO_TIMEOUT_US         30000u

#define MIN_DISTANCE_MM 20u
#define MAX_DISTANCE_MM 4000u

void ultrasonic_init(
    ultrasonic_t *sensor,
    uint trigger_pin,
    uint echo_pin
)
{
    sensor->trigger_pin = trigger_pin;
    sensor->echo_pin = echo_pin;

    /* Allow the first measurement immediately. */
    sensor->last_trigger_us =
        time_us_32() - MEASUREMENT_INTERVAL_US;

    gpio_init(trigger_pin);
    gpio_put(trigger_pin, 0);
    gpio_set_dir(trigger_pin, GPIO_OUT);

    gpio_init(echo_pin);
    gpio_set_dir(echo_pin, GPIO_IN);
    gpio_pull_down(echo_pin);
}

ultrasonic_status_t ultrasonic_read(
    ultrasonic_t *sensor,
    uint32_t *distance_mm
)
{
    *distance_mm = 0;

    uint32_t now_us = time_us_32();

    if ((uint32_t)(now_us - sensor->last_trigger_us) <
        MEASUREMENT_INTERVAL_US) {
        return ULTRASONIC_TOO_SOON;
    }

    if (gpio_get(sensor->echo_pin)) {
        return ULTRASONIC_ECHO_ALREADY_HIGH;
    }

    gpio_put(sensor->trigger_pin, 0);
    sleep_us(2);

    uint32_t started_us = time_us_32();
    sensor->last_trigger_us = started_us;

    gpio_put(sensor->trigger_pin, 1);
    sleep_us(10);
    gpio_put(sensor->trigger_pin, 0);

    /* Wait for echo to begin, with a bounded timeout. */
    while (!gpio_get(sensor->echo_pin)) {
        if ((uint32_t)(time_us_32() - started_us) >=
            ECHO_TIMEOUT_US) {
            return ULTRASONIC_NO_ECHO;
        }

        tight_loop_contents();
    }

    uint32_t echo_started_us = time_us_32();

    /* Wait for echo to end, using the same overall deadline. */
    while (gpio_get(sensor->echo_pin)) {
        if ((uint32_t)(time_us_32() - started_us) >=
            ECHO_TIMEOUT_US) {
            return ULTRASONIC_ECHO_TIMEOUT;
        }

        tight_loop_contents();
    }

    uint32_t pulse_us =
        (uint32_t)(time_us_32() - echo_started_us);

    /*
     * Datasheet conversion:
     * distance_cm = pulse_us / 58
     * distance_mm = pulse_us * 10 / 58
     */
    uint32_t measured_mm = pulse_us * 10u / 58u;

    if (measured_mm < MIN_DISTANCE_MM ||
        measured_mm > MAX_DISTANCE_MM) {
        return ULTRASONIC_OUT_OF_RANGE;
    }

    *distance_mm = measured_mm;
    return ULTRASONIC_OK;
}

const char *ultrasonic_status_text(ultrasonic_status_t status)
{
    switch (status) {
        case ULTRASONIC_OK:
            return "OK";

        case ULTRASONIC_TOO_SOON:
            return "Wait between measurements";

        case ULTRASONIC_ECHO_ALREADY_HIGH:
            return "Echo already HIGH before trigger";

        case ULTRASONIC_NO_ECHO:
            return "No echo received";

        case ULTRASONIC_ECHO_TIMEOUT:
            return "Echo did not finish before timeout";

        case ULTRASONIC_OUT_OF_RANGE:
            return "Outside nominal 2-400 cm range";

        default:
            return "Unknown status";
    }
}

ultrasonic_status_t ultrasonic_trigger(ultrasonic_t *sensor)
{
    if (gpio_get(sensor->echo_pin)) {
        return ULTRASONIC_ECHO_ALREADY_HIGH;
    }

    sensor->last_trigger_us = time_us_32();

    /* 10 us pulse: far shorter than one RTOS tick. */
    gpio_put(sensor->trigger_pin, 1);
    sleep_us(10);
    gpio_put(sensor->trigger_pin, 0);

    return ULTRASONIC_OK;
}

ultrasonic_status_t ultrasonic_pulse_to_mm(
    uint32_t pulse_us,
    uint32_t *distance_mm
)
{
    *distance_mm = 0;

    if (pulse_us >= ECHO_TIMEOUT_US) {
        return ULTRASONIC_ECHO_TIMEOUT;
    }

    uint32_t measured_mm = pulse_us * 10u / 58u;

    if (measured_mm < MIN_DISTANCE_MM ||
        measured_mm > MAX_DISTANCE_MM) {
        return ULTRASONIC_OUT_OF_RANGE;
    }

    *distance_mm = measured_mm;
    return ULTRASONIC_OK;
}
