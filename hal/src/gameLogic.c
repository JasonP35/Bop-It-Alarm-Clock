/* hal/src/gameLogic.c */
#define _POSIX_C_SOURCE 200809L
#include "hal/gameLogic.h"
#include "hal/led.h"
#include "hal/joystick.h"
#include "hal/encoder.h"
#include "hal/button.h"
#include "hal/display.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <time.h>
#include <unistd.h>
#include <string.h>

static const int ENCODER_START = 5;
static const int ENCODER_DELTA = 5;
static const int WRONG_THRESHOLD = 3;
static const int TIMEOUT_MS = 5000;
static const int TARGET_STREAK = 5;

static long long getTimeInMs(void) {
    struct timespec spec;
    clock_gettime(CLOCK_REALTIME, &spec);
    return (long long)spec.tv_sec * 1000 + spec.tv_nsec / 1000000;
}

static void sleepForMs(long long ms) {
    struct timespec req = { ms / 1000, (ms % 1000) * 1000000 };
    nanosleep(&req, NULL);
}

static const char* dirToString(JoystickDirection d) {
    switch (d) {
        case JS_UP:    return "UP";
        case JS_DOWN:  return "DOWN";
        case JS_LEFT:  return "LEFT";
        case JS_RIGHT: return "RIGHT";
        default:       return "NONE";
    }
}

static const char* buttonToString(ButtonId b) {
    switch (b) {
        case BUTTON_BLACK: return "BLACK";
        case BUTTON_RED:   return "RED";
        case BUTTON_GREEN: return "GREEN";
        case BUTTON_BLUE:  return "BLUE";
        default:           return "UNKNOWN";
    }
}

static void showDirectionLED_Joystick(JoystickDirection d) {
    switch (d) {
        case JS_UP:    LED_turnOnGreen(); LED_turnOffRed(); break;
        case JS_DOWN:  LED_turnOffGreen(); LED_turnOnRed(); break;
        case JS_LEFT:
        case JS_RIGHT: LED_turnOnGreen(); LED_turnOnRed(); break;
        default:       LED_turnOffGreen(); LED_turnOffRed(); break;
    }
}

static void showDirectionLED_Encoder(bool right) {
    if (right) { LED_turnOnGreen(); LED_turnOffRed(); }
    else { LED_turnOffGreen(); LED_turnOnRed(); }
}

void Game_init(void) {
    srand(time(NULL));
    LED_init();
    joystick_init();
    encoder_init();

    if (Button_init("/dev/spidev0.0") != 0) {
        fprintf(stderr, "Warning: Button HAL failed to initialize.\n");
    }

    printf("Game Initialized.\n");
}

void Game_cleanup(void) {
    LED_cleanup();
    joystick_cleanup();
    encoder_cleanup();
    Button_shutdown();
}

