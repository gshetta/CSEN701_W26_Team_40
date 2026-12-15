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

/* ================================================================== */
/* Milestone 3: FreeRTOS task configuration.                           */
/*                                                                     */
/* Priorities (higher number = more urgent, configMAX_PRIORITIES = 8): */
/*  5 Actuator   - motor safety: limit-switch cut-off and stopping     */
/*                 must never wait behind any other task.              */
/*  4 Input      - button/limit sampling; 5 ms period keeps the 25 ms  */
/*                 debounce accurate and press latency low.            */
/*  3 Supervisor - state machine; needs fresh inputs (lower than them) */
/*                 but must run before UI/comm work.                   */
/*  3 Sensor     - ultrasonic; spends most of its time blocked on the  */
/*                 echo queue, so it shares priority with supervisor.  */
/*  2 Comm       - USB serial RX/TX and telemetry; laptop link is soft */
/*                 real-time (500 ms vision timeout).                  */
/*  1 Display    - LCD refresh, slowest and least critical.            */
/*                                                                     */
/* Stack sizes are in words (4 bytes). Tasks that call printf/snprintf */
/* (comm, supervisor, display) get 1024 words because newlib's         */
/* formatted output uses a lot of stack; the others get 512 words.     */
/* Check headroom with uxTaskGetStackHighWaterMark() during testing.   */
/* ================================================================== */
#define TASK_PRIO_ACTUATOR    5
#define TASK_PRIO_INPUT       4
#define TASK_PRIO_SUPERVISOR  3
#define TASK_PRIO_SENSOR      3
#define TASK_PRIO_COMM        2
#define TASK_PRIO_DISPLAY     1

#define TASK_STACK_ACTUATOR    512
#define TASK_STACK_INPUT       512
#define TASK_STACK_SUPERVISOR 1024
#define TASK_STACK_SENSOR      512
#define TASK_STACK_COMM       1024
#define TASK_STACK_DISPLAY    1024

/* Periods in milliseconds (vTaskDelayUntil). */
#define ACTUATOR_PERIOD_MS    10u
#define INPUT_PERIOD_MS        5u
#define SUPERVISOR_PERIOD_MS  20u
#define SENSOR_PERIOD_MS     100u   /* HC-SR04 needs >= 60 ms gap      */
#define COMM_PERIOD_MS         5u
#define TELEMETRY_PERIOD_MS  100u
#define DISPLAY_PERIOD_MS    250u
#define POT_PERIOD_MS         20u   /* pots sampled by the input task  */

#define EVENT_QUEUE_LENGTH    16
#define BUZZER_QUEUE_LENGTH    4
#define ECHO_QUEUE_LENGTH      4

/* Distance reading older than this is treated as invalid. */
#define DISTANCE_MAX_AGE_MS  300u
#define SCAN_TIMEOUT_MS     8000u
#define STAGE_PAUSE_MS      1000u
#define STATE_BEEP_MS        300u

#endif
