/*
 * task_input.c - Input acquisition task (priority 4, 5 ms period).
 *
 * Owns the START, ENROLL (correct) and RESET (wrong) buttons, all six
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
    button_t limits[6];
    potentiometer_t pots[2];

    button_init(&start_btn, START_BUTTON_PIN,
                START_BUTTON_ACTIVE_LOW, INPUT_DEBOUNCE_MS);
    button_init(&enroll_btn, ENROLL_PIN,
                ENROLL_ACTIVE_LOW, INPUT_DEBOUNCE_MS);
    button_init(&reset_btn, RESET_PIN,
                RESET_ACTIVE_LOW, INPUT_DEBOUNCE_MS);
    button_init(&limits[0], J1_OPEN_LIMIT_PIN,
                J1_OPEN_ACTIVE_LOW, INPUT_DEBOUNCE_MS);
    button_init(&limits[1], J1_CLOSE_LIMIT_PIN,
                J1_CLOSE_ACTIVE_LOW, INPUT_DEBOUNCE_MS);
    button_init(&limits[2], J2_OPEN_LIMIT_PIN,
                J2_OPEN_ACTIVE_LOW, INPUT_DEBOUNCE_MS);
    button_init(&limits[3], J2_CLOSE_LIMIT_PIN,
                J2_CLOSE_ACTIVE_LOW, INPUT_DEBOUNCE_MS);
    button_init(&limits[4], REWARD_OPEN_LIMIT_PIN,
                REWARD_OPEN_ACTIVE_LOW, INPUT_DEBOUNCE_MS);
    button_init(&limits[5], REWARD_CLOSE_LIMIT_PIN,
                REWARD_CLOSE_ACTIVE_LOW, INPUT_DEBOUNCE_MS);

    adc_init();
    potentiometer_init(&pots[0], JOINT1_POT_CHANNEL);
    potentiometer_init(&pots[1], JOINT2_POT_CHANNEL);

    TickType_t last_wake = xTaskGetTickCount();
    uint32_t last_pot_ms = 0;
    uint32_t last_diag_ms = app_now_ms();

    for (;;) {
        if (button_update(&start_btn)) {
            if (xEventGroupGetBits(eg_system) & EVT_USB_CONNECTED) {
                usb_printf("DBG,EVENT,EV_START_PRESSED\n");
            }
            send_event(EV_START_PRESSED);
        }
        if (button_update(&enroll_btn)) {
            if (xEventGroupGetBits(eg_system) & EVT_USB_CONNECTED) {
                usb_printf("DBG,EVENT,EV_ENROLL_PRESSED\n");
            }
            send_event(EV_ENROLL_PRESSED);
        }
        if (button_update(&reset_btn)) {
            /* A retained request cannot be lost to a full event queue. */
            xEventGroupSetBits(eg_system, EVT_RESET_PENDING);
            if (xEventGroupGetBits(eg_system) & EVT_USB_CONNECTED) {
                usb_printf("DBG,EVENT,EVT_RESET_PENDING_SET\n");
            }
        }
        for (unsigned i = 0; i < 6; ++i) {
            (void)button_update(&limits[i]);
        }

        /* Raw level stops motion promptly; the request is debounced. */
        const bool reset_level = gpio_get(RESET_PIN);
        set_bit(EVT_RESET_HELD,
                RESET_ACTIVE_LOW ? !reset_level : reset_level);
        set_bit(EVT_J1_OPEN, button_is_pressed(&limits[0]));
        set_bit(EVT_J1_CLOSE, button_is_pressed(&limits[1]));
        set_bit(EVT_J2_OPEN, button_is_pressed(&limits[2]));
        set_bit(EVT_J2_CLOSE, button_is_pressed(&limits[3]));
        set_bit(EVT_REWARD_OPEN, button_is_pressed(&limits[4]));
        set_bit(EVT_REWARD_CLOSE, button_is_pressed(&limits[5]));
        xEventGroupSetBits(eg_system, EVT_LIMITS_READY);

        uint32_t now = app_now_ms();
        if ((uint32_t)(now - last_diag_ms) >= 1000u) {
            if (xEventGroupGetBits(eg_system) & EVT_USB_CONNECTED) {
                usb_printf("DBG,BUTTONS,START_RAW=%u,START_PRESSED=%u,"
                           "ENROLL_RAW=%u,ENROLL_PRESSED=%u,"
                           "RESET_RAW=%u,RESET_PRESSED=%u\n",
                           (unsigned)gpio_get(START_BUTTON_PIN),
                           (unsigned)button_is_pressed(&start_btn),
                           (unsigned)gpio_get(ENROLL_PIN),
                           (unsigned)button_is_pressed(&enroll_btn),
                           (unsigned)gpio_get(RESET_PIN),
                           (unsigned)button_is_pressed(&reset_btn));
            }
            last_diag_ms = now;
        }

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
