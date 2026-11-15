#include <stdio.h>

#include "pico/stdlib.h"
#include "code_entry.h"

int main(void)
{
    stdio_init_all();

    code_entry_t entry;
    code_entry_reset(&entry);

    uint32_t last_help_ms =
        to_ms_since_boot(get_absolute_time());

    while (true) {
        uint32_t now_ms =
            to_ms_since_boot(get_absolute_time());

        /* Repeat instructions so they appear even if
           the serial monitor connects after startup. */
        if ((uint32_t)(now_ms - last_help_ms) >= 5000u) {
            puts("M2 code entry: type 3 digits; *=clear");
            last_help_ms = now_ms;
        }

        /* Check USB input without waiting for a key. */
        int received = getchar_timeout_us(0);

        if (received >= 0) {
            char key = (char)received;

            code_result_t result =
                code_entry_process(&entry, key);

            switch (result) {
                case CODE_DIGIT_ADDED:
                    printf("Digit %u of %u received\n",
                           entry.count,
                           (unsigned)CODE_LENGTH);
                    break;

                case CODE_COMPLETE:
                    puts("Three-digit code collected.");
                    puts("Press * to clear.");
                    break;

                case CODE_CLEARED:
                    puts("Cleared. Enter a new code.");
                    break;

                case CODE_IGNORED:
                    break;
            }
        }

        sleep_ms(5);
    }
}