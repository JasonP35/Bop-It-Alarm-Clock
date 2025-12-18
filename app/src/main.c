/* app/src/main.c */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>

#include "hal/audioMixer.h"
#include "hal/led.h"
#include "hal/display.h"
#include "hal/alarm.h"
#include "hal/gameLogic.h"
#include "hal/periodTimer.h"
#include "hal/button.h"
#include "hal/joystick.h" 
#include "hal/timer.h" 

/* Config */
#define LOOP_DELAY_MS      50   
#define HOLD_DELAY_TICKS   4    
#define REPEAT_RATE_TICKS  2    

// View Modes
#define VIEW_CLOCK 0
#define VIEW_TIMER 1

static void get_current_time(int *h, int *m, int *s) {
    time_t now = time(NULL);
    struct tm *lt = localtime(&now);
    *h = lt->tm_hour;
    *m = lt->tm_min;
    *s = lt->tm_sec;
}

int main(void) {
    printf("--- Bop-It Alarm Clock ---\n");
    
    // 1. Init HALs
    Period_init();
    if (Display_init() < 0) {
        fprintf(stderr, "Display Init Failed\n");
        return 1;
    }
    
    AudioMixer_init();
    AlarmClock_init();
    Timer_init(); 
    Game_init(); 

    int current_h, current_m, current_s;
    int alarm_h, alarm_m;
    int timer_m, timer_s;
    int dummyCount;

    // View State
    int currentView = VIEW_CLOCK;
    int editState = 0; 
    
    // Joystick Logic
    int joyHoldTimer = 0;
    JoystickDirection lastJoyDir = JS_NONE;

    while (true) {
        // --- 1. CHECK TRIGGERS ---
        bool triggerGame = false;
        
        // A. Check Normal Alarm
        if (AlarmClock_isRinging()) {
            printf("Alarm Triggered!\n");
            triggerGame = true;
        } 
        // B. Check Timer
        else if (Timer_isFinished()) {
            printf("Timer Finished!\n");
            Timer_clearFinished(); 
            
            // *** CRITICAL FIX: Trigger the audio when Timer finishes ***
            AlarmClock_triggerAlarm(); 
            
            triggerGame = true;
        }

        // --- 2. GAME SEQUENCE ---
        if (triggerGame) {
            // Block until user wins game (Sound continues in background)
            Game_run(); 
            
            // Cleanup after win
            AlarmClock_stopAlarm(); // Stop Sound
            Timer_reset();          // Reset Timer
            Display_clear(COLOR_WHITE);
        }
        else {
            // --- 3. NORMAL CLOCK/TIMER OPERATION ---
            
            // Update Display
            if (currentView == VIEW_CLOCK) {
                get_current_time(&current_h, &current_m, &current_s);
                AlarmClock_getAlarmTime(&alarm_h, &alarm_m);
                bool alarm_en = AlarmClock_isEnabled();

                Display_drawTime(current_h, current_m, current_s);
                Display_drawAlarmStatus(alarm_h, alarm_m, alarm_en, editState);
            } 
            else { // VIEW_TIMER
                Timer_getTime(&timer_m, &timer_s);
                bool t_run = Timer_isRunning();
                Display_drawTimer(timer_m, timer_s, t_run, editState);
            }

            // Handle Buttons
            if (Button_pollEvent(BUTTON_GREEN, &dummyCount)) {
                if (currentView == VIEW_CLOCK) {
                    bool alarm_en = AlarmClock_isEnabled();
                    AlarmClock_enable(!alarm_en);
                } else {
                    if (Timer_isRunning()) Timer_stop();
                    else Timer_start();
                }
            }

            if (Button_pollEvent(BUTTON_BLUE, &dummyCount)) {
                if (editState != 0) {
                    editState = 0; 
                } else {
                    if (currentView == VIEW_TIMER && !Timer_isRunning()) {
                        Timer_reset();
                    }
                }
            }

            if (Button_pollEvent(BUTTON_BLACK, &dummyCount)) {
                editState = 1; 
            }

            if (Button_pollEvent(BUTTON_RED, &dummyCount)) {
                editState = 2;
            }

            // Handle Joystick
            JoystickDirection jdir = joystick_read();
            
            if (jdir == JS_NONE || jdir != lastJoyDir) {
                joyHoldTimer = 0;
            }

            bool fastTrigger = false;
            bool singlePress = (joyHoldTimer == 0 && jdir != JS_NONE);
            
            if (singlePress) fastTrigger = true;
            else if (joyHoldTimer > HOLD_DELAY_TICKS && (joyHoldTimer % REPEAT_RATE_TICKS) == 0) fastTrigger = true;

            // Switch View
            if (singlePress && editState == 0) {
                if (jdir == JS_RIGHT && currentView == VIEW_CLOCK) {
                    currentView = VIEW_TIMER;
                    Display_clear(COLOR_WHITE); 
                }
                else if (jdir == JS_LEFT && currentView == VIEW_TIMER) {
                    currentView = VIEW_CLOCK;
                    Display_clear(COLOR_WHITE);
                }
            }

            // Edit Values
            if (fastTrigger && editState != 0) {
                if (currentView == VIEW_CLOCK) {
                    if (editState == 1) { 
                        if (jdir == JS_UP) AlarmClock_incrementHour();
                        if (jdir == JS_DOWN) AlarmClock_decrementHour();
                    } 
                    else if (editState == 2) { 
                        if (jdir == JS_UP) AlarmClock_incrementMinute();
                        if (jdir == JS_DOWN) AlarmClock_decrementMinute();
                    }
                } 
                else { // VIEW_TIMER
                    if (editState == 1) { 
                        if (jdir == JS_UP) Timer_incrementMinutes();
                        if (jdir == JS_DOWN) Timer_decrementMinutes();
                    } 
                    else if (editState == 2) { 
                        if (jdir == JS_UP) Timer_incrementSeconds();
                        if (jdir == JS_DOWN) Timer_decrementSeconds();
                    }
                }
            }

            if (jdir != JS_NONE) joyHoldTimer++;
            lastJoyDir = jdir;
        }

        struct timespec sleep_time = {0, LOOP_DELAY_MS * 1000000}; 
        nanosleep(&sleep_time, NULL);
    }

    AlarmClock_cleanup();
    Timer_cleanup(); 
    Game_cleanup();
    AudioMixer_cleanup();
    Display_cleanup();
    Period_cleanup();

    return 0;
}