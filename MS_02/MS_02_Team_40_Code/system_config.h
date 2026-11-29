#ifndef SYSTEM_CONFIG_H
#define SYSTEM_CONFIG_H

#include "project_config.h"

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