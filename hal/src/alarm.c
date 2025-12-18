/* hal/src/alarm.c */
#include "hal/alarm.h"
#include "hal/audioMixer.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <stdbool.h>

// Configuration
#define ALARM_SOUND_INDEX 4   
#define SOUND_REPEAT_MS 15000 

// State
static pthread_t alarmThreadId;
static bool stopping = false;
static bool enabled = true;   
static bool ringing = false;

// 24-Hour Format Storage (0-23, 0-59)
static int alarm_hour = 00;      
static int alarm_minute = 00;     

static pthread_mutex_t alarmMutex = PTHREAD_MUTEX_INITIALIZER;

/* --- Helpers --- */
static void getCurrentTime(int *h, int *m) {
    time_t now = time(NULL);
    struct tm *tm_struct = localtime(&now);
    *h = tm_struct->tm_hour;
    *m = tm_struct->tm_min;
}

/* --- Background Thread --- */
static void* alarmThread(void* arg) {
    (void)arg;
    int last_triggered_minute = -1;
    
    long long timeSinceLastSound = 0;

    while (!stopping) {
        pthread_mutex_lock(&alarmMutex);
        
        // Check if Alarm should ring
        if (enabled && !ringing) {
            int cur_h, cur_m;
            getCurrentTime(&cur_h, &cur_m);
            
            // Trigger if times match AND we haven't already triggered this minute
            if (cur_h == alarm_hour && cur_m == alarm_minute && cur_m != last_triggered_minute) {
                ringing = true;
                last_triggered_minute = cur_m;
                printf("[AlarmClock] WAKE UP! Ringing at %02d:%02d\n", alarm_hour, alarm_minute);
            }
            
            if (cur_m != alarm_minute) {
                last_triggered_minute = -1;
            }
        }


        if (ringing) {
            if (timeSinceLastSound <= 0) {
                wavedata_t* sound = AudioMixer_getSoundPointer(ALARM_SOUND_INDEX);
                if (sound) AudioMixer_queueSound(sound);
                
                // Reset timer 
                timeSinceLastSound = SOUND_REPEAT_MS;
            }
            // Decrement timer by loop delay (100ms)
            timeSinceLastSound -= 100;
        } else {
            // Reset timer so it plays immediately next time
            timeSinceLastSound = 0; 
        }

        pthread_mutex_unlock(&alarmMutex);
        struct timespec req = {0, 100000000}; // 100ms
        nanosleep(&req, NULL); 
    }
    return NULL;
}

/* --- Public API --- */

void AlarmClock_init(void) {
    stopping = false;
    ringing = false;
    pthread_create(&alarmThreadId, NULL, alarmThread, NULL);
}

void AlarmClock_cleanup(void) {
    stopping = true;
    pthread_join(alarmThreadId, NULL);
}

// --- Increment Functions ---
void AlarmClock_incrementHour(void) {
    pthread_mutex_lock(&alarmMutex);
    alarm_hour = (alarm_hour + 1) % 24;
    printf("[AlarmClock] Set Time: %02d:%02d\n", alarm_hour, alarm_minute);
    pthread_mutex_unlock(&alarmMutex);
}

void AlarmClock_incrementMinute(void) {
    pthread_mutex_lock(&alarmMutex);
    alarm_minute = (alarm_minute + 1) % 60;
    printf("[AlarmClock] Set Time: %02d:%02d\n", alarm_hour, alarm_minute);
    pthread_mutex_unlock(&alarmMutex);
}

// --- Decrement Functions (For Joystick Down) ---
void AlarmClock_decrementHour(void) {
    pthread_mutex_lock(&alarmMutex);
    alarm_hour--;
    if (alarm_hour < 0) alarm_hour = 23;
    printf("[AlarmClock] Set Time: %02d:%02d\n", alarm_hour, alarm_minute);
    pthread_mutex_unlock(&alarmMutex);
}

void AlarmClock_decrementMinute(void) {
    pthread_mutex_lock(&alarmMutex);
    alarm_minute--;
    if (alarm_minute < 0) alarm_minute = 59;
    printf("[AlarmClock] Set Time: %02d:%02d\n", alarm_hour, alarm_minute);
    pthread_mutex_unlock(&alarmMutex);
}

// --- Getters and Setters ---
void AlarmClock_getAlarmTime(int *hours, int *minutes) {
    pthread_mutex_lock(&alarmMutex);
    if (hours)   *hours = alarm_hour;
    if (minutes) *minutes = alarm_minute;
    pthread_mutex_unlock(&alarmMutex);
}

void AlarmClock_enable(bool en) {
    pthread_mutex_lock(&alarmMutex);
    enabled = en;
    printf("[AlarmClock] Alarm %s\n", enabled ? "ENABLED" : "DISABLED");
    pthread_mutex_unlock(&alarmMutex);
}

bool AlarmClock_isEnabled(void) {
    bool result;
    pthread_mutex_lock(&alarmMutex);
    result = enabled;
    pthread_mutex_unlock(&alarmMutex);
    return result;
}

bool AlarmClock_isRinging(void) {
    bool result;
    pthread_mutex_lock(&alarmMutex);
    result = ringing;
    pthread_mutex_unlock(&alarmMutex);
    return result;
}


void AlarmClock_triggerAlarm(void) {
    pthread_mutex_lock(&alarmMutex);
    ringing = true;
    pthread_mutex_unlock(&alarmMutex);
}

void AlarmClock_stopAlarm(void) {
    pthread_mutex_lock(&alarmMutex);
    
    // Stop the ringing state
    ringing = false;
    
    // *** NEW: Kill the audio immediately ***
    AudioMixer_stopAllSounds();
    
    printf("[AlarmClock] Alarm Stopped & Audio Silenced.\n");
    
    pthread_mutex_unlock(&alarmMutex);
}