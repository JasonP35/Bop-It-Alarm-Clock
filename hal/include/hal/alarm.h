#ifndef ALARM_H
#define ALARM_H

#include <stdbool.h>

void AlarmClock_init(void);
void AlarmClock_cleanup(void);

// Increment
void AlarmClock_incrementHour(void);
void AlarmClock_incrementMinute(void);


void AlarmClock_decrementHour(void);
void AlarmClock_decrementMinute(void);

void AlarmClock_getAlarmTime(int *hours, int *minutes);

void AlarmClock_enable(bool enable);
bool AlarmClock_isEnabled(void);
bool AlarmClock_isRinging(void);
void AlarmClock_stopAlarm(void);
void AlarmClock_triggerAlarm(void);

void AudioMixer_stopAllSounds(void);

#endif