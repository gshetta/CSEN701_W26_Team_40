#include <stdio.h>

#include "pico/stdlib.h"

#include "ultrasonic.h"
#include "led_driver.h"
#include "project_config.h"

#define ULTRASONIC_TRIGGER_PIN 11
#define ULTRASONIC_ECHO_PIN    12

/* Component-test threshold only. */
#define TEST_NEAR_DISTANCE_MM 200u

int main(void)
{
    stdio_init_all();

    ultrasonic_t sensor;

    ultrasonic_init(
        &sensor,
        ULTRASONIC_TRIGGER_PIN,
        ULTRASONIC_ECHO_PIN
    );

    LED_Init(SENSOR_TEST_LED_PIN);
    LED_Off(SENSOR_TEST_LED_PIN);

    bool was_connected = false;

    while (true) {
        bool connected = stdio_usb_connected();

        if (connected && !was_connected) {
            puts("\nHC-SR04 COMPONENT TEST");
            puts("TRIG: GP11; protected ECHO input: GP12.");
            puts("LED ON: valid distance <= 20 cm.");
            puts("LED OFF: farther away or invalid reading.");
            puts("This is not the authentication distance rule.");
        }

        was_connected = connected;

        if (!connected) {
            LED_Off(SENSOR_TEST_LED_PIN);
            sleep_ms(100);
            continue;
        }

        uint32_t distance_mm = 0;

        ultrasonic_status_t status =
            ultrasonic_read(&sensor, &distance_mm);

        if (status == ULTRASONIC_OK) {
            printf(
                "Distance: %lu.%lu cm\n",
                (unsigned long)(distance_mm / 10u),
                (unsigned long)(distance_mm % 10u)
            );

            if (distance_mm <= TEST_NEAR_DISTANCE_MM) {
                LED_On(SENSOR_TEST_LED_PIN);
            } else {
                LED_Off(SENSOR_TEST_LED_PIN);
            }
        } else {
            LED_Off(SENSOR_TEST_LED_PIN);

            printf(
                "Invalid reading: %s\n",
                ultrasonic_status_text(status)
            );
        }

        sleep_ms(100);
    }
}