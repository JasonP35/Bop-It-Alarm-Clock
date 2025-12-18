#ifndef LED_H
#define LED_H

// Initialize the LED module
void LED_init(void);

// Cleanup the LED module
void LED_cleanup(void);

// Turn on the green LED
void LED_turnOnGreen(void);

// Turn off the green LED
void LED_turnOffGreen(void);

// Turn on the red LED
void LED_turnOnRed(void);

// Turn off the red LED
void LED_turnOffRed(void);


void LED_flashGreen(void);

void LED_flashRed(void);

void ledreadyflash(void);

#endif