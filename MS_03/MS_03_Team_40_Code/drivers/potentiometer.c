#include "potentiometer.h"
#include "hardware/adc.h"

#define ADC_MAX       4095
#define ADC_CENTRE    2048
#define DEAD_ZONE     150

void potentiometer_init(potentiometer_t *pot, uint channel)
{
    pot->adc_channel = channel;
    adc_gpio_init(26 + channel);
}

uint16_t potentiometer_read(const potentiometer_t *pot)
{
    adc_select_input(pot->adc_channel);

    /* Discard the first conversion after selecting the channel. */
    (void)adc_read();

    uint32_t sum = 0;
    for (unsigned i = 0; i < 16; ++i) {
        sum += adc_read();
    }

    return (uint16_t)(sum / 16);
}

int potentiometer_command(uint16_t raw)
{
    const int lower = ADC_CENTRE - DEAD_ZONE;
    const int upper = ADC_CENTRE + DEAD_ZONE;

    if (raw < lower) {
        return -((lower - (int)raw) * 100 / lower);
    }

    if (raw > upper) {
        return ((int)raw - upper) * 100 / (ADC_MAX - upper);
    }

    return 0;
}