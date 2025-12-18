/* rotary.h
 * Rotary encoder reader
 * controls the led flash by changing freq 
 * call Rotary_getChange() and it returns +1 (CW), -1 (CCW), or 0 (no step).
 * Uses libgpiod v2 to read two inputs with pull-ups
 * 
 */

#ifndef ROTARY_H
#define ROTARY_H

// configure gpio and request CLK/DT as inputs with pull-ups
// capture initial state.
void Rotary_init(void);



// Release the requested lines and close the gpiochip handle
void Rotary_cleanup(void);


// Return step since last call, +1 for clockwise, -1 for counter clockwise, 0 for no change
int Rotary_getChange(void);

#endif