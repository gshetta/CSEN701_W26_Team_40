/*
 * task_supervisor.c - State machine / supervisor task
 * (priority 3, 20 ms period).
 *
 * C implementation of the Stateflow chart MS_03_Team_40_Diagram.slx:
 *
 *   IDLE --START--> SCANNING --COUNT--> CONFIRM --ENROLL ok--> WAIT_DISTANCE
 *   WAIT_DISTANCE --distance ok 1 s--> HOMING --both limits--> MANUAL
 *   MANUAL --angles ok 3 s--> STAGE_COMPLETE --stage 1--> SCANNING (stage 2)
 *                                            --stage 2--> REWARD --2 s--> COMPLETE
 *   Any active state --camera/USB heartbeat lost, scan timeout,
 *                      homing timeout, LCD failure--> FAULT
 *   RESET button: CONFIRM -> SCANNING (rescan), anything else -> IDLE.
 *
 * Each cycle the task:
 *  1. reads the latest sensor data from the mailboxes (xQueuePeek),
 *  2. handles all queued events (buttons, laptop messages),
 *  3. runs one step of the state machine,
 *  4. publishes the wanted motor commands and a status snapshot.
 * The ordered stages therefore run consecutively inside this one task,
 * while sensing, actuation, display and comms run in parallel tasks.
 * All state machine variables are local to this task.
 */
#include <stdlib.h>

#include "pico/stdlib.h"

#include "potentiometer.h"
#include "rtos_app.h"
#include "system_config.h"

typedef struct {
    app_state_t state;
    uint8_t stage;
    uint16_t token;
    uint32_t now;
    uint32_t entered;

    bool distance_timing;
    uint32_t distance_stable_at;
    bool hold_timing;
    uint32_t hold_at;
    uint32_t homing_started;
    bool homed[2];

    bool scan_valid;
    uint8_t scanned_count;

    int8_t wanted[3];

    distance_msg_t distance;
    vision_msg_t vision;
    pots_msg_t pots;
    EventBits_t bits;
} supervisor_t;

/* ------------------------------------------------------------------ */
/* Guards (match the Stateflow chart inputs).                          */
/* ------------------------------------------------------------------ */
static bool vision_fresh(const supervisor_t *s)
{
    return s->vision.seen &&
           (uint32_t)(s->now -
               s->vision.stamp * portTICK_PERIOD_MS) < VISION_TIMEOUT_MS;
}

static bool distance_ok(const supervisor_t *s)
{
    return s->distance.valid &&
           (uint32_t)(s->now -
               s->distance.stamp * portTICK_PERIOD_MS) < DISTANCE_MAX_AGE_MS &&
           abs((int)s->distance.distance_mm - TARGET_DISTANCE_MM)
               <= DISTANCE_TOLERANCE_MM;
}

static int angle_error(int a, int b)
{
    int error = (a - b) % 36000;
    if (error > 18000) {
        error -= 36000;
    }
    if (error < -18000) {
        error += 36000;
    }
    return abs(error);
}

static uint8_t required_count(const supervisor_t *s)
{
    return s->stage == 1 ? STAGE1_COUNT : STAGE2_COUNT;
}

/* calculateTargets(count): angle1 = count*10 deg, angle2 = count*20 deg */
static bool angles_ok(const supervisor_t *s)
{
    const int count = required_count(s);
    return vision_fresh(s) &&
           s->vision.angles_valid &&
           angle_error(s->vision.angle_cd[0], count * 1000)
               <= ANGLE_TOLERANCE_CD &&
           angle_error(s->vision.angle_cd[1], count * 2000)
               <= ANGLE_TOLERANCE_CD;
}

/* ------------------------------------------------------------------ */
/* State entry actions.                                                */
/* ------------------------------------------------------------------ */
static void beep(uint16_t ms)
{
    (void)xQueueSend(q_buzzer, &ms, 0);
}

