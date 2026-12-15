/*
 * main.c - Team 40, Milestone 3
 * Theme 2, Project 4: Multi-Axis Gesture Authentication
 *
 * Creates the RTOS objects and tasks, then starts the FreeRTOS scheduler.
 * Hardware for each subsystem is initialised by the task that owns it.
 *
 * Task overview (see system_config.h for priority/stack/period reasons):
 *
 *   vInputTask      (P4,   5 ms) buttons, limit switches, potentiometers
 *   vSensorTask     (P3, 100 ms) ultrasonic distance (echo timed by IRQ)
 *   vSupervisorTask (P3,  20 ms) state machine (Stateflow chart logic)
 *   vActuatorTask   (P5,  10 ms) DC motors + buzzer, limit-switch safety
 *   vCommTask       (P2,   5 ms) USB serial with laptop AI, telemetry
 *   vDisplayTask    (P1, 250 ms) LCD1602 user feedback
 *
 * Parallel activities (sensing, motor control, display, laptop link)
 * run as separate tasks. Ordered behaviour (stages/states) is enforced
 * only by the supervisor's state machine.
 */
#include <stdarg.h>
#include <stdio.h>

#include "pico/stdlib.h"

#include "rtos_app.h"
#include "system_config.h"

const char *const app_state_names[ST_COUNT] = {
    [ST_IDLE] = "IDLE",
    [ST_SCANNING] = "SCANNING",
    [ST_CONFIRM] = "CONFIRM",
    [ST_WAIT_DISTANCE] = "WAIT_DISTANCE",
    [ST_HOMING] = "HOMING",
    [ST_MANUAL] = "MANUAL",
    [ST_STAGE_COMPLETE] = "STAGE_COMPLETE",
    [ST_REWARD] = "REWARD",
    [ST_COMPLETE] = "COMPLETE",
    [ST_FAULT] = "FAULT"
};

QueueHandle_t q_events;
QueueHandle_t q_buzzer;
QueueHandle_t q_echo_edges;
QueueHandle_t mb_distance;
QueueHandle_t mb_vision;
QueueHandle_t mb_pots;
QueueHandle_t mb_motor_cmd;
QueueHandle_t mb_motor_state;
QueueHandle_t mb_status;

SemaphoreHandle_t m_usb;
SemaphoreHandle_t m_lcd;
SemaphoreHandle_t sem_display_refresh;

EventGroupHandle_t eg_system;

void usb_printf(const char *format, ...)
{
    if (xSemaphoreTake(m_usb, pdMS_TO_TICKS(20)) != pdTRUE) {
        return;     /* never block a control task on the USB port */
    }
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    xSemaphoreGive(m_usb);
}

static void create_objects(void)
{
    q_events = xQueueCreate(EVENT_QUEUE_LENGTH, sizeof(app_event_t));
    q_buzzer = xQueueCreate(BUZZER_QUEUE_LENGTH, sizeof(uint16_t));
    q_echo_edges = xQueueCreate(ECHO_QUEUE_LENGTH, sizeof(uint32_t));

    mb_distance = xQueueCreate(1, sizeof(distance_msg_t));
    mb_vision = xQueueCreate(1, sizeof(vision_msg_t));
    mb_pots = xQueueCreate(1, sizeof(pots_msg_t));
    mb_motor_cmd = xQueueCreate(1, sizeof(motor_cmd_msg_t));
    mb_motor_state = xQueueCreate(1, sizeof(motor_state_msg_t));
    mb_status = xQueueCreate(1, sizeof(status_msg_t));

    m_usb = xSemaphoreCreateMutex();
    m_lcd = xSemaphoreCreateMutex();
    sem_display_refresh = xSemaphoreCreateBinary();

    eg_system = xEventGroupCreate();

    configASSERT(q_events && q_buzzer && q_echo_edges);
    configASSERT(mb_distance && mb_vision && mb_pots);
    configASSERT(mb_motor_cmd && mb_motor_state && mb_status);
    configASSERT(m_usb && m_lcd && sem_display_refresh && eg_system);

    /* Safe initial mailbox contents. */
    const distance_msg_t distance = {0};
    const vision_msg_t vision = {0};
    const pots_msg_t pots = {{2048u, 2048u}};
    const motor_cmd_msg_t command = {{0, 0, 0}};
    const motor_state_msg_t motor_state = {{0, 0, 0}};
    const status_msg_t status = {.state = ST_IDLE, .stage = 1};
    xQueueOverwrite(mb_distance, &distance);
    xQueueOverwrite(mb_vision, &vision);
    xQueueOverwrite(mb_pots, &pots);
    xQueueOverwrite(mb_motor_cmd, &command);
    xQueueOverwrite(mb_motor_state, &motor_state);
    xQueueOverwrite(mb_status, &status);
}

int main(void)
{
    stdio_init_all();
    create_objects();

    BaseType_t ok = pdPASS;
    ok &= xTaskCreate(vActuatorTask, "actuator", TASK_STACK_ACTUATOR,
                      NULL, TASK_PRIO_ACTUATOR, NULL);
    ok &= xTaskCreate(vInputTask, "input", TASK_STACK_INPUT,
                      NULL, TASK_PRIO_INPUT, NULL);
    ok &= xTaskCreate(vSupervisorTask, "supervisor", TASK_STACK_SUPERVISOR,
                      NULL, TASK_PRIO_SUPERVISOR, NULL);
    ok &= xTaskCreate(vSensorTask, "sensor", TASK_STACK_SENSOR,
                      NULL, TASK_PRIO_SENSOR, NULL);
    ok &= xTaskCreate(vCommTask, "comm", TASK_STACK_COMM,
                      NULL, TASK_PRIO_COMM, NULL);
    ok &= xTaskCreate(vDisplayTask, "display", TASK_STACK_DISPLAY,
                      NULL, TASK_PRIO_DISPLAY, NULL);
    configASSERT(ok == pdPASS);

    vTaskStartScheduler();

    /* Only reached if there was not enough heap for the idle task. */
    while (true) {
        tight_loop_contents();
    }
}

/* ------------------------------------------------------------------ */
/* FreeRTOS hooks.                                                     */
/* ------------------------------------------------------------------ */
void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;
    taskDISABLE_INTERRUPTS();
    /* Motors are on PWM: a hard stop here would need direct register
     * access; halting is the safest option without a running scheduler. */
    while (true) {
        tight_loop_contents();
    }
}

void vApplicationMallocFailedHook(void)
{
    taskDISABLE_INTERRUPTS();
    while (true) {
        tight_loop_contents();
    }
}
