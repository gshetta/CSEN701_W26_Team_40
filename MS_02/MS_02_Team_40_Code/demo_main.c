#include <stdio.h>

#include "pico/stdlib.h"
#include "hardware/adc.h"
#include "hardware/pwm.h"
#include "hardware/i2c.h"

#include "button.h"
#include "potentiometer.h"
#include "dc_motor.h"
#include "led_driver.h"
#include "ultrasonic.h"
#include "lcd.h"
#include "buzzer.h"
#include "project_config.h"

#define INPUT_COUNT 5
#define MOTOR_COUNT 3

static button_t inputs[INPUT_COUNT];
static dc_motor_t motors[MOTOR_COUNT];

static potentiometer_t joint1;
static potentiometer_t joint2;
static ultrasonic_t distance_sensor;
static buzzer_t buzzer;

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

static const char *const motor_names[MOTOR_COUNT] = {
    "Joint motor 1",
    "Joint motor 2",
    "Reward motor"
};

static const uint motor_pins[MOTOR_COUNT][3] = {
    {
        JOINT1_MOTOR_ENABLE_PIN,
        JOINT1_MOTOR_IN1_PIN,
        JOINT1_MOTOR_IN2_PIN
    },
    {
        JOINT2_MOTOR_ENABLE_PIN,
        JOINT2_MOTOR_IN1_PIN,
        JOINT2_MOTOR_IN2_PIN
    },
    {
        REWARD_MOTOR_ENABLE_PIN,
        REWARD_MOTOR_IN1_PIN,
        REWARD_MOTOR_IN2_PIN
    }
};

static bool config_valid(void)
{
    uint used[INPUT_COUNT + 6 + MOTOR_COUNT * 3];
    unsigned count = 0;

    for (unsigned i = 0; i < INPUT_COUNT; ++i) {
        used[count++] = input_pins[i];
    }

    used[count++] = SENSOR_TEST_LED_PIN;
    used[count++] = ULTRASONIC_TRIGGER_PIN;
    used[count++] = ULTRASONIC_ECHO_PIN;
    used[count++] = LCD_SDA_PIN;
    used[count++] = LCD_SCL_PIN;
    used[count++] = BUZZER_CONTROL_PIN;

    for (unsigned i = 0; i < MOTOR_COUNT; ++i) {
        for (unsigned j = 0; j < 3; ++j) {
            used[count++] = motor_pins[i][j];
        }
    }

    /* Check exposed digital GPIOs and duplicate assignments. */
    for (unsigned i = 0; i < count; ++i) {
        if (used[i] > 22) {
            return false;
        }

        for (unsigned j = 0; j < i; ++j) {
            if (used[i] == used[j]) {
                return false;
            }
        }
    }

    /*
     * LED and motor enables use separate PWM slices.
     * Their PWM configurations must not overwrite each other.
     */
    uint slices[MOTOR_COUNT + 1];

    slices[0] = pwm_gpio_to_slice_num(SENSOR_TEST_LED_PIN);

    for (unsigned i = 0; i < MOTOR_COUNT; ++i) {
        slices[i + 1] =
            pwm_gpio_to_slice_num(motor_pins[i][0]);
    }

    for (unsigned i = 0; i < MOTOR_COUNT + 1; ++i) {
        for (unsigned j = 0; j < i; ++j) {
            if (slices[i] == slices[j]) {
                return false;
            }
        }
    }

    return JOINT1_POT_CHANNEL == 0 &&
           JOINT2_POT_CHANNEL == 1 &&
           LCD_SDA_PIN == 20 &&
           LCD_SCL_PIN == 21 &&
           LCD_I2C_ADDRESS >= 0x08 &&
           LCD_I2C_ADDRESS <= 0x77;
}

static void stop_all_motors(void)
{
    for (unsigned i = 0; i < MOTOR_COUNT; ++i) {
        dc_motor_stop(&motors[i]);
    }
}

