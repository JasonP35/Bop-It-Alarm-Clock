#ifndef JOYSTICK_H
#define JOYSTICK_H

#include <stdbool.h>

typedef enum {
    JS_NONE,
    JS_UP,
    JS_DOWN,
    JS_LEFT,
    JS_RIGHT
} JoystickDirection;

bool joystick_init(void);
JoystickDirection joystick_read(void);
void joystick_cleanup(void);

#endif