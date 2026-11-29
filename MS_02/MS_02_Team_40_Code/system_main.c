#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pico/stdlib.h"
#include "hardware/adc.h"
#include "hardware/i2c.h"

#include "button.h"
#include "potentiometer.h"
#include "dc_motor.h"
#include "ultrasonic.h"
#include "lcd.h"
#include "buzzer.h"
#include "system_config.h"

typedef enum {
    IDLE,
    SCANNING,
    CONFIRM,
    WAIT_DISTANCE,
    HOMING,
    MANUAL,
    STAGE_COMPLETE,
    REWARD,
    COMPLETE,
    FAULT
} state_t;

static const char *names[] = {
    "IDLE",
    "SCANNING",
    "CONFIRM",
    "WAIT_DISTANCE",
    "HOMING",
    "MANUAL",
    "STAGE_COMPLETE",
    "REWARD",
    "COMPLETE",
    "FAULT"
};

static button_t start_btn;
static button_t enroll_btn;
static button_t reset_btn;
static button_t limits[2];

static dc_motor_t motors[3];
static potentiometer_t pots[2];
static ultrasonic_t sonar;
static buzzer_t buzzer;

static state_t state = IDLE;

static unsigned stage = 1;
static unsigned token = 0;

static uint32_t entered;
static uint32_t now;
static uint32_t last_vision;
static uint32_t last_distance;
static uint32_t last_display;
static uint32_t last_log;

static uint32_t distance_stable_at;
static uint32_t hold_at;
static uint32_t stopped_at[3];
static uint32_t homing_started;

static bool distance_timing;
static bool hold_timing;
static bool vision_seen;
static bool angle_valid;
static bool distance_valid;
static bool scan_valid;
static bool homed[2];
static bool lcd_ok;

static int angle_cd[2];
static int scanned_count;
static int wanted[3];

static uint32_t distance_mm;

static char rx[128];
static unsigned rx_len;
static bool rx_overflow;

static bool vision_fresh(void)
{
    return vision_seen &&
           (uint32_t)(now - last_vision) < VISION_TIMEOUT_MS;
}

static bool distance_ok(void)
{
    return distance_valid &&
           (uint32_t)(now - last_distance) < 300u &&
           abs((int)distance_mm - TARGET_DISTANCE_MM)
               <= DISTANCE_TOLERANCE_MM;
}

static int angle_error(int a, int b)
{
    int error = (a - b) % 36000;

    if (error > 18000) {
        error -= 36000;
    }

    if (error < -18000) {
        error += 36000;
    }

    return abs(error);
}

static int required_count(void)
{
    return stage == 1 ? STAGE1_COUNT : STAGE2_COUNT;
}

static bool angles_ok(void)
{
    int count = required_count();

    return vision_fresh() &&
           angle_valid &&
           angle_error(angle_cd[0], count * 1000)
               <= ANGLE_TOLERANCE_CD &&
           angle_error(angle_cd[1], count * 2000)
               <= ANGLE_TOLERANCE_CD;
}

static void stop_motor(unsigned index)
{
    if (motors[index].command != 0) {
        stopped_at[index] = now;
    }

    dc_motor_stop(&motors[index]);
}

static void stop_all(void)
{
    for (unsigned i = 0; i < 3; ++i) {
        wanted[i] = 0;
        stop_motor(i);
    }
}

static void go(state_t next)
{
    stop_all();

    state = next;
    entered = now;

    distance_timing = false;
    hold_timing = false;
    last_display = now - 250u;

    printf("STATE,%s,%u\n", names[state], stage);

    if (state == SCANNING) {
        scan_valid = false;
        ++token;

        printf("SCAN,%u\n", token);

    } else if (state == HOMING) {
        homed[0] = false;
        homed[1] = false;
        homing_started = now;

    } else if (state == STAGE_COMPLETE ||
               state == COMPLETE) {
        Buzzer_Beep(&buzzer, 300);

    } else if (state == IDLE || state == FAULT) {
        Buzzer_Stop(&buzzer);
    }
}

static void fault(const char *reason)
{
    printf("ERROR,%s\n", reason);
    go(FAULT);
}

