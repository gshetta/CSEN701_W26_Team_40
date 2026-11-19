#include "led_driver.h"
#include "hardware/pwm.h"

void LED_Init(uint pin)
{
    /* Keep the output low while PWM is configured. */
    gpio_init(pin);
    gpio_put(pin, 0);
    gpio_set_dir(pin, GPIO_OUT);

    uint slice = pwm_gpio_to_slice_num(pin);

    pwm_config config = pwm_get_default_config();
    pwm_config_set_clkdiv(&config, 125.0f);
    pwm_config_set_wrap(&config, LED_BRIGHTNESS_MAX);

    pwm_init(slice, &config, false);
    pwm_set_gpio_level(pin, 0);

    gpio_set_function(pin, GPIO_FUNC_PWM);
    pwm_set_enabled(slice, true);
}

void LED_SetBrightness(uint pin, uint16_t brightness)
{
    if (brightness > LED_BRIGHTNESS_MAX) {
        brightness = LED_BRIGHTNESS_MAX;
    }

    /* TOP+1 produces fully on; zero produces fully off. */
    uint16_t level = brightness;

    if (brightness == LED_BRIGHTNESS_MAX) {
        level = LED_BRIGHTNESS_MAX + 1u;
    }

    pwm_set_gpio_level(pin, level);
}

void LED_On(uint pin)
{
    LED_SetBrightness(pin, LED_BRIGHTNESS_MAX);
}

void LED_Off(uint pin)
{
    LED_SetBrightness(pin, 0);
}