#ifndef PROJECT_CONFIG_H
#define PROJECT_CONFIG_H

#include <stdbool.h>

/* Provisional GPIO assignments. */

/* Buttons and limit switches. */
#define START_BUTTON_PIN    14
#define CORRECT_BUTTON_PIN  15
#define WRONG_BUTTON_PIN    16
#define JOINT1_LIMIT_PIN    17
#define JOINT2_LIMIT_PIN    18

/*
 * false: contact connects GPIO to 3V3 when active.
 * true:  contact connects GPIO to GND when active.
 *
 * Only your original GP14 button wiring has been tested.
 */
#define START_BUTTON_ACTIVE_LOW    false
#define CORRECT_BUTTON_ACTIVE_LOW  false
#define WRONG_BUTTON_ACTIVE_LOW    false
#define JOINT1_LIMIT_ACTIVE_LOW    false
#define JOINT2_LIMIT_ACTIVE_LOW    false

#define INPUT_DEBOUNCE_MS 25

/* LED: GPIO -> resistor -> LED -> GND. */
#define SENSOR_TEST_LED_PIN 19

/* Potentiometers: ADC0 = GP26; ADC1 = GP27. */
#define JOINT1_POT_CHANNEL 0
#define JOINT2_POT_CHANNEL 1

/* Motor control: enable, IN1, IN2. */
#define JOINT1_MOTOR_ENABLE_PIN 0
#define JOINT1_MOTOR_IN1_PIN    1
#define JOINT1_MOTOR_IN2_PIN    2

#define JOINT2_MOTOR_ENABLE_PIN 4
#define JOINT2_MOTOR_IN1_PIN    5
#define JOINT2_MOTOR_IN2_PIN    6

#define REWARD_MOTOR_ENABLE_PIN 8
#define REWARD_MOTOR_IN1_PIN    9
#define REWARD_MOTOR_IN2_PIN    10

#define MOTOR_TEST_TIMEOUT_MS 2000u
#define MOTOR_RESTART_DELAY_MS 500u

/* Ultrasonic: ECHO requires voltage protection. */
#define ULTRASONIC_TRIGGER_PIN 11
#define ULTRASONIC_ECHO_PIN    12

/* Component-test threshold, not authentication distance. */
#define ULTRASONIC_TEST_NEAR_MM 200u

/* Active buzzer through a suitable switching stage. */
#define BUZZER_CONTROL_PIN 13
#define BUZZER_ACTIVE_HIGH true

/* LCD1602 with PCF8574 adapter: verify address on hardware. */
#define LCD_SDA_PIN 20
#define LCD_SCL_PIN 21
#define LCD_I2C_ADDRESS 0x27

#endif