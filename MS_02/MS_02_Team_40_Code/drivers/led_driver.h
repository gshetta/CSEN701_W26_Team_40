#ifndef LED_DRIVER_H
#define LED_DRIVER_H

#include <stdint.h>
#include "pico/stdlib.h"

#define LED_BRIGHTNESS_MAX 4095u

/* Call once before controlling this LED. */
void LED_Init(uint pin);

void LED_On(uint pin);
void LED_Off(uint pin);

/* Brightness command: 0..4095. */
void LED_SetBrightness(uint pin, uint16_t brightness);

#endif