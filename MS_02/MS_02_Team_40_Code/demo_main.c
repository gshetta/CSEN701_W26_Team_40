#include <stdio.h>

#include "pico/stdlib.h"
#include "hardware/adc.h"
#include "hardware/pwm.h"

#include "button.h"
#include "potentiometer.h"
#include "project_config.h"

#define LED_PWM_TOP 4095

enum {
    START_INPUT,
    CORRECT_INPUT,
    WRONG_INPUT,
    JOINT1_LIMIT_INPUT,
    JOINT2_LIMIT_INPUT,
    INPUT_COUNT
};

static button_t inputs[INPUT_COUNT];

static const char *const input_names[INPUT_COUNT] = {
    "Start button",
    "Correct button",
    "Wrong button",
    "Joint 1 limit",
    "Joint 2 limit"
};

static const uint input_pins[INPUT_COUNT] = {
    START_BUTTON_PIN,
    CORRECT_BUTTON_PIN,
    WRONG_BUTTON_PIN,
    JOINT1_LIMIT_PIN,
    JOINT2_LIMIT_PIN
};

static const bool input_active_low[INPUT_COUNT] = {
    START_BUTTON_ACTIVE_LOW,
    CORRECT_BUTTON_ACTIVE_LOW,
    WRONG_BUTTON_ACTIVE_LOW,
    JOINT1_LIMIT_ACTIVE_LOW,
    JOINT2_LIMIT_ACTIVE_LOW
};

static bool config_valid(void)
{
    if (SENSOR_TEST_LED_PIN > 22) {
        return false;
    }

    for (unsigned i = 0; i < INPUT_COUNT; ++i) {
        if (input_pins[i] > 22 ||
            input_pins[i] == SENSOR_TEST_LED_PIN) {
            return false;
        }

        for (unsigned j = 0; j < i; ++j) {
            if (input_pins[i] == input_pins[j]) {
                return false;
            }
        }
    }

    /* This program reserves GP26 and GP27 for the two pots. */
    return JOINT1_POT_CHANNEL == 0 &&
           JOINT2_POT_CHANNEL == 1;
}

static void led_init(void)
{
    uint slice = pwm_gpio_to_slice_num(SENSOR_TEST_LED_PIN);

    pwm_config config = pwm_get_default_config();
    pwm_config_set_clkdiv(&config, 125.0f);
    pwm_config_set_wrap(&config, LED_PWM_TOP);

    pwm_init(slice, &config, false);
    pwm_set_gpio_level(SENSOR_TEST_LED_PIN, 0);
    gpio_set_function(SENSOR_TEST_LED_PIN, GPIO_FUNC_PWM);
    pwm_set_enabled(slice, true);
}

static void led_set(uint16_t brightness)
{
    if (brightness > LED_PWM_TOP) {
        brightness = LED_PWM_TOP;
    }

    pwm_set_gpio_level(SENSOR_TEST_LED_PIN, brightness);
}

static const char *input_state(unsigned index)
{
    if (button_is_pressed(&inputs[index])) {
        return index >= JOINT1_LIMIT_INPUT
            ? "TRIGGERED" : "PRESSED";
    }

    return "RELEASED";
}

static void print_input_status(void)
{
    puts("\n--- Digital input status ---");

    for (unsigned i = 0; i < INPUT_COUNT; ++i) {
        printf("%s [GP%u]: %s\n",
               input_names[i],
               (unsigned)input_pins[i],
               input_state(i));
    }
}

static void show_menu(void)
{
    puts("\n===== M2 COMPONENT TESTS =====");
    puts("1 - Buttons/limits + LED indicator");
    puts("2 - Potentiometers + LED brightness");
    puts("3 - Joint motor 1");
    puts("4 - Joint motor 2");
    puts("5 - Reward motor");
    puts("6 - Ultrasonic sensor");
    puts("7 - LCD");
    puts("8 - Buzzer");
    puts("q - Leave current test");
    puts("m - Show menu");
    puts("=============================");
}

