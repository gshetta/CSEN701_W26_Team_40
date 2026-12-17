/*
 * task_input.c - Input acquisition task (priority 4, 5 ms period).
 *
 * Owns the START, ENROLL (correct) and RESET (wrong) buttons, both joint
 * limit switches and both potentiometers.
 *  - Debounced button presses are sent as events to the supervisor.
 *  - Limit-switch and reset-held levels are published as event-group
 *    bits. Limit response includes debounce and task scheduling.
 *    Reset also has a latched request independent of the event queue.
 *  - Potentiometer readings are published in the mb_pots mailbox.
 */
#include "pico/stdlib.h"
#include "hardware/adc.h"

#include "button.h"
#include "potentiometer.h"
#include "rtos_app.h"
#include "system_config.h"

static void send_event(app_event_type_t type)
{
    const app_event_t event = {.type = type};
    if (xQueueSend(q_events, &event, 0) != pdPASS) {
        /* Stop and report overload instead of silently losing input. */
        xEventGroupSetBits(eg_system, EVT_EVENT_OVERFLOW);
    }
}

static void set_bit(EventBits_t bit, bool on)
{
    if (on) {
        xEventGroupSetBits(eg_system, bit);
    } else {
        xEventGroupClearBits(eg_system, bit);
    }
}

void vInputTask(void *params)
{
    (void)params;

    button_t start_btn;
    button_t enroll_btn;
    button_t reset_btn;
    button_t limits[2];
    potentiometer_t pots[2];

    button_init(&start_btn, START_BUTTON_PIN,
                START_BUTTON_ACTIVE_LOW, INPUT_DEBOUNCE_MS);
    button_init(&enroll_btn, ENROLL_PIN,
                ENROLL_ACTIVE_LOW, INPUT_DEBOUNCE_MS);
    button_init(&reset_btn, RESET_PIN,
                RESET_ACTIVE_LOW, INPUT_DEBOUNCE_MS);
    button_init(&limits[0], JOINT1_LIMIT_PIN,
                JOINT1_LIMIT_ACTIVE_LOW, INPUT_DEBOUNCE_MS);
    button_init(&limits[1], JOINT2_LIMIT_PIN,
                JOINT2_LIMIT_ACTIVE_LOW, INPUT_DEBOUNCE_MS);

    adc_init();
    potentiometer_init(&pots[0], JOINT1_POT_CHANNEL);
    potentiometer_init(&pots[1], JOINT2_POT_CHANNEL);

    TickType_t last_wake = xTaskGetTickCount();
    uint32_t last_pot_ms = 0;

    for (;;) {
        if (button_update(&start_btn)) {
            send_event(EV_START_PRESSED);
        }
        if (button_update(&enroll_btn)) {
            send_event(EV_ENROLL_PRESSED);
        }
        if (button_update(&reset_btn)) {
            /* A retained request cannot be lost to a full event queue. */
            xEventGroupSetBits(eg_system, EVT_RESET_PENDING);
        }
        (void)button_update(&limits[0]);
        (void)button_update(&limits[1]);

        /* Raw level stops motion promptly; the request is debounced. */
        const bool reset_level = gpio_get(RESET_PIN);
        set_bit(EVT_RESET_HELD,
                RESET_ACTIVE_LOW ? !reset_level : reset_level);
        set_bit(EVT_LIMIT1_PRESSED, button_is_pressed(&limits[0]));
        set_bit(EVT_LIMIT2_PRESSED, button_is_pressed(&limits[1]));

        uint32_t now = app_now_ms();
        if ((uint32_t)(now - last_pot_ms) >= POT_PERIOD_MS) {
            pots_msg_t reading;
            /* ADC is only used by this task, so no mutex is needed. */
            reading.raw[0] = potentiometer_read(&pots[0]);
            reading.raw[1] = potentiometer_read(&pots[1]);
            xQueueOverwrite(mb_pots, &reading);
            last_pot_ms = now;
        }

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(INPUT_PERIOD_MS));
    }
}
