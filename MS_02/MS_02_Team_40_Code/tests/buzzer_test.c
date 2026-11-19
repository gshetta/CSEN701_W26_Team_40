#include <stdio.h>

#include "pico/stdlib.h"
#include "buzzer.h"

/* Provisional transistor-control signal. */
#define BUZZER_CONTROL_PIN 13
#define BUZZER_ACTIVE_HIGH true

static void show_menu(void)
{
    puts("\n===== ACTIVE BUZZER TEST =====");
    puts("1 - Short beep: 200 ms");
    puts("2 - Longer beep: 1000 ms");
    puts("s - Stop");
    puts("m - Show menu");
    puts("GP13 controls a suitable driver stage.");
    puts("Do not power the 5V buzzer from GPIO.");
}

int main(void)
{
    stdio_init_all();

    buzzer_t buzzer;

    Buzzer_Init(
        &buzzer,
        BUZZER_CONTROL_PIN,
        BUZZER_ACTIVE_HIGH
    );

    bool was_connected = false;
    bool previously_sounding = false;

    while (true) {
        Buzzer_Update(&buzzer);

        bool connected = stdio_usb_connected();

        if (!connected) {
            Buzzer_Stop(&buzzer);
            previously_sounding = false;
        }

        if (connected && !was_connected) {
            show_menu();
        }

        was_connected = connected;

        int key = getchar_timeout_us(0);

        if (!connected) {
            sleep_ms(1);
            continue;
        }

        if (key == '1' || key == '2') {
            if (Buzzer_IsSounding(&buzzer)) {
                puts("Wait for the current beep or press s.");
            } else {
                uint32_t duration =
                    key == '1' ? 200u : 1000u;

                Buzzer_Beep(&buzzer, duration);

                printf(
                    "Beep command started: %lu ms\n",
                    (unsigned long)duration
                );
            }

        } else if (key == 's' || key == 'm') {
            Buzzer_Stop(&buzzer);

            if (key == 'm') {
                show_menu();
            }
        }

        bool sounding = Buzzer_IsSounding(&buzzer);

        if (previously_sounding && !sounding) {
            puts("Buzzer output switched off.");
        }

        previously_sounding = sounding;

        sleep_ms(1);
    }
}