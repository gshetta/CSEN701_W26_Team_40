/*
 * task_actuator.c - Actuator task (priority 5, 10 ms period).
 *
 * The only task that touches the three DC motors and the buzzer.
 * It reads the wanted motor commands from the supervisor's mb_motor_cmd
 * mailbox and applies them with the Milestone 2 safety rules:
 *  - motion into an active home limit switch is blocked immediately
 *    (limit bits come from the event group, set by the input task);
 *  - a direction reversal always stops first and waits
 *    REVERSAL_PAUSE_MS before driving the other way;
 *  - if the laptop USB link drops or RESET is held, all motors stop.
 * Buzzer beep requests arrive on q_buzzer (duration in ms, 0 = stop).
 */
#include "pico/stdlib.h"

#include "buzzer.h"
#include "dc_motor.h"
#include "rtos_app.h"
#include "system_config.h"

static dc_motor_t motors[3];
static uint32_t stopped_at[3];

static void stop_motor(unsigned index, uint32_t now)
{
    if (motors[index].command != 0) {
        stopped_at[index] = now;
    }
    dc_motor_stop(&motors[index]);
}

static void apply_motor(unsigned index, int command,
                        EventBits_t bits, uint32_t now)
{
    if (index < 2) {
        const EventBits_t limit_bit =
            index == 0 ? EVT_LIMIT1_PRESSED : EVT_LIMIT2_PRESSED;
        const int home_command =
            index == 0 ? JOINT1_HOME_COMMAND : JOINT2_HOME_COMMAND;
        /* Block motion into an active home switch; away is allowed. */
        if ((bits & limit_bit) &&
            ((command > 0 && home_command > 0) ||
             (command < 0 && home_command < 0))) {
            command = 0;
        }
    }

    if (command == 0) {
        stop_motor(index, now);
        return;
    }

    const bool reversing =
        (motors[index].command > 0 && command < 0) ||
        (motors[index].command < 0 && command > 0);
    if (reversing) {
        stop_motor(index, now);
        return;
    }
    if (motors[index].command == 0 &&
        (uint32_t)(now - stopped_at[index]) < REVERSAL_PAUSE_MS) {
        return;
    }
    (void)dc_motor_set(&motors[index], command);
}

void vActuatorTask(void *params)
{
    (void)params;

    buzzer_t buzzer;
    dc_motor_init(&motors[0], JOINT1_MOTOR_ENABLE_PIN,
                  JOINT1_MOTOR_IN1_PIN, JOINT1_MOTOR_IN2_PIN);
    dc_motor_init(&motors[1], JOINT2_MOTOR_ENABLE_PIN,
                  JOINT2_MOTOR_IN1_PIN, JOINT2_MOTOR_IN2_PIN);
    dc_motor_init(&motors[2], REWARD_MOTOR_ENABLE_PIN,
                  REWARD_MOTOR_IN1_PIN, REWARD_MOTOR_IN2_PIN);
    Buzzer_Init(&buzzer, BUZZER_CONTROL_PIN, BUZZER_ACTIVE_HIGH);

    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        const uint32_t now = app_now_ms();
        const EventBits_t bits = xEventGroupGetBits(eg_system);

        motor_cmd_msg_t cmd;
        (void)xQueuePeek(mb_motor_cmd, &cmd, 0);

        const bool must_stop =
            !(bits & EVT_USB_CONNECTED) ||
            (bits & (EVT_RESET_HELD | EVT_RESET_PENDING |
                     EVT_EVENT_OVERFLOW | EVT_LINK_RESET));

        for (unsigned i = 0; i < 3; ++i) {
            apply_motor(i, must_stop ? 0 : cmd.wanted[i], bits, now);
        }

        motor_state_msg_t applied;
        for (unsigned i = 0; i < 3; ++i) {
            applied.applied[i] = (int8_t)motors[i].command;
        }
        xQueueOverwrite(mb_motor_state, &applied);

        uint16_t beep_ms;
        while (xQueueReceive(q_buzzer, &beep_ms, 0) == pdTRUE) {
            if (beep_ms == 0u) {
                Buzzer_Stop(&buzzer);
            } else {
                Buzzer_Beep(&buzzer, beep_ms);
            }
        }
        if (must_stop) {
            Buzzer_Stop(&buzzer);
        }
        Buzzer_Update(&buzzer);

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(ACTUATOR_PERIOD_MS));
    }
}
