// Maintains a volatile counter and provides a polling helper.

#include "hal/encoder.h"
#include "hal/rotary.h"   // your provided rotary API: Rotary_init/Rotary_getChange/Rotary_cleanup
#include <stdbool.h>
#include <stdio.h>

static volatile int s_count = 0;
static bool s_initialized = false;

bool encoder_init(void)
{
    Rotary_init(); // this will die() on fatal error in your rotary.c (same behavior as before)
    s_count = 0;
    s_initialized = true;
    printf("Encoder wrapper initialized\n");
    return true;
}

void encoder_cleanup(void)
{
    if (!s_initialized) return;
    Rotary_cleanup();
    s_initialized = false;
    printf("Encoder wrapper cleaned up\n");
}

void encoder_reset_count(int value)
{
    s_count = value;
}

int encoder_get_count(void)
{
    return s_count;
}

int encoder_poll_step(void)
{
    if (!s_initialized) return 0;
    int change = Rotary_getChange(); // +1, -1, or 0
    if (change != 0) {
        s_count += change;
    }
    return change;
}