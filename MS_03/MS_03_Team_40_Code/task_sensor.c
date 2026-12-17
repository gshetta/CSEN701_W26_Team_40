/* Ultrasonic acquisition: IRQ timestamps, one deadline per measurement. */
#include "pico/stdlib.h"
#include "hardware/gpio.h"

#include "ultrasonic.h"
#include "rtos_app.h"
#include "system_config.h"

#define ECHO_WAIT_MS 32u
#define ECHO_WAIT_US (ECHO_WAIT_MS * 1000u)
#define MAX_EDGE_CHECKS (ECHO_QUEUE_LENGTH * 2u)

static void echo_isr(uint gpio, uint32_t events)
{
    if (gpio != ULTRASONIC_ECHO_PIN) {
        return;
    }
    const uint32_t edges = events & (GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL);
    if (edges != GPIO_IRQ_EDGE_RISE && edges != GPIO_IRQ_EDGE_FALL) {
        /* Both edges pending: their individual times cannot be recovered. */
        return;
    }

    uint32_t stamp = time_us_32() & ~1u;
    if (edges == GPIO_IRQ_EDGE_RISE) {
        stamp |= 1u;
    }
    BaseType_t woken = pdFALSE;
    if (xQueueSendFromISR(q_echo_edges, &stamp, &woken) != pdPASS) {
        /* Defer fault processing to tasks, never print from the ISR. */
        (void)xEventGroupSetBitsFromISR(eg_system, EVT_EVENT_OVERFLOW, &woken);
    }
    portYIELD_FROM_ISR(woken);
}

static bool wait_edge(bool rising, TickType_t started_tick,
                      uint32_t started_us, uint32_t *edge_us)
{
    const TickType_t budget = pdMS_TO_TICKS(ECHO_WAIT_MS);
    for (unsigned n = 0; n < MAX_EDGE_CHECKS; ++n) {
        TickType_t elapsed = (TickType_t)(xTaskGetTickCount() - started_tick);
        if (elapsed >= budget) {
            return false;
        }

        uint32_t stamp;
        if (xQueueReceive(q_echo_edges, &stamp, budget - elapsed) != pdTRUE) {
            return false;
        }
        if ((TickType_t)(xTaskGetTickCount() - started_tick) >= budget ||
            (uint32_t)(time_us_32() - started_us) >= ECHO_WAIT_US) {
            return false;
        }

        uint32_t timestamp = stamp & ~1u;
        if ((uint32_t)(timestamp - started_us) >= ECHO_WAIT_US) {
            continue;  /* stale edge from before this measurement */
        }
        if (((stamp & 1u) != 0u) == rising) {
            *edge_us = timestamp;
            return true;
        }
    }
    /* Excessive noise invalidates the sample instead of monopolising CPU. */
    return false;
}

static void publish(bool valid, uint32_t distance_mm)
{
    const distance_msg_t msg = {
        .valid = valid,
        .distance_mm = valid ? distance_mm : 0u,
        .stamp = xTaskGetTickCount()
    };
    xQueueOverwrite(mb_distance, &msg);
}

void vSensorTask(void *params)
{
    (void)params;
    ultrasonic_t sonar;
    ultrasonic_init(&sonar, ULTRASONIC_TRIGGER_PIN, ULTRASONIC_ECHO_PIN);
    gpio_set_irq_enabled_with_callback(
        ULTRASONIC_ECHO_PIN, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL,
        true, &echo_isr);

    TickType_t last_wake = xTaskGetTickCount();
    for (;;) {
        xQueueReset(q_echo_edges);
        TickType_t started_tick = xTaskGetTickCount();
        uint32_t started_us = time_us_32();
        uint32_t rise_us = 0;
        uint32_t fall_us = 0;
        uint32_t distance_mm = 0;
        bool valid = false;

        if (ultrasonic_trigger(&sonar) == ULTRASONIC_OK &&
            wait_edge(true, started_tick, started_us, &rise_us) &&
            wait_edge(false, started_tick, started_us, &fall_us)) {
            valid = ultrasonic_pulse_to_mm(fall_us - rise_us,
                                           &distance_mm) == ULTRASONIC_OK;
        }
        publish(valid, distance_mm);
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SENSOR_PERIOD_MS));
    }
}
