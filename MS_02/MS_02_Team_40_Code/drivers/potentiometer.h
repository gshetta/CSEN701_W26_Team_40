#ifndef POTENTIOMETER_H
#define POTENTIOMETER_H

#include <stdint.h>
#include "pico/stdlib.h"

typedef struct {
    uint adc_channel;
} potentiometer_t;

/* For this test, use ADC channels 0 or 1: GP26 or GP27. */
void potentiometer_init(potentiometer_t *pot, uint channel);

uint16_t potentiometer_read(const potentiometer_t *pot);

/* Returns -100..100, with a stop region around the centre. */
int potentiometer_command(uint16_t raw);

#endif