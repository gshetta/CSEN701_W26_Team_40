#include "dc_motor.h"
#include "hardware/pwm.h"

#define MOTOR_PWM_TOP 999

void dc_motor_stop(dc_motor_t *motor)
{
    pwm_set_gpio_level(motor->enable_pin, 0);

    gpio_put(motor->in1_pin, 0);
    gpio_put(motor->in2_pin, 0);

    motor->command = 0;
}

void dc_motor_init(
    dc_motor_t *motor,
    uint enable_pin,
    uint in1_pin,
    uint in2_pin
)
{
    motor->enable_pin = enable_pin;
    motor->in1_pin = in1_pin;
    motor->in2_pin = in2_pin;
    motor->command = 0;

    /* Keep enable low while configuring direction pins. */
    gpio_init(enable_pin);
    gpio_put(enable_pin, 0);
    gpio_set_dir(enable_pin, GPIO_OUT);

    gpio_init(in1_pin);
    gpio_put(in1_pin, 0);
    gpio_set_dir(in1_pin, GPIO_OUT);

    gpio_init(in2_pin);
    gpio_put(in2_pin, 0);
    gpio_set_dir(in2_pin, GPIO_OUT);

    uint slice = pwm_gpio_to_slice_num(enable_pin);

    pwm_config config = pwm_get_default_config();

    /* About 1 kHz with the standard 125 MHz Pico clock. */
    pwm_config_set_clkdiv(&config, 125.0f);
    pwm_config_set_wrap(&config, MOTOR_PWM_TOP);

    pwm_init(slice, &config, false);
    pwm_set_gpio_level(enable_pin, 0);

    gpio_set_function(enable_pin, GPIO_FUNC_PWM);
    pwm_set_enabled(slice, true);
}

bool dc_motor_set(dc_motor_t *motor, int command)
{
    if (command > 100) {
        command = 100;
    } else if (command < -100) {
        command = -100;
    }

    if (command == 0) {
        dc_motor_stop(motor);
        return true;
    }

    bool reversing =
        (motor->command > 0 && command < 0) ||
        (motor->command < 0 && command > 0);

    if (reversing) {
        return false;
    }

    /* Disable drive before changing direction signals. */
    pwm_set_gpio_level(motor->enable_pin, 0);

    gpio_put(motor->in1_pin, command > 0);
    gpio_put(motor->in2_pin, command < 0);

    unsigned magnitude =
        (unsigned)(command < 0 ? -command : command);

    /*
     * TOP+1 gives continuous high at 100%.
     * PWM duty is a command, not measured motor speed.
     */
    uint16_t duty =
        (uint16_t)(magnitude * (MOTOR_PWM_TOP + 1u) / 100u);

    pwm_set_gpio_level(motor->enable_pin, duty);
    motor->command = command;

    return true;
}