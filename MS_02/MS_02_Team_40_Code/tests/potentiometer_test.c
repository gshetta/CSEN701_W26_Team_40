#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/adc.h"
#include "potentiometer.h"

int main(void)
{
    stdio_init_all();
    adc_init();

    potentiometer_t joint1;
    potentiometer_t joint2;

    potentiometer_init(&joint1, 0);  /* GP26 */
    potentiometer_init(&joint2, 1);  /* GP27 */

    while (true) {
        uint16_t raw1 = potentiometer_read(&joint1);
        uint16_t raw2 = potentiometer_read(&joint2);

        printf("J1: raw=%u command=%d | J2: raw=%u command=%d\n",
               (unsigned)raw1, potentiometer_command(raw1),
               (unsigned)raw2, potentiometer_command(raw2));

        sleep_ms(200);
    }
}