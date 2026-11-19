#include "buzzer.h"

static void set_output(const buzzer_t *buzzer, bool on)
{
    bool level = on
        ? buzzer->active_high
        : !buzzer->active_high;

    gpio_put(buzzer->pin, level);
}

void Buzzer_Init(buzzer_t *buzzer, uint pin, bool active_high)
{
    buzzer->pin = pin;
    buzzer->active_high = active_high;
    buzzer->sounding = false;
    buzzer->started_ms = 0;
    buzzer->duration_ms = 0;

    gpio_init(pin);

    /* Set the inactive level before enabling the output. */
    set_output(buzzer, false);
    gpio_set_dir(pin, GPIO_OUT);
}

void Buzzer_Stop(buzzer_t *buzzer)
{
    set_output(buzzer, false);
    buzzer->sounding = false;
    buzzer->duration_ms = 0;
}

void Buzzer_Beep(buzzer_t *buzzer, uint32_t duration_ms)
{
    if (duration_ms == 0) {
        Buzzer_Stop(buzzer);
        return;
    }

    if (duration_ms > BUZZER_MAX_BEEP_MS) {
        duration_ms = BUZZER_MAX_BEEP_MS;
    }

    buzzer->duration_ms = duration_ms;
    buzzer->started_ms =
        to_ms_since_boot(get_absolute_time());

    buzzer->sounding = true;
    set_output(buzzer, true);
}

void Buzzer_Update(buzzer_t *buzzer)
{
    if (!buzzer->sounding) {
        return;
    }

    uint32_t now_ms =
        to_ms_since_boot(get_absolute_time());

    if ((uint32_t)(now_ms - buzzer->started_ms) >=
        buzzer->duration_ms) {
        Buzzer_Stop(buzzer);
    }
}

bool Buzzer_IsSounding(const buzzer_t *buzzer)
{
    return buzzer->sounding;
}