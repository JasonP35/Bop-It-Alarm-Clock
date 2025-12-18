/* hal/include/hal/display.h */
#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>
#include <stdbool.h>

// Colors
#define COLOR_BLACK   0x0000
#define COLOR_WHITE   0xFFFF
#define COLOR_RED     0xF800
#define COLOR_GREEN   0x07E0
#define COLOR_BLUE    0x001F

int Display_init(void);
void Display_cleanup(void);
void Display_clear(uint16_t color);

void Display_drawTime(int h, int m, int s);

// *** NEW: Draw Timer ***
// min, sec: Time to show
// running: if true, colons blink or color changes
// editMode: 0=None, 1=Min, 2=Sec
void Display_drawTimer(int min, int sec, bool running, int editMode);

void Display_drawAlarmStatus(int alarm_h, int alarm_m, bool enabled, int editMode);

void Display_drawString(int x, int y, const char *text, uint16_t color, uint16_t bg, int size);
void Display_showGameMessage(const char *message, uint16_t color);

#endif