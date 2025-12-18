#ifndef ENCODER_H
#define ENCODER_H

#include <stdbool.h>

// Initialize encoder HAL. Returns true on success.
bool encoder_init(void);

// Cleanup encoder HAL.
void encoder_cleanup(void);

// Reset the internal count to 'value'
void encoder_reset_count(int value);

// Return the current count (atomic read)
int encoder_get_count(void);

// Poll the underlying rotary reader once. If a step occurred,
// updates internal count and returns the delta (+1 or -1); otherwise returns 0.
int encoder_poll_step(void);

#endif // ENCODER_H