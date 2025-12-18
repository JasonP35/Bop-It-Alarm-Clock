#ifndef BUTTON_H
#define BUTTON_H

#include <stdbool.h>

// Public button identifiers
typedef enum {
    BUTTON_BLACK = 0,
    BUTTON_RED,
    BUTTON_GREEN,
    BUTTON_BLUE,
    BUTTON_COUNT
} ButtonId;

// Initialize SPI + ADC + button subsystem
int Button_init(const char *spiDevice);

// Shutdown button subsystem
void Button_shutdown(void);

// Read raw ADC value for a given button
int Button_readRaw(ButtonId id);

// Return true if button is pressed (threshold applied)
bool Button_isPressed(ButtonId id);

// If a button was pressed since last call, return true and increment count
bool Button_pollEvent(ButtonId id, int *pressCount);

#endif
