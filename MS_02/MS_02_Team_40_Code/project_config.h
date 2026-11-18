#ifndef PROJECT_CONFIG_H
#define PROJECT_CONFIG_H

#include <stdbool.h>

/* GPIO assignments: provisional except your existing GP14 button. */
#define START_BUTTON_PIN    14
#define CORRECT_BUTTON_PIN  15
#define WRONG_BUTTON_PIN    16
#define JOINT1_LIMIT_PIN    17
#define JOINT2_LIMIT_PIN    18

/*
 * false: pressed/triggered connects GPIO to 3V3.
 * true:  pressed/triggered connects GPIO to GND.
 *
 * Check these against the final physical wiring.
 */
#define START_BUTTON_ACTIVE_LOW    false
#define CORRECT_BUTTON_ACTIVE_LOW  false
#define WRONG_BUTTON_ACTIVE_LOW    false
#define JOINT1_LIMIT_ACTIVE_LOW    false
#define JOINT2_LIMIT_ACTIVE_LOW    false

#define INPUT_DEBOUNCE_MS 25

/* External LED: GP19 -> resistor -> LED -> GND. */
#define SENSOR_TEST_LED_PIN 19

/* ADC channel 0 = GP26; channel 1 = GP27. */
#define JOINT1_POT_CHANNEL 0
#define JOINT2_POT_CHANNEL 1

#endif