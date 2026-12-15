/*
 * task_display.c - LCD user feedback task (priority 1, 250 ms period).
 *
 * The only task that writes to the LCD1602. The I2C bus and LCD are
 * protected by the m_lcd mutex. The task blocks on sem_display_refresh
 * with a 250 ms timeout: it refreshes immediately when the supervisor
 * changes state, and otherwise every 250 ms for live values.
 * LCD health is published as the EVT_LCD_OK event-group bit.
 */
#include <stdio.h>
#include <stdlib.h>

#include "pico/stdlib.h"
#include "hardware/i2c.h"

#include "lcd.h"
#include "rtos_app.h"
#include "system_config.h"

static bool lcd_ok;

static void lcd_lines(const char *first, const char *second)
{
    if (!lcd_ok) {
        return;
    }
    if (xSemaphoreTake(m_lcd, pdMS_TO_TICKS(50)) != pdTRUE) {
        return;
    }
    const bool written =
        LCD_WriteLine(0, first) && LCD_WriteLine(1, second);
    xSemaphoreGive(m_lcd);

    if (!written) {
        lcd_ok = false;
        xEventGroupClearBits(eg_system, EVT_LCD_OK);
        usb_printf("ERROR,LCD write failed\n");
    }
}

static void show(const status_msg_t *s)
{
    static const char *const fixed[ST_COUNT][2] = {
        [ST_IDLE] = {"TEAM40 READY", "Press START"},
        [ST_STAGE_COMPLETE] = {"TARGET REACHED!", "Next stage..."},
        [ST_REWARD] = {"TARGET REACHED!", "REWARD UNLOCKED"},
        [ST_COMPLETE] = {"COMPLETE", "RESET to restart"},
        [ST_FAULT] = {"FAULT: STOPPED", "Check PC; RESET"}
    };
    if (fixed[s->state][0] != NULL) {
        lcd_lines(fixed[s->state][0], fixed[s->state][1]);
        return;
    }

    char first[48];
    char second[48];
    snprintf(first, sizeof(first), "S%u %s",
             s->stage, app_state_names[s->state]);
    second[0] = '\0';

    switch (s->state) {
        case ST_SCANNING:
            snprintf(second, sizeof(second), "Raise %u fingers",
                     s->required_count);
            break;
        case ST_CONFIRM:
            if (s->scan_valid) {
                snprintf(first, sizeof(first), "Detected: %u",
                         s->scanned_count);
            } else {
                snprintf(first, sizeof(first), "Scan invalid");
            }
            snprintf(second, sizeof(second), "ENROLL=Confirm");
            break;
        case ST_WAIT_DISTANCE:
            snprintf(first, sizeof(first), "Tgt dist: %dcm",
                     TARGET_DISTANCE_MM / 10);
            if (s->distance_valid) {
                snprintf(second, sizeof(second), "Now: %lu.%lucm",
                         (unsigned long)(s->distance_mm / 10),
                         (unsigned long)(s->distance_mm % 10));
            } else {
                snprintf(second, sizeof(second), "No valid echo");
            }
            break;
        case ST_HOMING:
            snprintf(second, sizeof(second), "J1:%s J2:%s",
                     s->homed[0] ? "OK" : "GO",
                     s->homed[1] ? "OK" : "GO");
            break;
        case ST_MANUAL:
            snprintf(first, sizeof(first), "D:%lucm H:%lu.%lu",
                     (unsigned long)(s->distance_mm / 10),
                     (unsigned long)(s->hold_ms / 1000u),
                     (unsigned long)((s->hold_ms % 1000u) / 100u));
            if (s->angles_valid) {
                char angles[2][12];
                for (unsigned i = 0; i < 2; ++i) {
                    const unsigned value = (unsigned)labs(s->angle_cd[i]);
                    snprintf(angles[i], sizeof(angles[i]), "%s%u.%u",
                             s->angle_cd[i] < 0 ? "-" : "",
                             value / 100, (value % 100) / 10);
                }
                snprintf(second, sizeof(second), "C:%s %s",
                         angles[0], angles[1]);
            } else {
                snprintf(second, sizeof(second), "Markers missing");
            }
            break;
        default:
            break;
    }
    lcd_lines(first, second);
}

void vDisplayTask(void *params)
{
    (void)params;

    xSemaphoreTake(m_lcd, portMAX_DELAY);
    i2c_init(i2c0, 100000);
    gpio_set_function(LCD_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(LCD_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(LCD_SDA_PIN);
    gpio_pull_up(LCD_SCL_PIN);
    lcd_ok = LCD_Init(i2c0, LCD_I2C_ADDRESS);
    xSemaphoreGive(m_lcd);

    if (lcd_ok) {
        xEventGroupSetBits(eg_system, EVT_LCD_OK);
    }

    for (;;) {
        /* Wake on a state change, or every 250 ms for live values. */
        (void)xSemaphoreTake(sem_display_refresh,
                             pdMS_TO_TICKS(DISPLAY_PERIOD_MS));
        status_msg_t status;
        (void)xQueuePeek(mb_status, &status, 0);
        show(&status);
    }
}