static void parse_line(const char *line)
{
    unsigned id;
    int valid;
    int count;
    int a;
    int b;
    char extra;

    if (sscanf(
            line,
            "V,%d,%d,%d%c",
            &valid,
            &a,
            &b,
            &extra
        ) == 3 &&
        (valid == 0 || valid == 1) &&
        a >= -18000 && a <= 18000 &&
        b >= -18000 && b <= 18000) {

        last_vision = now;
        vision_seen = true;
        angle_valid = valid;

        angle_cd[0] = a;
        angle_cd[1] = b;

    } else if (sscanf(
                   line,
                   "COUNT,%u,%d,%d%c",
                   &id,
                   &valid,
                   &count,
                   &extra
               ) == 3 &&
               state == SCANNING &&
               id == token &&
               (valid == 0 || valid == 1) &&
               count >= 0 && count <= 5) {

        scan_valid = valid;
        scanned_count = count;

        go(CONFIRM);

    } else if (strcmp(line, "RESET") == 0) {
        stage = 1;
        go(IDLE);

    } else if (strcmp(line, "HELLO") == 0) {
        /* A reconnect must not resume an old motor command. */
        stage = 1;
        vision_seen = false;

        go(IDLE);
        puts("READY,TEAM40");
    }
}

static void read_serial(void)
{
    int character;

    for (unsigned n = 0;
         n < 256 &&
         (character = getchar_timeout_us(0))
             != PICO_ERROR_TIMEOUT;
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

static void apply_motor(unsigned index)
{
    int command = wanted[index];

    /* Block motion into an active home switch.
     * Motion away from the switch is permitted.
     */
    if (index < 2 &&
        button_is_pressed(&limits[index])) {

        int home_command = index == 0
            ? JOINT1_HOME_COMMAND
            : JOINT2_HOME_COMMAND;

        if ((command > 0 && home_command > 0) ||
            (command < 0 && home_command < 0)) {
            command = 0;
        }
    }

    if (command == 0) {
        stop_motor(index);
        return;
    }

    bool reversing =
        (motors[index].command > 0 && command < 0) ||
        (motors[index].command < 0 && command > 0);

    if (reversing) {
        stop_motor(index);
        return;
    }

    if (motors[index].command == 0 &&
        (uint32_t)(now - stopped_at[index])
            < REVERSAL_PAUSE_MS) {
        return;
    }

    (void)dc_motor_set(&motors[index], command);
}

static void lcd_lines(const char *first, const char *second)
{
    if (lcd_ok &&
        (!LCD_WriteLine(0, first) ||
         !LCD_WriteLine(1, second))) {

        lcd_ok = false;
        puts("ERROR,LCD write failed");
    }
}

static void display(void)
{
    /* The LCD driver truncates/pads each row to 16 columns. */
    char first[48];
    char second[48];

    snprintf(
        first,
        sizeof(first),
        "S%u %s",
        stage,
        names[state]
    );

    if (state == IDLE) {
        lcd_lines("TEAM40 READY", "Press START");

    } else if (state == SCANNING) {
        snprintf(
            second,
            sizeof(second),
            "Raise %d fingers",
            required_count()
        );

        lcd_lines(first, second);

    } else if (state == CONFIRM) {
        if (scan_valid) {
            snprintf(
                first,
                sizeof(first),
                "Detected: %d",
                scanned_count
            );
        } else {
            snprintf(first, sizeof(first), "Scan invalid");
        }

        lcd_lines(first, "ENROLL=Confirm");

    } else if (state == WAIT_DISTANCE) {
        snprintf(
            first,
            sizeof(first),
            "Tgt dist: %dcm",
            TARGET_DISTANCE_MM / 10
        );

        if (distance_valid) {
            snprintf(
                second,
                sizeof(second),
                "Now: %lu.%lucm",
                (unsigned long)(distance_mm / 10),
                (unsigned long)(distance_mm % 10)
            );
        } else {
            snprintf(
                second,
                sizeof(second),
                "No valid echo"
            );
        }

        lcd_lines(first, second);

    } else if (state == HOMING) {
        snprintf(
            second,
            sizeof(second),
            "J1:%s J2:%s",
            homed[0] ? "OK" : "GO",
            homed[1] ? "OK" : "GO"
        );

        lcd_lines(first, second);

    } else if (state == MANUAL) {
        snprintf(
            first,
            sizeof(first),
            "D:%lucm H:%lu.%lu",
            (unsigned long)(distance_mm / 10),
            (unsigned long)(
                hold_timing ? (now - hold_at) / 1000u : 0
            ),
            (unsigned long)(
                hold_timing
                    ? ((now - hold_at) % 1000u) / 100u
                    : 0
            )
        );

        if (angle_valid) {
            char angle1[12];
            char angle2[12];

            unsigned x = (unsigned)abs(angle_cd[0]);
            unsigned y = (unsigned)abs(angle_cd[1]);

            snprintf(
                angle1,
                sizeof(angle1),
                "%s%u.%u",
                angle_cd[0] < 0 ? "-" : "",
                x / 100,
                (x % 100) / 10
            );

            snprintf(
                angle2,
                sizeof(angle2),
                "%s%u.%u",
                angle_cd[1] < 0 ? "-" : "",
                y / 100,
                (y % 100) / 10
            );

            snprintf(
                second,
                sizeof(second),
                "C:%s %s",
                angle1,
                angle2
            );
        } else {
            snprintf(
                second,
                sizeof(second),
                "Markers missing"
            );
        }

        lcd_lines(first, second);

    } else if (state == STAGE_COMPLETE) {
        lcd_lines("TARGET REACHED!", "Next stage...");

    } else if (state == REWARD) {
        lcd_lines("TARGET REACHED!", "REWARD UNLOCKED");

    } else if (state == COMPLETE) {
        lcd_lines("COMPLETE", "RESET to restart");

    } else {
        lcd_lines("FAULT: STOPPED", "Check PC; RESET");
    }
}

static void control_step(bool start, bool enroll)
{
    if (state != IDLE &&
        state != COMPLETE &&
        state != FAULT &&
        !vision_fresh()) {

        fault("Camera/USB heartbeat lost");
    }

    if (state == IDLE && start) {
        if (vision_fresh() && lcd_ok) {
            stage = 1;
            go(SCANNING);
        } else {
            puts("ERROR,Start requires camera bridge and LCD");
        }

    } else if (state == SCANNING &&
               (uint32_t)(now - entered) >= 8000u) {

        fault("Finger scan timeout");

    } else if (state == CONFIRM && enroll) {
        if (scan_valid &&
            scanned_count == required_count()) {

            go(WAIT_DISTANCE);
        } else {
            go(SCANNING);
        }

    } else if (state == WAIT_DISTANCE) {
        if (distance_ok()) {
            if (!distance_timing) {
                distance_timing = true;
                distance_stable_at = now;
            }

            if ((uint32_t)(now - distance_stable_at)
                    >= DISTANCE_STABLE_MS) {
                go(HOMING);
            }
        } else {
            distance_timing = false;
        }

    } else if (state == HOMING) {
        if (!distance_ok()) {
            go(WAIT_DISTANCE);

        } else if ((uint32_t)(now - homing_started)
                       >= HOMING_TIMEOUT_MS) {
            fault("Homing timeout");

        } else {
            for (unsigned i = 0; i < 2; ++i) {
                if (button_is_pressed(&limits[i])) {
                    homed[i] = true;
                }

                wanted[i] = homed[i]
                    ? 0
                    : (i == 0
                        ? JOINT1_HOME_COMMAND
                        : JOINT2_HOME_COMMAND);
            }

            if (homed[0] && homed[1]) {
                go(MANUAL);
            }
        }

    } else if (state == MANUAL) {
        if (!distance_ok()) {
            go(WAIT_DISTANCE);

        } else if (!angle_valid) {
            wanted[0] = 0;
            wanted[1] = 0;
            hold_timing = false;

        } else {
            for (unsigned i = 0; i < 2; ++i) {
                wanted[i] =
                    potentiometer_command(
                        potentiometer_read(&pots[i])
                    ) * MANUAL_MAX_DUTY / 100;
            }

            if (angles_ok()) {
                if (!hold_timing) {
                    hold_timing = true;
                    hold_at = now;
                }

                if ((uint32_t)(now - hold_at)
                        >= TARGET_HOLD_MS) {
                    go(STAGE_COMPLETE);
                }
            } else {
                hold_timing = false;
            }
        }

    } else if (state == STAGE_COMPLETE &&
               (uint32_t)(now - entered) >= 1000u) {

        if (stage == 1) {
            stage = 2;
            go(SCANNING);
        } else {
            go(REWARD);
        }

    } else if (state == REWARD) {
        if ((uint32_t)(now - entered) >= REWARD_RUN_MS) {
            go(COMPLETE);
        } else {
            wanted[2] = REWARD_COMMAND;
        }
    }
}

int main(void)
{
    stdio_init_all();

    dc_motor_init(
        &motors[0],
        JOINT1_MOTOR_ENABLE_PIN,
        JOINT1_MOTOR_IN1_PIN,
        JOINT1_MOTOR_IN2_PIN
    );

    dc_motor_init(
        &motors[1],
        JOINT2_MOTOR_ENABLE_PIN,
        JOINT2_MOTOR_IN1_PIN,
        JOINT2_MOTOR_IN2_PIN
    );

    dc_motor_init(
        &motors[2],
        REWARD_MOTOR_ENABLE_PIN,
        REWARD_MOTOR_IN1_PIN,
        REWARD_MOTOR_IN2_PIN
    );

    button_init(
        &start_btn,
        START_BUTTON_PIN,
        START_BUTTON_ACTIVE_LOW,
        INPUT_DEBOUNCE_MS
    );

    button_init(
        &enroll_btn,
        ENROLL_PIN,
        ENROLL_ACTIVE_LOW,
        INPUT_DEBOUNCE_MS
    );

    button_init(
        &reset_btn,
        RESET_PIN,
        RESET_ACTIVE_LOW,
        INPUT_DEBOUNCE_MS
    );

    button_init(
        &limits[0],
        JOINT1_LIMIT_PIN,
        JOINT1_LIMIT_ACTIVE_LOW,
        INPUT_DEBOUNCE_MS
    );

    button_init(
        &limits[1],
        JOINT2_LIMIT_PIN,
        JOINT2_LIMIT_ACTIVE_LOW,
        INPUT_DEBOUNCE_MS
    );

    Buzzer_Init(
        &buzzer,
        BUZZER_CONTROL_PIN,
        BUZZER_ACTIVE_HIGH
    );

    adc_init();

    potentiometer_init(&pots[0], JOINT1_POT_CHANNEL);
    potentiometer_init(&pots[1], JOINT2_POT_CHANNEL);

    ultrasonic_init(
        &sonar,
        ULTRASONIC_TRIGGER_PIN,
        ULTRASONIC_ECHO_PIN
    );

    i2c_init(i2c0, 100000);

    gpio_set_function(LCD_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(LCD_SCL_PIN, GPIO_FUNC_I2C);

    gpio_pull_up(LCD_SDA_PIN);
    gpio_pull_up(LCD_SCL_PIN);

    lcd_ok = LCD_Init(i2c0, LCD_I2C_ADDRESS);

    now = to_ms_since_boot(get_absolute_time());
    go(IDLE);

    bool was_connected = false;
    bool reset_was_down = false;

    while (true) {
        now = to_ms_since_boot(get_absolute_time());

        Buzzer_Update(&buzzer);

        bool start = button_update(&start_btn);
        bool enroll = button_update(&enroll_btn);

        (void)button_update(&reset_btn);

        for (unsigned i = 0; i < 2; ++i) {
            (void)button_update(&limits[i]);
        }

        bool connected = stdio_usb_connected();

        bool reset_down = RESET_ACTIVE_LOW
            ? !gpio_get(RESET_PIN)
            : gpio_get(RESET_PIN);

        if (!connected) {
            stop_all();
            Buzzer_Stop(&buzzer);

            vision_seen = false;
            state = IDLE;
            stage = 1;

            hold_timing = false;
            distance_timing = false;
        }

        if (connected && !was_connected) {
            puts("READY,TEAM40");
        }

        was_connected = connected;

        read_serial();

        if (reset_down) {
            if (!reset_was_down) {
                stage = state == CONFIRM ? stage : 1;

                go(state == CONFIRM ? SCANNING : IDLE);
            }

            stop_all();
            reset_was_down = true;

        } else {
            reset_was_down = false;

            if ((uint32_t)(now - last_distance) >= 100u) {
                ultrasonic_status_t status =
                    ultrasonic_read(&sonar, &distance_mm);

                now = to_ms_since_boot(get_absolute_time());

                last_distance = now;
                distance_valid = status == ULTRASONIC_OK;
            }

            if (!connected) {
                sleep_ms(1);
                continue;
            }

            control_step(start, enroll);

            for (unsigned i = 0; i < 3; ++i) {
                apply_motor(i);
            }
        }

        if ((uint32_t)(now - last_display) >= 250u) {
            display();
            last_display = now;

            if (!lcd_ok &&
                state != IDLE &&
                state != FAULT) {

                fault("LCD unavailable");
            }
        }

        if (connected &&
            (uint32_t)(now - last_log) >= 100u) {

            printf(
                "T,%lu,%s,%u,%lu,%d,%d,%d,%d,"
                "%d,%d,%d,%d,%d,%lu\n",
                (unsigned long)now,
                names[state],
                stage,
                (unsigned long)distance_mm,
                distance_valid,
                angle_cd[0],
                angle_cd[1],
                angle_valid && vision_fresh(),
                required_count() * 1000,
                required_count() * 2000,
                motors[0].command,
                motors[1].command,
                motors[2].command,
                (unsigned long)(
                    hold_timing ? now - hold_at : 0
                )
            );

            last_log = now;
        }

        sleep_ms(1);
    }
}