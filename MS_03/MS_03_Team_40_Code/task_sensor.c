/*
 * task_sensor.c - Ultrasonic distance task (priority 3, 100 ms period).
 *
 * Milestone 2 timed the echo with two busy-wait loops (up to 30 ms of
 * CPU). Here the ECHO pin raises a GPIO interrupt on both edges. The ISR
 * only reads the microsecond timer and queues the timestamp
 * (xQueueSendFromISR), so it stays a few instructions long. The task
 * blocks on that queue with a timeout and computes the distance.
 */
#include "pico/stdlib.h"
#include "hardware/gpio.h"

#include "ultrasonic.h"
#include "rtos_app.h"
#include "system_config.h"

/* Max echo for 4 m is ~23 ms; 30 ms timeout plus one tick of margin. */
#define ECHO_WAIT_MS 32u

static void echo_isr(uint gpio, uint32_t events)
{
    if (gpio != ULTRASONIC_ECHO_PIN) {
        return;
    }
    /* Bit 0 of the stored value marks the edge type, the rest is time. */
    uint32_t stamp = time_us_32() & ~1u;
    if (events & GPIO_IRQ_EDGE_RISE) {
        stamp |= 1u;
    }
    BaseType_t woken = pdFALSE;
    (void)xQueueSendFromISR(q_echo_edges, &stamp, &woken);
    portYIELD_FROM_ISR(woken);
}

static bool wait_edge(bool rising, uint32_t *time_us)
{
    uint32_t stamp;
    while (xQueueReceive(q_echo_edges, &stamp,
                         pdMS_TO_TICKS(ECHO_WAIT_MS)) == pdTRUE) {
        if (((stamp & 1u) != 0u) == rising) {
            *time_us = stamp & ~1u;
            return true;
        }
        /* Wrong edge (noise): keep waiting for the right one. */
    }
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
        ULTRASONIC_ECHO_PIN,
        GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL,
        true,
        &echo_isr);

    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        xQueueReset(q_echo_edges);

        uint32_t rise_us = 0;
        uint32_t fall_us = 0;
        uint32_t distance_mm = 0;
        bool valid = false;

        if (ultrasonic_trigger(&sonar) == ULTRASONIC_OK &&
            wait_edge(true, &rise_us) &&
            wait_edge(false, &fall_us)) {
            valid = ultrasonic_pulse_to_mm(fall_us - rise_us,
                                           &distance_mm) == ULTRASONIC_OK;
        }
        publish(valid, distance_mm);

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SENSOR_PERIOD_MS));
    }
}
