#include <stdio.h>

#include "pico/stdlib.h"
#include "dc_motor.h"

#define MOTOR_COUNT 3
#define TEST_DURATION_MS 2000u
#define RESTART_DELAY_MS 500u

static dc_motor_t motors[MOTOR_COUNT];

static const char *const names[MOTOR_COUNT] = {
    "Joint motor 1",
    "Joint motor 2",
    "Reward motor"
};

/* Provisional GPIO assignments: EN, IN1, IN2. */
static const uint pins[MOTOR_COUNT][3] = {
    {0, 1, 2},
    {4, 5, 6},
    {8, 9, 10}
};

static void stop_all(void)
{
    for (unsigned i = 0; i < MOTOR_COUNT; ++i) {
        dc_motor_stop(&motors[i]);
    }
}

static void show_menu(void)
{
    puts("\n===== THREE-MOTOR TEST =====");
    puts("1 - Select joint motor 1");
    puts("2 - Select joint motor 2");
    puts("3 - Select reward motor");
    puts("l - Set PWM duty to 25%");
    puts("h - Set PWM duty to 50%");
    puts("f - Run selected motor forward");
    puts("r - Run selected motor reverse");
    puts("s - Stop all motors");
    puts("q - Stop all and clear selection");
    puts("m - Stop all and show menu");
    puts("Each run automatically stops after 2 seconds.");
    puts("Stop and wait for the shaft to stop before reversing.");
}

int main(void)
{
    stdio_init_all();

    for (unsigned i = 0; i < MOTOR_COUNT; ++i) {
        dc_motor_init(
            &motors[i],
            pins[i][0],
            pins[i][1],
            pins[i][2]
        );
    }

    stop_all();

    int selected = -1;
    unsigned duty_percent = 25;
    bool running = false;
    bool was_connected = false;

    uint32_t run_started_ms = 0;
    uint32_t stopped_at_ms =
        to_ms_since_boot(get_absolute_time());

    while (true) {
        uint32_t now_ms =
            to_ms_since_boot(get_absolute_time());

        bool connected = stdio_usb_connected();

        if (!connected) {
            stop_all();
            running = false;
            selected = -1;
            stopped_at_ms = now_ms;
        }

        if (connected && !was_connected) {
            show_menu();
        }

        was_connected = connected;

        if (running &&
            (uint32_t)(now_ms - run_started_ms) >=
                TEST_DURATION_MS) {
            stop_all();
            running = false;
            stopped_at_ms = now_ms;
            puts("Automatic timeout: all motor drives disabled.");
        }

        int key = getchar_timeout_us(0);

        if (!connected) {
            sleep_ms(1);
            continue;
        }

        if (key >= '1' && key <= '3') {
            stop_all();
            running = false;
            stopped_at_ms = now_ms;

            selected = key - '1';

            printf("Selected: %s; drive remains disabled.\n",
                   names[selected]);

        } else if (key == 's' || key == 'q' || key == 'm') {
            stop_all();
            running = false;
            stopped_at_ms = now_ms;

            puts("All motor drives disabled.");

            if (key == 'q' || key == 'm') {
                selected = -1;
            }

            if (key == 'm') {
                show_menu();
            }

        } else if (key == 'l' || key == 'h') {
            if (running) {
                puts("Stop first before changing PWM duty.");
            } else {
                duty_percent = key == 'l' ? 25u : 50u;
                printf("PWM duty set to %u%%.\n", duty_percent);
            }

        } else if (key == 'f' || key == 'r') {
            if (selected < 0) {
                puts("Select a motor first: 1, 2 or 3.");

            } else if (running) {
                puts("Already running. Press s before another run.");

            } else if ((uint32_t)(now_ms - stopped_at_ms) <
                       RESTART_DELAY_MS) {
                puts("Wait briefly after stopping, then retry.");

            } else {
                int command = (int)duty_percent;

                if (key == 'r') {
                    command = -command;
                }

                if (dc_motor_set(&motors[selected], command)) {
                    running = true;
                    run_started_ms = now_ms;

                    printf(
                        "%s: %s at %u%% PWM; timeout 2 seconds.\n",
                        names[selected],
                        command > 0 ? "forward" : "reverse",
                        duty_percent
                    );
                } else {
                    puts("Command rejected: stop before reversing.");
                }
            }
        }

        sleep_ms(1);
    }
}