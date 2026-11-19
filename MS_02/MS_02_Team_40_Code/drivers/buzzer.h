#ifndef BUZZER_H
#define BUZZER_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"

#define BUZZER_MAX_BEEP_MS 2000u

typedef struct {
    uint pin;
    bool active_high;
    bool sounding;
    uint32_t started_ms;
    uint32_t duration_ms;
} buzzer_t;

void Buzzer_Init(buzzer_t *buzzer, uint pin, bool active_high);

/* Start a timed beep; durations are limited to 2 seconds. */
void Buzzer_Beep(buzzer_t *buzzer, uint32_t duration_ms);

void Buzzer_Stop(buzzer_t *buzzer);

/* Call regularly to turn the buzzer off when time expires. */
void Buzzer_Update(buzzer_t *buzzer);

bool Buzzer_IsSounding(const buzzer_t *buzzer);

#endif