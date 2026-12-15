/*
 * task_comm.c - Laptop communication task (priority 2, 5 ms period).
 *
 * Link to the laptop AI (vision_bridge.py) over USB CDC serial,
 * using the same line protocol as Milestone 2:
 *   Laptop -> Pico:  V,<valid>,<a1_cd>,<a2_cd>   arm angles (~30 Hz)
 *                    COUNT,<token>,<valid>,<n>    finger-count result
 *                    RESET / HELLO
 *   Pico -> Laptop:  READY,TEAM40 / STATE,... / SCAN,<token> /
 *                    ERROR,... / T,... telemetry every 100 ms
 *
 * V lines update the mb_vision mailbox. COUNT/RESET/HELLO become events
 * for the supervisor, which decides whether they are valid in the
 * current state. Invalid or oversized lines are discarded (edge cases).
 * All output goes through usb_printf(), protected by the m_usb mutex.
 */
#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"

#include "rtos_app.h"
#include "system_config.h"

static char rx[128];
static unsigned rx_len;
static bool rx_overflow;

static void send_event(const app_event_t *event)
{
    (void)xQueueSend(q_events, event, pdMS_TO_TICKS(5));
}

static void parse_line(const char *line)
{
    unsigned id;
    int valid;
    int count;
    int a;
    int b;
    char extra;

    if (sscanf(line, "V,%d,%d,%d%c", &valid, &a, &b, &extra) == 3 &&
        (valid == 0 || valid == 1) &&
        a >= -18000 && a <= 18000 &&
        b >= -18000 && b <= 18000) {
        const vision_msg_t msg = {
            .seen = true,
            .angles_valid = valid == 1,
            .angle_cd = {a, b},
            .stamp = xTaskGetTickCount()
        };
        xQueueOverwrite(mb_vision, &msg);
    } else if (sscanf(line, "COUNT,%u,%d,%d%c",
                      &id, &valid, &count, &extra) == 3 &&
               (valid == 0 || valid == 1) &&
               count >= 0 && count <= 5) {
        const app_event_t event = {
            .type = EV_SCAN_RESULT,
            .token = (uint16_t)id,
            .valid = (uint8_t)valid,
            .count = (uint8_t)count
        };
        send_event(&event);
    } else if (strcmp(line, "RESET") == 0) {
        const app_event_t event = {.type = EV_LAPTOP_RESET};
        send_event(&event);
    } else if (strcmp(line, "HELLO") == 0) {
        /* A reconnect must not reuse old vision data. */
        const vision_msg_t cleared = {0};
        xQueueOverwrite(mb_vision, &cleared);
        const app_event_t event = {.type = EV_LAPTOP_HELLO};
        send_event(&event);
    }
    /* Anything else is ignored. */
}

static void read_serial(void)
{
    int character;
    for (unsigned n = 0;
         n < 256 &&
         (character = getchar_timeout_us(0)) != PICO_ERROR_TIMEOUT;
         ++n) {
        if (character == '\n') {
            if (!rx_overflow) {
                rx[rx_len] = '\0';
                parse_line(rx);
            }
            rx_len = 0;
            rx_overflow = false;
        } else if (character != '\r') {
            if (rx_len < sizeof(rx) - 1) {
                rx[rx_len++] = (char)character;
            } else {
                rx_overflow = true;
            }
        }
    }
}

static void send_telemetry(uint32_t now)
{
    status_msg_t s;
    motor_state_msg_t m;
    (void)xQueuePeek(mb_status, &s, 0);
    (void)xQueuePeek(mb_motor_state, &m, 0);

    usb_printf("T,%lu,%s,%u,%lu,%d,%ld,%ld,%d,%d,%d,%d,%d,%d,%lu\n",
               (unsigned long)now,
               app_state_names[s.state],
               s.stage,
               (unsigned long)s.distance_mm,
               s.distance_valid,
               (long)s.angle_cd[0],
               (long)s.angle_cd[1],
               s.angles_valid,
               s.required_count * 1000,
               s.required_count * 2000,
               m.applied[0],
               m.applied[1],
               m.applied[2],
               (unsigned long)s.hold_ms);
}

void vCommTask(void *params)
{
    (void)params;

    bool was_connected = false;
    uint32_t last_telemetry = 0;
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        const bool connected = stdio_usb_connected();

        if (connected != was_connected) {
            if (connected) {
                xEventGroupSetBits(eg_system, EVT_USB_CONNECTED);
                usb_printf("READY,TEAM40\n");
            } else {
                xEventGroupClearBits(eg_system, EVT_USB_CONNECTED);
                const vision_msg_t cleared = {0};
                xQueueOverwrite(mb_vision, &cleared);
                rx_len = 0;
                rx_overflow = false;
            }
            const app_event_t event = {
                .type = connected ? EV_USB_CONNECTED : EV_USB_DISCONNECTED
            };
            send_event(&event);
            was_connected = connected;
        }

        if (connected) {
            read_serial();
            const uint32_t now = app_now_ms();
            if ((uint32_t)(now - last_telemetry) >= TELEMETRY_PERIOD_MS) {
                send_telemetry(now);
                last_telemetry = now;
            }
        }

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(COMM_PERIOD_MS));
    }
}