static void go(supervisor_t *s, app_state_t next)
{
    for (unsigned i = 0; i < 3; ++i) {
        s->wanted[i] = 0;
    }
    s->state = next;
    s->entered = s->now;
    s->distance_timing = false;
    s->hold_timing = false;

    usb_printf("STATE,%s,%u\n", app_state_names[next], s->stage);

    switch (next) {
        case ST_SCANNING:
            s->scan_valid = false;
            s->scanned_count = 0;
            ++s->token;
            usb_printf("SCAN,%u\n", s->token);
            break;
        case ST_HOMING:
            s->homed[0] = false;
            s->homed[1] = false;
            s->homing_started = s->now;
            break;
        case ST_STAGE_COMPLETE:
        case ST_COMPLETE:
            beep(STATE_BEEP_MS);
            break;
        case ST_IDLE:
            s->homed[0] = false;
            s->homed[1] = false;
            s->scan_valid = false;
            s->scanned_count = 0;
            beep(0);
            break;
        case ST_FAULT:
            beep(0);
            break;
        default:
            break;
    }

    /* Wake the display task so the LCD changes immediately. */
    xSemaphoreGive(sem_display_refresh);
}

static void reset_to_idle(supervisor_t *s, const char *reason)
{
    if (xEventGroupGetBits(eg_system) & EVT_USB_CONNECTED) {
        usb_printf("DBG,IDLE_REASON,%s\n", reason);
    }
    go(s, ST_IDLE);
}

static void fault(supervisor_t *s, const char *reason)
{
    usb_printf("ERROR,%s\n", reason);
    go(s, ST_FAULT);
}

/* ------------------------------------------------------------------ */
/* Event handling.                                                     */
/* ------------------------------------------------------------------ */
static void handle_event(supervisor_t *s, const app_event_t *e,
                         bool *start, bool *enroll)
{
    switch (e->type) {
        case EV_START_PRESSED:
            *start = true;
            break;
        case EV_ENROLL_PRESSED:
            *enroll = true;
            break;
        case EV_RESET_PRESSED:
            /* Reset in CONFIRM means "wrong count, scan again". */
            if (s->state == ST_CONFIRM) {
                go(s, ST_SCANNING);
            } else {
                s->stage = 1;
                reset_to_idle(s, "EV_RESET_PRESSED");
            }
            break;
        case EV_SCAN_RESULT:
            /* Ignore stale or unexpected results. */
            if (s->state == ST_SCANNING && e->token == s->token) {
                s->scan_valid = e->valid != 0;
                s->scanned_count = e->count;
                go(s, ST_CONFIRM);
            }
            break;
        case EV_LAPTOP_RESET:
            s->stage = 1;
            reset_to_idle(s, "EV_LAPTOP_RESET");
            break;
        case EV_LAPTOP_HELLO:
            s->stage = 1;
            reset_to_idle(s, "EV_LAPTOP_HELLO");
            usb_printf("READY,TEAM40\n");
            break;
        case EV_USB_DISCONNECTED:
            s->stage = 1;
            reset_to_idle(s, "EV_USB_DISCONNECTED");
            break;
        case EV_USB_CONNECTED:
        default:
            break;
    }
}

