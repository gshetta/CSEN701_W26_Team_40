/*
 * rtos_app.h - Team 40, Milestone 3
 *
 * Shared RTOS objects, message types and task entry points.
 *
 * Inter-task communication rules (no unprotected shared globals):
 *  - Events (button presses, laptop commands) go to the supervisor
 *    through the q_events queue.
 *  - Latest-value data (distance, vision angles, pots, motor commands,
 *    system status) is passed through length-1 "mailbox" queues written
 *    with xQueueOverwrite() and read with xQueuePeek().
 *  - Buzzer requests go to the actuator task through q_buzzer.
 *  - Ultrasonic echo edge timestamps go from the GPIO ISR to the sensor
 *    task through q_echo_edges (ISR only timestamps and queues).
 *  - Only the comm task writes USB; other tasks enqueue complete lines.
 *  - The LCD/I2C bus uses m_lcd.
 *  - Global flags (USB connected, LCD ok, limit switches, reset held)
 *    live in the eg_system event group.
 */
#ifndef RTOS_APP_H
#define RTOS_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "event_groups.h"

/* ------------------------------------------------------------------ */
/* State machine states (same as the Stateflow chart / Milestone 2).   */
/* ------------------------------------------------------------------ */
typedef enum {
    ST_IDLE,
    ST_SCANNING,
    ST_CONFIRM,
    ST_WAIT_DISTANCE,
    ST_HOMING,
    ST_MANUAL,
    ST_STAGE_COMPLETE,
    ST_REWARD,
    ST_COMPLETE,
    ST_FAULT,
    ST_COUNT
} app_state_t;

extern const char *const app_state_names[ST_COUNT];

/* ------------------------------------------------------------------ */
/* Events for the supervisor (q_events).                               */
/* ------------------------------------------------------------------ */
typedef enum {
    EV_START_PRESSED,
    EV_ENROLL_PRESSED,
    EV_RESET_PRESSED,       /* reset button pressed (edge)            */
    EV_SCAN_RESULT,         /* COUNT,<token>,<valid>,<count> received  */
    EV_LAPTOP_RESET,        /* RESET line from laptop                  */
    EV_LAPTOP_HELLO,        /* HELLO line from laptop (reconnect)      */
    EV_USB_CONNECTED,
    EV_USB_DISCONNECTED
} app_event_type_t;

typedef struct {
    app_event_type_t type;
    uint16_t token;
    uint8_t valid;
    uint8_t count;
} app_event_t;

/* ------------------------------------------------------------------ */
/* Mailbox payloads.                                                   */
/* ------------------------------------------------------------------ */
typedef struct {
    bool valid;
    uint32_t distance_mm;
    TickType_t stamp;           /* tick of the measurement            */
} distance_msg_t;

typedef struct {
    bool seen;                  /* false until first V line           */
    bool angles_valid;
    int32_t angle_cd[2];        /* hundredths of a degree             */
    TickType_t stamp;
} vision_msg_t;

typedef struct {
    uint16_t raw[2];            /* potentiometer ADC readings         */
} pots_msg_t;

typedef struct {
    int8_t wanted[3];           /* joint1, joint2, reward: -100..100  */
} motor_cmd_msg_t;

typedef struct {
    int8_t applied[3];          /* what the motors are really doing   */
} motor_state_msg_t;

typedef struct {
    app_state_t state;
    uint8_t stage;
    bool scan_valid;
    uint8_t scanned_count;
    uint8_t required_count;
    bool homed[2];
    bool distance_valid;
    uint32_t distance_mm;
    bool angles_valid;          /* valid and fresh                    */
    int32_t angle_cd[2];
    bool hold_timing;
    uint32_t hold_ms;
    uint16_t scan_token;
} status_msg_t;

#define USB_TX_LINE_SIZE 160u
#define USB_TX_QUEUE_LENGTH 16u
typedef struct {
    char text[USB_TX_LINE_SIZE];
} usb_tx_msg_t;

/* ------------------------------------------------------------------ */
/* Event group bits (eg_system).                                       */
/* ------------------------------------------------------------------ */
#define EVT_USB_CONNECTED   (1u << 0)
#define EVT_LCD_OK          (1u << 1)
#define EVT_J1_OPEN (1u << 2)
#define EVT_J1_CLOSE (1u << 3)
#define EVT_J2_OPEN (1u << 8)
#define EVT_J2_CLOSE (1u << 9)
#define EVT_REWARD_OPEN (1u << 10)
#define EVT_REWARD_CLOSE (1u << 11)
#define EVT_LIMITS_READY (1u << 12)
#define EVT_RESET_HELD      (1u << 4)
/* Latched until the supervisor has published stopped motor commands. */
#define EVT_RESET_PENDING   (1u << 5)
#define EVT_EVENT_OVERFLOW  (1u << 6)
#define EVT_LINK_RESET      (1u << 7)

/* ------------------------------------------------------------------ */
/* RTOS objects (created in main.c before the scheduler starts).       */
/* ------------------------------------------------------------------ */
extern QueueHandle_t q_events;
extern QueueHandle_t q_usb_tx;
extern QueueHandle_t q_buzzer;
extern QueueHandle_t q_echo_edges;
extern QueueHandle_t mb_distance;
extern QueueHandle_t mb_vision;
extern QueueHandle_t mb_pots;
extern QueueHandle_t mb_motor_cmd;
extern QueueHandle_t mb_motor_state;
extern QueueHandle_t mb_status;

extern SemaphoreHandle_t m_usb;
extern SemaphoreHandle_t m_lcd;
extern SemaphoreHandle_t sem_display_refresh;

extern EventGroupHandle_t eg_system;

/* ------------------------------------------------------------------ */
/* Helpers.                                                            */
/* ------------------------------------------------------------------ */

/* Milliseconds since the scheduler started (1 kHz tick). */
static inline uint32_t app_now_ms(void)
{
    return (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
}

/* Enqueue a complete USB line without waiting for the serial port. */
void usb_printf(const char *format, ...);

/* ------------------------------------------------------------------ */
/* Task entry points.                                                  */
/* ------------------------------------------------------------------ */
void vInputTask(void *params);
void vSensorTask(void *params);
void vCommTask(void *params);
void vSupervisorTask(void *params);
void vActuatorTask(void *params);
void vDisplayTask(void *params);

#endif
