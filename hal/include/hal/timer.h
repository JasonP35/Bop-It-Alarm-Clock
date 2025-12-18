/* hal/include/hal/timer.h */
#ifndef TIMER_H
#define TIMER_H

#include <stdbool.h>

void Timer_init(void);
void Timer_cleanup(void);

// Set the timer duration (only works if not currently running)
// min: 0-99, sec: 0-59
void Timer_set(int min, int sec);

// Controls
void Timer_start(void);
void Timer_stop(void);
void Timer_reset(void); // Resets to 00:00

// Edit Functions (for Buttons/Joystick)
void Timer_incrementMinutes(void);
void Timer_decrementMinutes(void);
void Timer_incrementSeconds(void);
void Timer_decrementSeconds(void);

// Status
void Timer_getTime(int *min, int *sec);
bool Timer_isRunning(void);
bool Timer_isFinished(void); // Returns true ONCE when timer hits 0
void Timer_clearFinished(void); // Reset the finished flag

#endif