/* ------------------------------------------------------------------ */
/* One state machine step.                                             */
/* ------------------------------------------------------------------ */
static void control_step(supervisor_t *s, bool start, bool enroll)
{
    if (s->state != ST_IDLE && s->state != ST_COMPLETE &&
        s->state != ST_FAULT) {
        if (!vision_fresh(s)) {
            fault(s, "Camera/USB heartbeat lost");
            return;
        }
        if (!(s->bits & EVT_LCD_OK)) {
            fault(s, "LCD unavailable");
            return;
        }
    }

    switch (s->state) {
        case ST_IDLE:
            if (start) {
                if (vision_fresh(s) && (s->bits & EVT_LCD_OK)) {
                    s->stage = 1;
                    go(s, ST_SCANNING);
                } else {
                    usb_printf("ERROR,Start requires camera bridge and LCD\n");
                }
            }
            break;

        case ST_SCANNING:
            if ((uint32_t)(s->now - s->entered) >= SCAN_TIMEOUT_MS) {
                fault(s, "Finger scan timeout");
            }
            break;

        case ST_CONFIRM:
            if (enroll) {
                if (s->scan_valid &&
                    s->scanned_count == required_count(s)) {
                    go(s, ST_WAIT_DISTANCE);
                } else {
                    go(s, ST_SCANNING);
                }
            }
            break;

        case ST_WAIT_DISTANCE:
            if (distance_ok(s)) {
                if (!s->distance_timing) {
                    s->distance_timing = true;
                    s->distance_stable_at = s->now;
                }
                if ((uint32_t)(s->now - s->distance_stable_at)
                        >= DISTANCE_STABLE_MS) {
                    go(s, ST_HOMING);
                }
            } else {
                s->distance_timing = false;
            }
            break;

        case ST_HOMING:
            if (!distance_ok(s)) {
                go(s, ST_WAIT_DISTANCE);
            } else if ((uint32_t)(s->now - s->homing_started)
                           >= HOMING_TIMEOUT_MS) {
                fault(s, "Homing timeout");
            } else {
                const EventBits_t limit_bits[2] = {
                    EVT_J1_CLOSE, EVT_J2_CLOSE
                };
                const int home_cmd[2] = {
                    JOINT1_HOME_COMMAND, JOINT2_HOME_COMMAND
                };
                for (unsigned i = 0; i < 2; ++i) {
                    if (s->bits & limit_bits[i]) {
                        s->homed[i] = true;
                    }
                    s->wanted[i] = s->homed[i] ? 0 : (int8_t)home_cmd[i];
                }
                if (s->homed[0] && s->homed[1]) {
                    go(s, ST_MANUAL);
                }
            }
            break;

        case ST_MANUAL:
            if (!distance_ok(s)) {
                go(s, ST_WAIT_DISTANCE);
            } else if (!s->vision.angles_valid) {
                /* Markers lost: hold the arm still, restart the hold. */
                s->wanted[0] = 0;
                s->wanted[1] = 0;
                s->hold_timing = false;
            } else {
                for (unsigned i = 0; i < 2; ++i) {
                    s->wanted[i] = (int8_t)(
                        potentiometer_command(s->pots.raw[i]) *
                        MANUAL_MAX_DUTY / 100);
                }
                if (angles_ok(s)) {
                    if (!s->hold_timing) {
                        s->hold_timing = true;
                        s->hold_at = s->now;
                    }
                    if ((uint32_t)(s->now - s->hold_at) >= TARGET_HOLD_MS) {
                        go(s, ST_STAGE_COMPLETE);
                    }
                } else {
                    s->hold_timing = false;
                }
            }
            break;

        case ST_STAGE_COMPLETE:
            if ((uint32_t)(s->now - s->entered) >= STAGE_PAUSE_MS) {
                if (s->stage == 1) {
                    s->stage = 2;
                    go(s, ST_SCANNING);
                } else {
                    go(s, ST_REWARD);
                }
            }
            break;

        case ST_REWARD:
            if (s->bits & EVT_REWARD_OPEN) {
                go(s, ST_COMPLETE);
            } else if ((uint32_t)(s->now - s->entered) >= REWARD_RUN_MS) {
                fault(s, "Reward timeout");
            } else {
                s->wanted[2] = REWARD_COMMAND;
            }
            break;

        case ST_COMPLETE:
        case ST_FAULT:
        default:
            /* Leave only through RESET (button or laptop). */
            break;
    }
}

static void publish(const supervisor_t *s)
{
    motor_cmd_msg_t cmd;
    for (unsigned i = 0; i < 3; ++i) {
        cmd.wanted[i] = s->wanted[i];
    }
    xQueueOverwrite(mb_motor_cmd, &cmd);

    const bool fresh = vision_fresh(s);
    const status_msg_t status = {
        .state = s->state,
        .stage = s->stage,
        .scan_valid = s->scan_valid,
        .scanned_count = s->scanned_count,
        .required_count = required_count(s),
        .homed = {s->homed[0], s->homed[1]},
        .distance_valid = s->distance.valid,
        .distance_mm = s->distance.distance_mm,
        .angles_valid = s->vision.angles_valid && fresh,
        .angle_cd = {s->vision.angle_cd[0], s->vision.angle_cd[1]},
        .hold_timing = s->hold_timing,
        .hold_ms = s->hold_timing ? s->now - s->hold_at : 0u,
        .scan_token = s->token
    };
    xQueueOverwrite(mb_status, &status);
}

