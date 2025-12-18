/* hal/src/timer.c */
#define _POSIX_C_SOURCE 200809L
#include "hal/timer.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>

static pthread_t timerThreadId;
static pthread_mutex_t timerMutex = PTHREAD_MUTEX_INITIALIZER;

static bool stopping = false;
static bool running = false;
static bool finished = false;

static int timer_min = 0;
static int timer_sec = 0;

static void* timerThread(void* arg) {
    (void)arg;
    while (!stopping) {
        pthread_mutex_lock(&timerMutex);
        if (running) {
            if (timer_sec > 0) {
                timer_sec--;
            } else {
                if (timer_min > 0) {
                    timer_min--;
                    timer_sec = 59;
                } else {
                    // Timer hit 00:00
                    running = false;
                    finished = true;
                    printf("[Timer] FINISHED!\n");
                }
            }
        }
        pthread_mutex_unlock(&timerMutex);
        
        // Sleep 1 second
        struct timespec req = {1, 0};
        nanosleep(&req, NULL);
    }
    return NULL;
}

void Timer_init(void) {
    stopping = false;
    running = false;
    finished = false;
    pthread_create(&timerThreadId, NULL, timerThread, NULL);
}

void Timer_cleanup(void) {
    stopping = true;
    pthread_join(timerThreadId, NULL);
}

void Timer_set(int min, int sec) {
    pthread_mutex_lock(&timerMutex);
    if (!running) {
        timer_min = min;
        timer_sec = sec;
    }
    pthread_mutex_unlock(&timerMutex);
}

void Timer_start(void) {
    pthread_mutex_lock(&timerMutex);
    // Only start if time > 0
    if (timer_min > 0 || timer_sec > 0) {
        running = true;
        finished = false;
    }
    pthread_mutex_unlock(&timerMutex);
}

void Timer_stop(void) {
    pthread_mutex_lock(&timerMutex);
    running = false;
    pthread_mutex_unlock(&timerMutex);
}

void Timer_reset(void) {
    pthread_mutex_lock(&timerMutex);
    running = false;
    finished = false;
    timer_min = 0;
    timer_sec = 0;
    pthread_mutex_unlock(&timerMutex);
}

void Timer_incrementMinutes(void) {
    pthread_mutex_lock(&timerMutex);
    if (!running) {
        timer_min++;
        if (timer_min > 99) timer_min = 0;
    }
    pthread_mutex_unlock(&timerMutex);
}

void Timer_decrementMinutes(void) {
    pthread_mutex_lock(&timerMutex);
    if (!running) {
        timer_min--;
        if (timer_min < 0) timer_min = 99;
    }
    pthread_mutex_unlock(&timerMutex);
}

void Timer_incrementSeconds(void) {
    pthread_mutex_lock(&timerMutex);
    if (!running) {
        timer_sec++;
        if (timer_sec > 59) timer_sec = 0;
    }
    pthread_mutex_unlock(&timerMutex);
}

void Timer_decrementSeconds(void) {
    pthread_mutex_lock(&timerMutex);
    if (!running) {
        timer_sec--;
        if (timer_sec < 0) timer_sec = 59;
    }
    pthread_mutex_unlock(&timerMutex);
}

void Timer_getTime(int *min, int *sec) {
    pthread_mutex_lock(&timerMutex);
    if (min) *min = timer_min;
    if (sec) *sec = timer_sec;
    pthread_mutex_unlock(&timerMutex);
}

bool Timer_isRunning(void) {
    bool r;
    pthread_mutex_lock(&timerMutex);
    r = running;
    pthread_mutex_unlock(&timerMutex);
    return r;
}

bool Timer_isFinished(void) {
    bool f;
    pthread_mutex_lock(&timerMutex);
    f = finished;
    pthread_mutex_unlock(&timerMutex);
    return f;
}

void Timer_clearFinished(void) {
    pthread_mutex_lock(&timerMutex);
    finished = false;
    pthread_mutex_unlock(&timerMutex);
}