/* USB CDC owner task. Other tasks enqueue lines through usb_printf().
 * Vision updates use a mailbox; critical overload is latched as a fault.
 * SCAN is retried with the same token until a result changes the state.
 */
#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"
#include "pico/stdio.h"
#include "pico/stdio_usb.h"

#include "rtos_app.h"
#include "system_config.h"

static char rx[128];
static unsigned rx_len;
static bool rx_overflow;

static void send_event(const app_event_t *event)
{
    if (xQueueSend(q_events, event, 0) != pdPASS) {
        xEventGroupSetBits(eg_system, EVT_EVENT_OVERFLOW);
    }
}

static void write_line(const char *text)
{
    /* Only this task writes USB. CMake limits a blocked USB write. */
    stdio_put_string(text, (int)strlen(text), false, false);
}

static void reset_link(void)
{
    /* Set stop interlock BEFORE changing data or connection flags. */
    xEventGroupSetBits(eg_system, EVT_LINK_RESET);
    const vision_msg_t cleared = {0};
    xQueueOverwrite(mb_vision, &cleared);
    xQueueReset(q_usb_tx);       /* discard messages from the old session */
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
               id <= UINT16_MAX &&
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
        reset_link();
        write_line("DBG,RESET_RECEIVED\n");
    } else if (strcmp(line, "HELLO") == 0) {
        reset_link();
        write_line("DBG,HELLO_RECEIVED\n");
        write_line("READY,TEAM40\n");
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

    char line[USB_TX_LINE_SIZE];
    int length = snprintf(line, sizeof(line), "T,%lu,%s,%u,%lu,%d,%ld,%ld,%d,%d,%d,%d,%d,%d,%lu\n",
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
    if (length > 0 && (size_t)length < sizeof(line)) {
        write_line(line);
    }
}

void vCommTask(void *params)
{
    (void)params;

    bool was_connected = false;
    bool disconnect_report_pending = false;
    uint32_t last_telemetry = 0;
    uint32_t last_scan_send = 0;
    uint16_t sent_token = 0;
    bool scanning = false;
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        const bool connected = stdio_usb_connected();

        if (connected != was_connected) {
            reset_link();
            rx_len = 0;
            rx_overflow = false;
            scanning = false;
            if (connected) {
                if (disconnect_report_pending) {
                    write_line("DBG,USB_CONNECTION,DISCONNECTED\n");
                    disconnect_report_pending = false;
                }
                write_line("DBG,USB_CONNECTION,CONNECTED\n");
                xEventGroupSetBits(eg_system, EVT_USB_CONNECTED);
                write_line("READY,TEAM40\n");
            } else {
                disconnect_report_pending = true;
                xEventGroupClearBits(eg_system, EVT_USB_CONNECTED);
            }
            was_connected = connected;
        }

        if (connected) {
            read_serial();

            /* Bound TX work so incoming heartbeats are serviced often. */
            usb_tx_msg_t outgoing;
            for (unsigned n = 0; n < 4; ++n) {
                if (xQueueReceive(q_usb_tx, &outgoing, 0) != pdTRUE) {
                    break;
                }
                write_line(outgoing.text);
            }

            const uint32_t now = app_now_ms();
            status_msg_t status;
            (void)xQueuePeek(mb_status, &status, 0);
            EventBits_t bits = xEventGroupGetBits(eg_system);
            if (status.state == ST_SCANNING &&
                !(bits & (EVT_LINK_RESET | EVT_RESET_PENDING |
                          EVT_EVENT_OVERFLOW))) {
                if (!scanning || sent_token != status.scan_token ||
                    (uint32_t)(now - last_scan_send) >= 1000u) {
                    char request[32];
                    snprintf(request, sizeof(request), "SCAN,%u\n",
                             (unsigned)status.scan_token);
                    write_line(request);
                    sent_token = status.scan_token;
                    last_scan_send = now;
                }
                scanning = true;
            } else {
                scanning = false;
            }

            if ((uint32_t)(now - last_telemetry) >= TELEMETRY_PERIOD_MS) {
                send_telemetry(now);
                last_telemetry = now;
            }
        }

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(COMM_PERIOD_MS));
    }
}