void vSupervisorTask(void *params)
{
    (void)params;

    static supervisor_t s;      /* task-private, static to save stack */
    s.state = ST_IDLE;
    s.stage = 1;
    s.now = app_now_ms();
    uint32_t last_diag_ms = s.now;

    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        s.now = app_now_ms();
        (void)xQueuePeek(mb_distance, &s.distance, 0);
        (void)xQueuePeek(mb_vision, &s.vision, 0);
        (void)xQueuePeek(mb_pots, &s.pots, 0);
        s.bits = xEventGroupGetBits(eg_system);

        if ((uint32_t)(s.now - last_diag_ms) >= 1000u &&
            (s.bits & EVT_USB_CONNECTED)) {
            usb_printf("DBG,SUP,STATE=%s,USB=%u,LCD_OK=%u,"
                       "VISION_FRESH=%u,RESET_HELD=%u,RESET_PENDING=%u,"
                       "LINK_RESET=%u,EVENT_OVERFLOW=%u\n",
                       app_state_names[s.state],
                       (unsigned)((s.bits & EVT_USB_CONNECTED) != 0),
                       (unsigned)((s.bits & EVT_LCD_OK) != 0),
                       (unsigned)vision_fresh(&s),
                       (unsigned)((s.bits & EVT_RESET_HELD) != 0),
                       (unsigned)((s.bits & EVT_RESET_PENDING) != 0),
                       (unsigned)((s.bits & EVT_LINK_RESET) != 0),
                       (unsigned)((s.bits & EVT_EVENT_OVERFLOW) != 0));
            last_diag_ms = s.now;
        }

        /* Reconnect/laptop RESET always starts from IDLE. The link bit
         * remains latched until stopped commands have been published.
         */
        if (s.bits & EVT_LINK_RESET) {
            xQueueReset(q_events);
            s.stage = 1;
            reset_to_idle(&s, "EVT_LINK_RESET");
            publish(&s);
            xEventGroupClearBits(eg_system,
                EVT_LINK_RESET | EVT_RESET_PENDING | EVT_EVENT_OVERFLOW);
            vTaskDelayUntil(&last_wake,
                            pdMS_TO_TICKS(SUPERVISOR_PERIOD_MS));
            continue;
        }

        /* Reset takes precedence over every queued button/scan event.
         * Keep its bit set until zero commands have been published, so
         * actuator preemption cannot reapply the previous commands.
         */
        if (s.bits & EVT_RESET_PENDING) {
            xQueueReset(q_events);
            if (s.state == ST_CONFIRM) {
                go(&s, ST_SCANNING);
            } else {
                s.stage = 1;
                reset_to_idle(&s, "EVT_RESET_PENDING");
            }
            publish(&s);
            xEventGroupClearBits(eg_system,
                                EVT_RESET_PENDING | EVT_EVENT_OVERFLOW);
            vTaskDelayUntil(&last_wake,
                            pdMS_TO_TICKS(SUPERVISOR_PERIOD_MS));
            continue;
        }

        if (s.bits & EVT_EVENT_OVERFLOW) {
            xQueueReset(q_events);
            fault(&s, "Input/USB queue overload");
            publish(&s);
            xEventGroupClearBits(eg_system, EVT_EVENT_OVERFLOW);
            vTaskDelayUntil(&last_wake,
                            pdMS_TO_TICKS(SUPERVISOR_PERIOD_MS));
            continue;
        }

        bool start = false;
        bool enroll = false;
        app_event_t event;
        while (xQueueReceive(q_events, &event, 0) == pdTRUE) {
            handle_event(&s, &event, &start, &enroll);
        }

        const bool connected = (s.bits & EVT_USB_CONNECTED) != 0;
        const bool reset_held = (s.bits & EVT_RESET_HELD) != 0;

        if (connected && !reset_held) {
            control_step(&s, start, enroll);
        } else {
            for (unsigned i = 0; i < 3; ++i) {
                s.wanted[i] = 0;
            }
        }

        publish(&s);
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SUPERVISOR_PERIOD_MS));
    }
}
