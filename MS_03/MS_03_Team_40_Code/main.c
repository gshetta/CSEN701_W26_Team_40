/*
 * main.c - Team 40, Milestone 3
 * Theme 2, Project 4: Multi-Axis Gesture Authentication
 *
 * Creates the RTOS objects and tasks, then starts the FreeRTOS schedulzxer.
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
QueueHandle_t q_usb_tx;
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
    usb_tx_msg_t message;
    va_list args;
    va_start(args, format);
    int length = vsnprintf(message.text, sizeof(message.text), format, args);
    va_end(args);

    if (length < 0 || (size_t)length >= sizeof(message.text) ||
        xQueueSend(q_usb_tx, &message, 0) != pdPASS) {
        /* No partial protocol lines and no silent essential-message loss. */
        xEventGroupSetBits(eg_system, EVT_EVENT_OVERFLOW);
    }
}

static void emergency_stop(void);

static void create_objects(void)
{
    q_events = xQueueCreate(EVENT_QUEUE_LENGTH, sizeof(app_event_t));
    q_usb_tx = xQueueCreate(USB_TX_QUEUE_LENGTH, sizeof(usb_tx_msg_t));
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

    if (!q_events || !q_usb_tx || !q_buzzer || !q_echo_edges ||
        !mb_distance || !mb_vision || !mb_pots || !mb_motor_cmd ||
        !mb_motor_state || !mb_status || !m_usb || !m_lcd ||
        !sem_display_refresh || !eg_system) {
        emergency_stop();
    }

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

/* No RTOS services or formatted output are used in this stop path. */
static void emergency_stop(void)
{
    taskDISABLE_INTERRUPTS();

    const unsigned enables[] = {
        JOINT1_MOTOR_ENABLE_PIN,
        JOINT2_MOTOR_ENABLE_PIN,
        REWARD_MOTOR_ENABLE_PIN
    };
    for (unsigned i = 0; i < 3; ++i) {
        /* Override the physical pin even if PWM is still running. */
        gpio_set_outover(enables[i], GPIO_OVERRIDE_LOW);
        gpio_set_oeover(enables[i], GPIO_OVERRIDE_HIGH);
    }
    gpio_set_outover(BUZZER_CONTROL_PIN,
                    BUZZER_ACTIVE_HIGH ? GPIO_OVERRIDE_LOW
                                       : GPIO_OVERRIDE_HIGH);
    gpio_set_oeover(BUZZER_CONTROL_PIN, GPIO_OVERRIDE_HIGH);

    for (;;) {
        tight_loop_contents();
    }
}

int main(void)
{
    /* Keep the three driver enables LOW before creating RTOS objects. */
    const unsigned enables[] = {
        JOINT1_MOTOR_ENABLE_PIN,
        JOINT2_MOTOR_ENABLE_PIN,
        REWARD_MOTOR_ENABLE_PIN
    };
    for (unsigned i = 0; i < 3; ++i) {
        gpio_init(enables[i]);
        gpio_put(enables[i], 0);
        gpio_set_dir(enables[i], GPIO_OUT);
    }

    stdio_init_all();
    create_objects();

    if (xTaskCreate(vActuatorTask, "actuator", TASK_STACK_ACTUATOR,
                    NULL, TASK_PRIO_ACTUATOR, NULL) != pdPASS ||
        xTaskCreate(vInputTask, "input", TASK_STACK_INPUT,
                    NULL, TASK_PRIO_INPUT, NULL) != pdPASS ||
        xTaskCreate(vSupervisorTask, "supervisor", TASK_STACK_SUPERVISOR,
                    NULL, TASK_PRIO_SUPERVISOR, NULL) != pdPASS ||
        xTaskCreate(vSensorTask, "sensor", TASK_STACK_SENSOR,
                    NULL, TASK_PRIO_SENSOR, NULL) != pdPASS ||
        xTaskCreate(vCommTask, "comm", TASK_STACK_COMM,
                    NULL, TASK_PRIO_COMM, NULL) != pdPASS ||
        xTaskCreate(vDisplayTask, "display", TASK_STACK_DISPLAY,
                    NULL, TASK_PRIO_DISPLAY, NULL) != pdPASS) {
        emergency_stop();
    }

    vTaskStartScheduler();
    emergency_stop();
    return 0;
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;
    emergency_stop();
}

void vApplicationMallocFailedHook(void)
{
    emergency_stop();
}
