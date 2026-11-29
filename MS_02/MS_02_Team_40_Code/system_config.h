#ifndef SYSTEM_CONFIG_H
#define SYSTEM_CONFIG_H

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

/* Existing GP15 button is labelled Enroll.
 * Its purpose is to confirm the detected finger count.
 */
#define ENROLL_PIN         CORRECT_BUTTON_PIN
#define ENROLL_ACTIVE_LOW  CORRECT_BUTTON_ACTIVE_LOW

/* Existing GP16 button is labelled Reset. */
#define RESET_PIN         WRONG_BUTTON_PIN
#define RESET_ACTIVE_LOW  WRONG_BUTTON_ACTIVE_LOW

/* Clue 213:
 * Stage 1: two fingers.
 * Stage 2: one finger.
 * Distance: third digit x 20 cm = 60 cm.
 */
#define STAGE1_COUNT 2
#define STAGE2_COUNT 1
#define DISTANCE_DIGIT 3

#define TARGET_DISTANCE_MM     (DISTANCE_DIGIT * 200)
#define DISTANCE_TOLERANCE_MM  50

/* Angles use hundredths of a degree internally. */
#define ANGLE_TOLERANCE_CD 200

#define DISTANCE_STABLE_MS 1000u
#define TARGET_HOLD_MS    3000u
#define VISION_TIMEOUT_MS 500u
#define HOMING_TIMEOUT_MS 15000u

/* Confirm both signs on the actual arm.
 * Negative: IN1 LOW, IN2 HIGH.
 * Each command must move toward that joint's home switch.
 */
#define JOINT1_HOME_COMMAND (-25)
#define JOINT2_HOME_COMMAND (-25)

#define MANUAL_MAX_DUTY   50
#define REVERSAL_PAUSE_MS 500u

/* Adjust these to match the actual reward-door travel. */
#define REWARD_COMMAND 25
#define REWARD_RUN_MS  2000u

#endif