/* gameLogic.h */
#ifndef GAME_LOGIC_H
#define GAME_LOGIC_H

// Initialize game hardware (LEDs, Joystick, Encoder) and random seed.
void Game_init(void);

// Clean up hardware resources.
void Game_cleanup(void);

/**
 * Run the "Bop-It" reaction game.
 * * In the current implementation, this runs an infinite loop (like your main.c).
 * You can modify the implementation later to return 'true' when the user 
 * has successfully completed enough rounds to turn off the alarm.
 */
void Game_run(void);

#endif // GAME_LOGIC_H