void Game_run(void) {
    int correctStreak = 0;
    char msgBuf[32];

    Display_showGameMessage("GAME START", COLOR_BLACK);
    sleepForMs(1000);

    while (correctStreak < TARGET_STREAK) {
        // Calculate inputs needed: Streak 0=1, Streak 1=2, Streak 4=5 inputs
        int commandsNeeded = correctStreak + 1;

        printf("\n========================================\n");
        printf("Progress: %d / %d correct in a row.\n", correctStreak, TARGET_STREAK);
        printf("Need %d more to win! (Sequence: %d inputs)\n", TARGET_STREAK - correctStreak, commandsNeeded);
        printf("========================================\n");
        printf("Get ready...\n");

        snprintf(msgBuf, sizeof(msgBuf), "STREAK:%d/%d", correctStreak, TARGET_STREAK);
        Display_showGameMessage(msgBuf, 0x0010);

        // Flash LEDs 4 times
        ledreadyflash();

        // Random delay before the sequence starts
        long long delay = 500 + rand() % 1500;
        sleepForMs(delay);

        bool sequencePassed = true;

        // --- SEQUENCE LOOP ---
        for (int step = 0; step < commandsNeeded; step++) {
            printf("--- Sequence Step: %d / %d ---\n", step + 1, commandsNeeded);

            // 1. Clear Inputs & Check for Early Press (Anti-Cheat)
            JoystickDirection jdir = joystick_read();
            if (jdir != JS_NONE) {
                printf("Please let go of joystick.\n");
                while (joystick_read() != JS_NONE) sleepForMs(50);
            }
            encoder_reset_count(ENCODER_START);
            for (int i = 0; i < BUTTON_COUNT; ++i) { int d; Button_pollEvent(i, &d); }

            // Pause slightly between steps so user sees the change
            if (step > 0) sleepForMs(300);

            // Check if user is pressing something *right now* (Too Soon)
            if (joystick_read() != JS_NONE) {
                printf("Too soon (joystick)!\n");
                Display_showGameMessage("TOO SOON", COLOR_RED);
                sleepForMs(1000);
                sequencePassed = false;
                break; 
            }
            if (encoder_poll_step() != 0) {
                printf("Too soon (encoder)!\n");
                Display_showGameMessage("TOO SOON", COLOR_RED);
                sleepForMs(1000);
                sequencePassed = false;
                break;
            }
            bool anyPressed = false;
            for (int bi = 0; bi < BUTTON_COUNT; ++bi) {
                if (Button_isPressed((ButtonId)bi)) { anyPressed = true; break; }
            }
            if (anyPressed) {
                printf("Too soon (button)!\n");
                Display_showGameMessage("TOO SOON", COLOR_RED);
                sleepForMs(1000);
                sequencePassed = false;
                break;
            }

            // 2. Generate and Execute Task
            int taskType = rand() % 3;
            bool roundSuccess = false;
            long long start = getTimeInMs();

            if (taskType == 0) {
                // --- JOYSTICK ---
                int r = rand() % 4;
                JoystickDirection target = (r == 0) ? JS_UP : (r == 1) ? JS_DOWN : (r == 2) ? JS_LEFT : JS_RIGHT;

                printf("Press %s now!\n", dirToString(target));
                snprintf(msgBuf, sizeof(msgBuf), "PUSH %s", dirToString(target));
                Display_showGameMessage(msgBuf, COLOR_BLACK);
                showDirectionLED_Joystick(target);

                JoystickDirection pressed = JS_NONE;
                while (getTimeInMs() - start < TIMEOUT_MS) {
                    pressed = joystick_read();
                    if (pressed != JS_NONE) break;
                    sleepForMs(10);
                }
                LED_turnOffGreen(); LED_turnOffRed();

                if (pressed == JS_NONE) {
                    printf("Time ran out! Streak reset.\n");
                    Display_showGameMessage("TIMEOUT", COLOR_RED);
                    sequencePassed = false;
                    break;
                }

                if (pressed == target) {
                    printf("Correct!\n");
                    roundSuccess = true;
                } else {
                    printf("Incorrect (you pressed %s). Streak reset.\n", dirToString(pressed));
                    roundSuccess = false;
                }

            } else if (taskType == 1) {
                // --- ENCODER ---
                bool wantRight = (rand() % 2 == 0);
                printf("Turn encoder %s %d steps!\n", wantRight ? "RIGHT" : "LEFT", ENCODER_DELTA);
                snprintf(msgBuf, sizeof(msgBuf), "TURN %s", wantRight ? "RIGHT" : "LEFT");
                Display_showGameMessage(msgBuf, COLOR_BLACK);
                showDirectionLED_Encoder(wantRight);

                encoder_reset_count(ENCODER_START);
                int startCount = encoder_get_count();
                int targetCount = wantRight ? (startCount + ENCODER_DELTA) : (startCount - ENCODER_DELTA);
                bool wrong = false;
                bool success = false;

                while (getTimeInMs() - start < TIMEOUT_MS) {
                    int delta = encoder_poll_step();
                    if (delta != 0) {
                        int cur = encoder_get_count();
                        printf("Encoder count: %d (target %d)\n", cur, targetCount);
                        if (wantRight) {
                            if (cur >= targetCount) { success = true; break; }
                            if (cur <= startCount - WRONG_THRESHOLD) { wrong = true; break; }
                        } else {
                            if (cur <= targetCount) { success = true; break; }
                            if (cur >= startCount + WRONG_THRESHOLD) { wrong = true; break; }
                        }
                    }
                    sleepForMs(8);
                }
                LED_turnOffGreen(); LED_turnOffRed();

                if (wrong) {
                    printf("Incorrect (rotated the wrong direction too far). Streak reset.\n");
                    roundSuccess = false;
                } else if (!success) {
                    printf("Time ran out! Streak reset.\n");
                    Display_showGameMessage("TIMEOUT", COLOR_RED);
                    sequencePassed = false;
                    break;
                } else {
                    printf("Correct encoder action!\n");
                    roundSuccess = true;
                }

            } else {
                // --- BUTTON ---
                ButtonId btarget = (ButtonId)(rand() % BUTTON_COUNT);
                printf("Press %s button now!\n", buttonToString(btarget));
                snprintf(msgBuf, sizeof(msgBuf), "PUSH %s", buttonToString(btarget));

                uint16_t txtCol = (btarget==BUTTON_RED)?COLOR_RED : (btarget==BUTTON_GREEN)?0x0400 : (btarget==BUTTON_BLUE)?COLOR_BLUE : COLOR_BLACK;
                Display_showGameMessage(msgBuf, txtCol);

                ButtonId pressedButton = BUTTON_COUNT;
                for(int i=0;i<BUTTON_COUNT;i++) { int dummy; Button_pollEvent(i, &dummy); }

                while (getTimeInMs() - start < TIMEOUT_MS) {
                    for (int bi = 0; bi < BUTTON_COUNT; ++bi) {
                        int count = 0;
                        if (Button_pollEvent((ButtonId)bi, &count)) {
                            pressedButton = (ButtonId)bi;
                            break;
                        }
                    }
                    if (pressedButton != BUTTON_COUNT) break;
                    sleepForMs(10);
                }

                if (pressedButton == BUTTON_COUNT) {
                    printf("Time ran out! Streak reset.\n");
                    Display_showGameMessage("TIMEOUT", COLOR_RED);
                    sequencePassed = false;
                    break;
                }

                if (pressedButton == btarget) {
                    printf("Correct! You pressed %s.\n", buttonToString(pressedButton));
                    roundSuccess = true;
                } else {
                    printf("Incorrect (you pressed %s). Streak reset.\n", buttonToString(pressedButton));
                    roundSuccess = false;
                }
            }

            // --- Step Result Logic ---
            if (!roundSuccess) {
                sequencePassed = false;
                break; // Break the inner sequence loop
            } else {
                // Step passed! Flash green briefly.
                if (step < commandsNeeded - 1) {
                    LED_turnOnGreen();
                    sleepForMs(100);
                    LED_turnOffGreen();
                }
            }
        } // End of Sequence Loop

        // --- Sequence Final Result ---
        if (sequencePassed) {
            correctStreak++;
            printf("Sequence Complete! New Score: %d\n", correctStreak);
            Display_showGameMessage("CORRECT!", 0x0400);
            LED_flashGreen();
        } else {
            Display_showGameMessage("FAIL!", COLOR_RED);
            correctStreak = 0;
            LED_flashRed();
        }
    }

    printf("\n Congratulations! You completed all %d instructions in a row!\n", TARGET_STREAK);
    Display_showGameMessage("ALARM OFF", 0x0400);
    LED_flashGreen();
    sleepForMs(1000);
}