int main(void)
{
    stdio_init_all();

    bool config_ok = config_valid();

    potentiometer_t joint1;
    potentiometer_t joint2;

    bool previous_states[INPUT_COUNT] = {false};
    unsigned activation_counts[INPUT_COUNT] = {0};

    if (config_ok) {
        led_init();

        for (unsigned i = 0; i < INPUT_COUNT; ++i) {
            button_init(
                &inputs[i],
                input_pins[i],
                input_active_low[i],
                INPUT_DEBOUNCE_MS
            );

            previous_states[i] =
                button_is_pressed(&inputs[i]);
        }

        adc_init();
        potentiometer_init(&joint1, JOINT1_POT_CHANNEL);
        potentiometer_init(&joint2, JOINT2_POT_CHANNEL);
    }

    char selected_test = 0;
    unsigned indicated_input = START_INPUT;
    unsigned indicated_pot = 0;

    bool was_connected = false;
    uint32_t last_report_ms = 0;
    uint16_t pot_led_level = 0;

    while (true) {
        bool press_events[INPUT_COUNT] = {false};
        bool state_changed[INPUT_COUNT] = {false};

        if (config_ok) {
            for (unsigned i = 0; i < INPUT_COUNT; ++i) {
                press_events[i] = button_update(&inputs[i]);

                bool current = button_is_pressed(&inputs[i]);
                state_changed[i] = current != previous_states[i];
                previous_states[i] = current;
            }
        }

        bool connected = stdio_usb_connected();

        if (connected && !was_connected) {
            selected_test = 0;
            show_menu();

            if (!config_ok) {
                puts("CONFIG ERROR: check GPIO assignments and ADC channels.");
            }
        }

        if (!connected) {
            selected_test = 0;
            pot_led_level = 0;
        }

        was_connected = connected;

        int key = getchar_timeout_us(0);

        switch (key) {
            case '1':
                selected_test = 0;

                if (!config_ok) {
                    puts("Fix project_config.h first.");
                    break;
                }

                selected_test = '1';
                indicated_input = START_INPUT;

                for (unsigned i = 0; i < INPUT_COUNT; ++i) {
                    activation_counts[i] = 0;
                    press_events[i] = false;
                    state_changed[i] = false;
                }

                puts("\nDIGITAL INPUT TEST");
                puts("LED selection:");
                puts("a=Start, b=Correct, c=Wrong");
                puts("d=Joint 1 limit, e=Joint 2 limit");
                puts("LED now follows: Start button");
                puts("Press q to return.");

                print_input_status();
                last_report_ms =
                    to_ms_since_boot(get_absolute_time());
                break;

            case '2':
                selected_test = 0;

                if (!config_ok) {
                    puts("Fix project_config.h first.");
                    break;
                }

                selected_test = '2';
                indicated_pot = 0;
                pot_led_level = 0;

                puts("\nPOTENTIOMETER TEST");
                puts("a=J1 (GP26), b=J2 (GP27)");
                puts("LED brightness now follows J1 raw ADC reading.");
                puts("Low ADC = dim; high ADC = bright.");
                puts("Printed motor command still uses centre = stop.");
                puts("Unconnected ADC pins are not valid test inputs.");
                puts("No motors are controlled. Press q to return.");

                last_report_ms =
                    to_ms_since_boot(get_absolute_time());
                break;

            case 'a':
            case 'b':
            case 'c':
            case 'd':
            case 'e':
                if (selected_test == '1') {
                    indicated_input = (unsigned)(key - 'a');
                    printf("LED now follows: %s\n",
                           input_names[indicated_input]);
                } else if (selected_test == '2' &&
                           (key == 'a' || key == 'b')) {
                    indicated_pot = (unsigned)(key - 'a');
                    pot_led_level = 0;
                    printf("LED brightness now follows J%u\n",
                           indicated_pot + 1);
                }
                break;

            case '3':
            case '4':
            case '5':
            case '6':
            case '7':
            case '8':
                selected_test = 0;
                puts("This test is not configured yet.");
                break;

            case 'q':
            case 'm':
                selected_test = 0;
                show_menu();
                break;

            default:
                break;
        }

        uint32_t now_ms =
            to_ms_since_boot(get_absolute_time());

        if (selected_test == '1') {
            for (unsigned i = 0; i < INPUT_COUNT; ++i) {
                if (press_events[i]) {
                    ++activation_counts[i];
                }

                if (state_changed[i]) {
                    printf("%s: %s; activations=%u\n",
                           input_names[i],
                           input_state(i),
                           activation_counts[i]);
                }
            }

            if ((uint32_t)(now_ms - last_report_ms) >= 1000u) {
                print_input_status();
                last_report_ms = now_ms;
            }
        } else if (selected_test == '2') {
            if ((uint32_t)(now_ms - last_report_ms) >= 100u) {
                uint16_t raw1 = potentiometer_read(&joint1);
                uint16_t raw2 = potentiometer_read(&joint2);

                pot_led_level =
                    indicated_pot == 0 ? raw1 : raw2;

                printf(
                    "J1 raw=%u command=%d | "
                    "J2 raw=%u command=%d | LED follows J%u\n",
                    (unsigned)raw1,
                    potentiometer_command(raw1),
                    (unsigned)raw2,
                    potentiometer_command(raw2),
                    indicated_pot + 1
                );

                last_report_ms = now_ms;
            }
        }

        if (config_ok) {
            uint16_t level = 0;

            if (selected_test == '1') {
                level = button_is_pressed(&inputs[indicated_input])
                    ? LED_PWM_TOP : 0;
            } else if (selected_test == '2') {
                level = pot_led_level;
            }

            led_set(level);
        }

        sleep_ms(1);
    }
}