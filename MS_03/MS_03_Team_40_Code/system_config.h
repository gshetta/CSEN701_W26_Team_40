#ifndef SYSTEM_CONFIG_H
#define SYSTEM_CONFIG_H

#include <stdbool.h>

/* Buttons */
#define START_BUTTON_PIN    14
#define CORRECT_BUTTON_PIN  15
#define WRONG_BUTTON_PIN    16

/* Six limit switches */
#define J1_OPEN_LIMIT_PIN       17
#define J1_CLOSE_LIMIT_PIN      18

#define J2_OPEN_LIMIT_PIN       19
#define J2_CLOSE_LIMIT_PIN      22

#define REWARD_OPEN_LIMIT_PIN    3
#define REWARD_CLOSE_LIMIT_PIN   7

/*
 * false: active-high, GPIO connected to 3V3.
 * true: active-low, GPIO connected to GND.
 */

#define START_BUTTON_ACTIVE_LOW    false
#define CORRECT_BUTTON_ACTIVE_LOW  false
#define WRONG_BUTTON_ACTIVE_LOW    false

#define J1_OPEN_ACTIVE_LOW         false
#define J1_CLOSE_ACTIVE_LOW        false
#define J2_OPEN_ACTIVE_LOW         false
#define J2_CLOSE_ACTIVE_LOW        false
#define REWARD_OPEN_ACTIVE_LOW     false
#define REWARD_CLOSE_ACTIVE_LOW    false

/* Motor direction configuration */
#define J1_OPEN_SIGN      1
#define J2_OPEN_SIGN      1
#define REWARD_OPEN_SIGN  1

#define INPUT_DEBOUNCE_MS 25

/* GP19 is now Motor 2 OPEN limit switch.
 * The test LED has been removed.
 */

/* Potentiometers */
#define JOINT1_POT_CHANNEL 0
#define JOINT2_POT_CHANNEL 1

/* Motor 1 */
#define JOINT1_MOTOR_ENABLE_PIN 0
#define JOINT1_MOTOR_IN1_PIN    1
#define JOINT1_MOTOR_IN2_PIN    2

/* Motor 2 */
#define JOINT2_MOTOR_ENABLE_PIN 4
#define JOINT2_MOTOR_IN1_PIN    5
#define JOINT2_MOTOR_IN2_PIN    6

/* Reward motor */
#define REWARD_MOTOR_ENABLE_PIN 8
#define REWARD_MOTOR_IN1_PIN    9
#define REWARD_MOTOR_IN2_PIN    10

#define MOTOR_TEST_TIMEOUT_MS  2000u
#define MOTOR_RESTART_DELAY_MS 500u

/* Ultrasonic sensor */
#define ULTRASONIC_TRIGGER_PIN 11
#define ULTRASONIC_ECHO_PIN    12

#define ULTRASONIC_TEST_NEAR_MM 200u

/* Buzzer */
#define BUZZER_CONTROL_PIN 13
#define BUZZER_ACTIVE_HIGH true

/* LCD1602 I2C */
#define LCD_SDA_PIN 20
#define LCD_SCL_PIN 21
#define LCD_I2C_ADDRESS 0x27

/* Enroll button */
#define ENROLL_PIN        CORRECT_BUTTON_PIN
#define ENROLL_ACTIVE_LOW CORRECT_BUTTON_ACTIVE_LOW

/* Reset button */
#define RESET_PIN        WRONG_BUTTON_PIN
#define RESET_ACTIVE_LOW WRONG_BUTTON_ACTIVE_LOW

/* Authentication clue: 213 */
#define STAGE1_COUNT 2
#define STAGE2_COUNT 1
#define DISTANCE_DIGIT 3

#define TARGET_DISTANCE_MM (DISTANCE_DIGIT * 200)
#define DISTANCE_TOLERANCE_MM 50

/* Angles in hundredths of a degree */
#define ANGLE_TOLERANCE_CD 200

/* Authentication timing */
#define DISTANCE_STABLE_MS 1000u
#define TARGET_HOLD_MS     3000u
#define VISION_TIMEOUT_MS   500u
#define HOMING_TIMEOUT_MS 15000u

/* Homing moves toward CLOSE switches */
#define JOINT1_HOME_COMMAND (-25 * J1_OPEN_SIGN)
#define JOINT2_HOME_COMMAND (-25 * J2_OPEN_SIGN)

/* Manual motor control */
#define MANUAL_MAX_DUTY   50
#define REVERSAL_PAUSE_MS 500u

/* Reward motor */
#define REWARD_COMMAND (25 * REWARD_OPEN_SIGN)
#define REWARD_RUN_MS 2000u

/* FreeRTOS task priorities */
#define TASK_PRIO_ACTUATOR   5
#define TASK_PRIO_INPUT      4
#define TASK_PRIO_SUPERVISOR 3
#define TASK_PRIO_SENSOR     3
#define TASK_PRIO_COMM       2
#define TASK_PRIO_DISPLAY    1

/* FreeRTOS task stack sizes */
#define TASK_STACK_ACTUATOR    512
#define TASK_STACK_INPUT       512
#define TASK_STACK_SUPERVISOR 1024
#define TASK_STACK_SENSOR      512
#define TASK_STACK_COMM       1024
#define TASK_STACK_DISPLAY    1024

/* Task execution periods */
#define ACTUATOR_PERIOD_MS    10u
#define INPUT_PERIOD_MS        5u
#define SUPERVISOR_PERIOD_MS  20u
#define SENSOR_PERIOD_MS     100u
#define COMM_PERIOD_MS         5u
#define TELEMETRY_PERIOD_MS  100u
#define DISPLAY_PERIOD_MS    250u
#define POT_PERIOD_MS         20u

/* Queue lengths */
#define EVENT_QUEUE_LENGTH 16
#define BUZZER_QUEUE_LENGTH 4
#define ECHO_QUEUE_LENGTH   4

/* Additional timing configuration */
#define DISTANCE_MAX_AGE_MS 300u
#define SCAN_TIMEOUT_MS    8000u
#define STAGE_PAUSE_MS     1000u
#define STATE_BEEP_MS       300u

#endif