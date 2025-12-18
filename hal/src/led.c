#include "hal/led.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <stdbool.h>

//pathes to the led control files (from led guide)
#define GREEN_TRIGGER "/sys/class/leds/ACT/trigger"
#define GREEN_BRIGHTNESS "/sys/class/leds/ACT/brightness"
#define RED_TRIGGER "/sys/class/leds/PWR/trigger"
#define RED_BRIGHTNESS "/sys/class/leds/PWR/brightness"

static bool initialized = false;


//from as1 hints
static void sleepForMs(long long delayInMs)
{
    const long long NS_PER_MS = 1000 * 1000;
    const long long NS_PER_SECOND = 1000000000;
    long long delayNs = delayInMs * NS_PER_MS;
    int seconds = delayNs / NS_PER_SECOND;
    int nanoseconds = delayNs % NS_PER_SECOND;
    struct timespec reqDelay = {seconds, nanoseconds};
    nanosleep(&reqDelay, (struct timespec *) NULL);
}

static void writeToFile(const char* filename, const char* value)
{
    //from ledguide
    FILE *file = fopen(filename, "w");
    if (file == NULL) {
        perror("Error opening file");
        exit(EXIT_FAILURE);
    }
    
    //fprintf gives a warning, fputs writes string to file
    fputs(value, file);
    
    fclose(file);
}

void LED_init(void)
{
    //set leds so that they can be controlled manually
    writeToFile(GREEN_TRIGGER, "none");
    writeToFile(RED_TRIGGER, "none");
    
    
    sleepForMs(100);
    
    //turn off both led
    writeToFile(GREEN_BRIGHTNESS, "0");
    writeToFile(RED_BRIGHTNESS, "0");

    initialized = true;
    
}

void LED_cleanup(void)
{
    //turn off led after program ends
    writeToFile(GREEN_BRIGHTNESS, "0");
    writeToFile(RED_BRIGHTNESS, "0");
    
    writeToFile(GREEN_TRIGGER, "heartbeat"); //go back to heartbeat state after program ends

    initialized = false;
}

//turns green led on
void LED_turnOnGreen(void)
{

    if(!initialized){
        printf("LED not initialized\n");
        exit(1);
    }

    writeToFile(GREEN_BRIGHTNESS, "1");
}

//turns green led off
void LED_turnOffGreen(void)
{
     if(!initialized){
        printf("LED not initialized\n");
        exit(1);
    }
    
    writeToFile(GREEN_BRIGHTNESS, "0");
}

void LED_turnOnRed(void)
{
        if(!initialized){
        printf("LED not initialized\n");
        exit(1);
    }
    
    writeToFile(RED_BRIGHTNESS, "1");
}

void LED_turnOffRed(void)
{
        if(!initialized){
        printf("LED not initialized\n");
        exit(1);
    }
    
    writeToFile(RED_BRIGHTNESS, "0");
}


void LED_flashGreen(void)
{
        if(!initialized){
        printf("LED not initialized\n");
        exit(1);
    }
    
    //for correct directio input
    for (int i = 0; i < 5; i++) {
        LED_turnOnGreen();
        sleepForMs(100);
        LED_turnOffGreen();
        sleepForMs(100);
    }
}

void LED_flashRed(void)
{
        if(!initialized){
        printf("LED not initialized\n");
        exit(1);
    }
    
    //for incorrect direction input
    for (int i = 0; i < 5; i++) {
        LED_turnOnRed();
        sleepForMs(100);
        LED_turnOffRed();
        sleepForMs(100);
    }
}

void ledreadyflash(void){

    
    if(!initialized){
        printf("LED not initialized\n");
        exit(1);
    }
    

    for (int i = 0; i < 4; i++) {
    LED_turnOnGreen();
    sleepForMs(250);
    LED_turnOffGreen();
    
    LED_turnOnRed();
    sleepForMs(250);
    LED_turnOffRed();

    }
}