/*
 * ENSC 351 - SmartPark
 * Author: Muhammad Maaz Anwar
 */

#ifndef LED_H
#define LED_H

#include <stdbool.h>

#define LED_COUNT 6 // one LED per parking spot

// find all LED pins by name and set them as outputs (all off), returns 0/-1
int Led_init(void);

// turns one spot's LED on (true) or off (false), returns 0/-1
int Led_set(int spot, bool on);

// turns all LED's off and releases the pins
void Led_cleanup(void);

#endif