static void stop_test_outputs(void)
{
    stop_all_motors();
    Buzzer_Stop(&buzzer);
    LED_Off(SENSOR_TEST_LED_PIN);
}

static void initialize_devices(void)
{
    for (unsigned i = 0; i < MOTOR_COUNT; ++i) {
        dc_motor_init(
            &motors[i],
            motor_pins[i][0],
            motor_pins[i][1],
            motor_pins[i][2]
        );
    }

    stop_all_motors();

    Buzzer_Init(
        &buzzer,
        BUZZER_CONTROL_PIN,
        BUZZER_ACTIVE_HIGH
    );

    LED_Init(SENSOR_TEST_LED_PIN);
    LED_Off(SENSOR_TEST_LED_PIN);

    for (unsigned i = 0; i < INPUT_COUNT; ++i) {
        button_init(
            &inputs[i],
            input_pins[i],
            input_active_low[i],
            INPUT_DEBOUNCE_MS
        );
    }

    adc_init();
    potentiometer_init(&joint1, JOINT1_POT_CHANNEL);
    potentiometer_init(&joint2, JOINT2_POT_CHANNEL);

    ultrasonic_init(
        &distance_sensor,
        ULTRASONIC_TRIGGER_PIN,
        ULTRASONIC_ECHO_PIN
    );

    i2c_init(i2c0, 100000);

    gpio_set_function(LCD_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(LCD_SCL_PIN, GPIO_FUNC_I2C);

    gpio_pull_up(LCD_SDA_PIN);
    gpio_pull_up(LCD_SCL_PIN);
}

static const char *input_state(unsigned index)
{
    if (button_is_pressed(&inputs[index])) {
        return index >= 3 ? "TRIGGERED" : "PRESSED";
    }

    return "RELEASED";
}

static void print_inputs(void)
{
    puts("\n--- Digital inputs ---");

    for (unsigned i = 0; i < INPUT_COUNT; ++i) {
        printf(
            "%s [GP%u]: %s\n",
            input_names[i],
            (unsigned)input_pins[i],
            input_state(i)
        );
    }
}

static void show_menu(void)
{
    puts("\n===== M2 COMPONENT TESTS =====");
    puts("1 - Buttons/limits + LED");
    puts("2 - Potentiometers + LED brightness");
    puts("3 - Joint motor 1");
    puts("4 - Joint motor 2");
    puts("5 - Reward motor");
    puts("6 - Ultrasonic distance + LED");
    puts("7 - LCD display test");
    puts("8 - Active buzzer");
    puts("s - Stop motors and buzzer");
    puts("q / m - Leave test and show menu");
    puts("=============================");
}

static void show_motor_controls(unsigned index)
{
    printf("\nSelected: %s\n", motor_names[index]);

    puts("l = 25% PWM; h = 50% PWM");
    puts("f = forward; r = reverse");
    puts("s = stop; q = return to menu");
    puts("Automatic drive timeout: 2 seconds.");
    puts("Wait for the shaft to stop before reversing.");
    puts("No homing or limit protection in this test.");
}

static bool start_lcd_test(void)
{
    if (!LCD_Init(i2c0, LCD_I2C_ADDRESS)) {
        return false;
    }

    return LCD_WriteLine(0, "M2 LCD TEST") &&
           LCD_WriteLine(1, "Count: 0");
}

int main(void)
{
    stdio_init_all();

    bool config_ok = config_valid();

    bool previous_states[INPUT_COUNT] = {false};
    unsigned activation_counts[INPUT_COUNT] = {0};

    if (config_ok) {
        initialize_devices();

        for (unsigned i = 0; i < INPUT_COUNT; ++i) {
            previous_states[i] =
                button_is_pressed(&inputs[i]);
        }
    }

    char selected_test = 0;

    unsigned indicated_input = 0;
    unsigned indicated_pot = 0;
    unsigned motor_duty = 25;
    unsigned lcd_count = 0;

    bool motor_running = false;
    bool was_connected = false;
    bool distance_led_on = false;
    bool lcd_ok = false;
    bool lcd_backlight_on = true;
    bool previously_sounding = false;

    uint16_t pot_led_level = 0;

    uint32_t last_report_ms = 0;
    uint32_t run_started_ms = 0;

    uint32_t stopped_at_ms =
        to_ms_since_boot(get_absolute_time());

    while (true) {
        uint32_t now_ms =
            to_ms_since_boot(get_absolute_time());

        bool events[INPUT_COUNT] = {false};
        bool changed[INPUT_COUNT] = {false};

        if (config_ok) {
            Buzzer_Update(&buzzer);

            for (unsigned i = 0; i < INPUT_COUNT; ++i) {
                events[i] = button_update(&inputs[i]);

                bool state =
                    button_is_pressed(&inputs[i]);

                changed[i] =
                    state != previous_states[i];

                previous_states[i] = state;
            }
        }

        bool connected = stdio_usb_connected();

        if (!connected) {
            if (config_ok) {
                stop_test_outputs();
            }

            selected_test = 0;
            motor_running = false;
            distance_led_on = false;
            pot_led_level = 0;
            lcd_ok = false;
            previously_sounding = false;
            stopped_at_ms = now_ms;
        }

        if (connected && !was_connected) {
            show_menu();

            if (!config_ok) {
                puts(
                    "CONFIG ERROR: check GPIOs, PWM slices, "
                    "ADC channels and LCD configuration."
                );
            }
        }

        was_connected = connected;

        if (config_ok &&
            motor_running &&
            (uint32_t)(now_ms - run_started_ms) >=
                MOTOR_TEST_TIMEOUT_MS) {

            stop_all_motors();
            motor_running = false;
            stopped_at_ms = now_ms;

            puts("Motor timeout: all drives disabled.");
        }

        int key = getchar_timeout_us(0);

        if (!connected) {
            sleep_ms(1);
            continue;
        }

        /* Global stop and menu controls. */
        if (key == 'm' || key == 'q' || key == 's') {
            if (config_ok) {
                stop_test_outputs();
            }

            motor_running = false;
            previously_sounding = false;
            stopped_at_ms = now_ms;

            if (key == 's') {
                puts("Motor and buzzer outputs disabled.");
            } else {
                selected_test = 0;
                distance_led_on = false;
                pot_led_level = 0;
                show_menu();
            }

        /* Selecting a test stops the previous test outputs. */
        } else if (key >= '1' && key <= '8') {
            selected_test = 0;
            distance_led_on = false;
            pot_led_level = 0;
            lcd_ok = false;
            previously_sounding = false;

            if (config_ok) {
                stop_test_outputs();
            }

            motor_running = false;
            stopped_at_ms = now_ms;

            if (!config_ok) {
                puts("Fix configuration before testing.");
            } else {
                selected_test = (char)key;
                last_report_ms = now_ms;

                switch (key) {
                    case '1':
                        indicated_input = 0;

                        for (unsigned i = 0; i < INPUT_COUNT; ++i) {
                            activation_counts[i] = 0;
                            events[i] = false;
                            changed[i] = false;
                        }

                        puts("\nDIGITAL INPUT TEST");
                        puts("LED: a=Start, b=Correct, c=Wrong");
                        puts("d=Joint 1 limit, e=Joint 2 limit");
                        puts("LED initially follows Start.");
                        puts("Press q to return.");

                        print_inputs();
                        break;

                    case '2':
                        indicated_pot = 0;

                        puts("\nPOTENTIOMETER TEST");
                        puts("LED brightness: a=J1, b=J2.");
                        puts("Initially follows J1 raw ADC.");
                        puts("Unconnected ADC readings are invalid tests.");
                        puts("No potentiometer-to-motor control here.");
                        puts("Press q to return.");
                        break;

                    case '3':
                    case '4':
                    case '5':
                        motor_duty = 25;
                        show_motor_controls(
                            (unsigned)(key - '3')
                        );
                        break;

                    case '6':
                        puts("\nULTRASONIC TEST");
                        puts("TRIG=GP11; protected ECHO input=GP12.");
                        puts("LED ON: valid distance <= 20 cm.");
                        puts("LED OFF: farther away or invalid reading.");
                        puts("Component-test threshold only.");
                        puts("Motor drives are disabled.");
                        puts("Press q to return.");
                        break;

                    case '7':
                        lcd_count = 0;
                        lcd_backlight_on = true;
                        lcd_ok = start_lcd_test();

                        puts("\nLCD TEST");
                        puts("r=initialize/retry");
                        puts("b=toggle backlight");
                        puts("c=clear and reset count");
                        puts("q=return to menu");

                        puts(lcd_ok
                            ? "I2C writes succeeded; verify displayed text."
                            : "LCD communication failed. Press r to retry.");

                        last_report_ms =
                            to_ms_since_boot(get_absolute_time());
                        break;

                    case '8':
                        puts("\nACTIVE BUZZER TEST");
                        puts("b = short beep, 200 ms");
                        puts("l = longer beep, 1000 ms");
                        puts("s = stop");
                        puts("q = return to menu");
                        puts("GP13 controls a suitable switching stage.");
                        puts("No beep starts until b or l is pressed.");
                        break;
                }
            }

        } else if (selected_test == '1' &&
                   key >= 'a' && key <= 'e') {

            indicated_input = (unsigned)(key - 'a');

            printf(
                "LED follows: %s\n",
                input_names[indicated_input]
            );

        } else if (selected_test == '2' &&
                   (key == 'a' || key == 'b')) {

            indicated_pot = (unsigned)(key - 'a');
            pot_led_level = 0;

            printf(
                "LED brightness follows J%u\n",
                indicated_pot + 1
            );

        } else if (selected_test >= '3' &&
                   selected_test <= '5') {

            unsigned motor =
                (unsigned)(selected_test - '3');

            if (key == 'l' || key == 'h') {
                if (motor_running) {
                    puts("Stop before changing PWM duty.");
                } else {
                    motor_duty = key == 'l' ? 25u : 50u;
                    printf("PWM duty: %u%%\n", motor_duty);
                }

            } else if (key == 'f' || key == 'r') {
                if (motor_running) {
                    puts("Press s before starting another run.");

                } else if (
                    (uint32_t)(now_ms - stopped_at_ms) <
                    MOTOR_RESTART_DELAY_MS
                ) {
                    puts("Wait briefly after stopping, then retry.");

                } else {
                    int command = (int)motor_duty;

                    if (key == 'r') {
                        command = -command;
                    }

                    if (dc_motor_set(&motors[motor], command)) {
                        motor_running = true;
                        run_started_ms = now_ms;

                        printf(
                            "%s: %s, %u%% PWM, "
                            "2-second timeout.\n",
                            motor_names[motor],
                            command > 0 ? "forward" : "reverse",
                            motor_duty
                        );
                    } else {
                        puts("Command rejected: stop before reversing.");
                    }
                }
            }

        } else if (selected_test == '7') {
            if (key == 'r') {
                lcd_count = 0;
                lcd_backlight_on = true;
                lcd_ok = start_lcd_test();

                puts(lcd_ok
                    ? "Initialized; verify display."
                    : "Initialization failed.");

                last_report_ms =
                    to_ms_since_boot(get_absolute_time());

            } else if (key == 'b' && lcd_ok) {
                lcd_backlight_on = !lcd_backlight_on;
                lcd_ok = LCD_Backlight(lcd_backlight_on);

                if (!lcd_ok) {
                    puts("LCD write failed. Press r to retry.");
                }

            } else if (key == 'c' && lcd_ok) {
                lcd_count = 0;

                lcd_ok =
                    LCD_Clear() &&
                    LCD_WriteLine(0, "M2 LCD TEST") &&
                    LCD_WriteLine(1, "Count: 0");

                if (!lcd_ok) {
                    puts("LCD write failed. Press r to retry.");
                }

                last_report_ms =
                    to_ms_since_boot(get_absolute_time());
            }

        } else if (selected_test == '8') {
            if (key == 'b' || key == 'l') {
                if (Buzzer_IsSounding(&buzzer)) {
                    puts("Wait for the current beep or press s.");
                } else {
                    uint32_t duration =
                        key == 'b' ? 200u : 1000u;

                    Buzzer_Beep(&buzzer, duration);

                    printf(
                        "Beep command started: %lu ms\n",
                        (unsigned long)duration
                    );
                }
            }
        }

        /* Report digital inputs. */
        if (selected_test == '1') {
            for (unsigned i = 0; i < INPUT_COUNT; ++i) {
                if (events[i]) {
                    ++activation_counts[i];
                }

                if (changed[i]) {
                    printf(
                        "%s: %s; activations=%u\n",
                        input_names[i],
                        input_state(i),
                        activation_counts[i]
                    );
                }
            }

            if ((uint32_t)(now_ms - last_report_ms) >= 1000u) {
                print_inputs();
                last_report_ms = now_ms;
            }

        /* Read both potentiometers. */
        } else if (selected_test == '2') {
            if ((uint32_t)(now_ms - last_report_ms) >= 100u) {
                uint16_t raw1 = potentiometer_read(&joint1);
                uint16_t raw2 = potentiometer_read(&joint2);

                pot_led_level =
                    indicated_pot == 0 ? raw1 : raw2;

                printf(
                    "J1 raw=%u command=%d | "
                    "J2 raw=%u command=%d\n",
                    (unsigned)raw1,
                    potentiometer_command(raw1),
                    (unsigned)raw2,
                    potentiometer_command(raw2)
                );

                last_report_ms = now_ms;
            }

        /* Read distance only in the separate ultrasonic test. */
        } else if (selected_test == '6') {
            if ((uint32_t)(now_ms - last_report_ms) >= 100u) {
                uint32_t distance_mm = 0;

                ultrasonic_status_t status =
                    ultrasonic_read(
                        &distance_sensor,
                        &distance_mm
                    );

                distance_led_on = false;

                if (status == ULTRASONIC_OK) {
                    printf(
                        "Distance: %lu.%lu cm\n",
                        (unsigned long)(distance_mm / 10u),
                        (unsigned long)(distance_mm % 10u)
                    );

                    distance_led_on =
                        distance_mm <= ULTRASONIC_TEST_NEAR_MM;
                } else {
                    printf(
                        "Invalid reading: %s\n",
                        ultrasonic_status_text(status)
                    );
                }

                last_report_ms =
                    to_ms_since_boot(get_absolute_time());
            }

        /* Update the LCD component-test counter. */
        } else if (selected_test == '7' && lcd_ok) {
            uint32_t lcd_now_ms =
                to_ms_since_boot(get_absolute_time());

            if ((uint32_t)(lcd_now_ms - last_report_ms) >= 1000u) {
                char line[17];

                ++lcd_count;
                snprintf(line, sizeof(line), "Count: %u", lcd_count);

                lcd_ok = LCD_WriteLine(1, line);

                if (!lcd_ok) {
                    puts("LCD write failed. Press r to retry.");
                }

                last_report_ms =
                    to_ms_since_boot(get_absolute_time());
            }
        }

        if (config_ok) {
            uint16_t led_level = 0;

            if (selected_test == '1') {
                led_level =
                    button_is_pressed(&inputs[indicated_input])
                    ? LED_BRIGHTNESS_MAX : 0;

            } else if (selected_test == '2') {
                led_level = pot_led_level;

            } else if (selected_test == '6') {
                led_level =
                    distance_led_on ? LED_BRIGHTNESS_MAX : 0;
            }

            LED_SetBrightness(SENSOR_TEST_LED_PIN, led_level);

            bool sounding = Buzzer_IsSounding(&buzzer);

            if (selected_test == '8' &&
                previously_sounding &&
                !sounding) {
                puts("Timed beep finished; buzzer output off.");
            }

            previously_sounding = sounding;
        }

        sleep_ms(1);
    }
}